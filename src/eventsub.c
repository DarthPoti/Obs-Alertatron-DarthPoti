/* Alertatron by DarthPoti - eventos de Twitch por EventSub (WebSocket)
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Un hilo propio mantiene la conexion: saludo -> suscripciones (hay 10 s),
 * keepalive, aviso de reconexion de Twitch y reconexion con espera creciente
 * si se corta. Nunca se llama a OBS desde aqui salvo el callback de eventos,
 * y nunca con un mutex propio cogido que OBS pudiera necesitar. */
#include "eventsub.h"
#include "ws.h"
#include "http.h"
#include <obs.h>
#include <util/bmem.h>
#include <util/dstr.h>
#include <util/platform.h>
#include <util/threading.h>
#include <stdlib.h>
#include <string.h>

#define DEFAULT_WS "wss://eventsub.wss.twitch.tv/ws"
#define DEFAULT_HELIX "https://api.twitch.tv/helix"

enum cond { C_BROADCASTER, C_BROADCASTER_MOD, C_TO_BROADCASTER, C_CHAT };

static const struct {
	enum alt_kind kind;
	const char *type, *version;
	enum cond cond;
	const char *fallback_version; /* si Twitch no acepta la primera */
} types[] = {
	/* subs y resubs: el aviso del chat dice si son de Prime (pide
	 * user:read:chat); si Twitch no lo acepta (token antiguo) se usan
	 * channel.subscribe y channel.subscription.message */
	{ALT_SUB, "channel.chat.notification", "1", C_CHAT},
	{ALT_FOLLOW, "channel.follow", "2", C_BROADCASTER_MOD},
	{ALT_SUB, "channel.subscribe", "1", C_BROADCASTER},
	{ALT_RESUB, "channel.subscription.message", "1", C_BROADCASTER},
	{ALT_SUB_GIFT, "channel.subscription.gift", "1", C_BROADCASTER},
	{ALT_BITS, "channel.cheer", "1", C_BROADCASTER},
	{ALT_RAID, "channel.raid", "1", C_TO_BROADCASTER},
	{ALT_REDEMPTION, "channel.channel_points_custom_reward_redemption.add", "1", C_BROADCASTER},
	{ALT_HYPE_TRAIN, "channel.hype_train.begin", "2", C_BROADCASTER, "1"},
	{ALT_CHARITY, "channel.charity_campaign.donate", "1", C_BROADCASTER},
	{ALT_SHOUTOUT, "channel.shoutout.receive", "1", C_BROADCASTER_MOD},
	{ALT_POWERUP, "channel.bits.use", "1", C_BROADCASTER},
	{ALT_AUTO_REWARD, "channel.channel_points_automatic_reward_redemption.add", "2", C_BROADCASTER, "1"},
	{ALT_HYPE_TRAIN_END, "channel.hype_train.end", "2", C_BROADCASTER, "1"},
	{ALT_POLL_BEGIN, "channel.poll.begin", "1", C_BROADCASTER},
	{ALT_POLL_END, "channel.poll.end", "1", C_BROADCASTER},
	{ALT_PREDICTION_BEGIN, "channel.prediction.begin", "1", C_BROADCASTER},
	{ALT_PREDICTION_END, "channel.prediction.end", "1", C_BROADCASTER},
	{ALT_GOAL_END, "channel.goal.end", "1", C_BROADCASTER},
	{ALT_AD_BREAK, "channel.ad_break.begin", "1", C_BROADCASTER},
};
#define NTYPES (sizeof(types) / sizeof(types[0]))

/* Estado compartido con el hilo. El hilo vive aparte (detach) y libera su
 * copia al terminar: parar nunca espera a una peticion HTTP lenta. */
struct run {
	struct alt_eventsub_config cfg;
	volatile long stop;
	volatile long connected;
	alt_ws_t *volatile ws;
	pthread_mutex_t ws_mtx;
	long refs;
};

static pthread_mutex_t g_mtx = PTHREAD_MUTEX_INITIALIZER;
static struct run *g_run[ALT_MAX_ACCOUNTS]; /* una conexion por cuenta */
static alt_event_cb g_cb;
static void *g_cb_data;
static pthread_mutex_t g_cb_mtx = PTHREAD_MUTEX_INITIALIZER;

static void run_release(struct run *r)
{
	if (os_atomic_dec_long(&r->refs) == 0) {
		pthread_mutex_destroy(&r->ws_mtx);
		bfree(r);
	}
}

static void emit(struct run *r, const struct alt_event *ev)
{
	struct alt_event e = *ev;
	e.account = r->cfg.account;
	snprintf(e.channel, sizeof(e.channel), "%s", r->cfg.login);
	pthread_mutex_lock(&g_cb_mtx);
	if (!r->stop && g_cb)
		g_cb(&e, g_cb_data);
	pthread_mutex_unlock(&g_cb_mtx);
}

static void sleep_interruptible(struct run *r, int ms)
{
	for (int t = 0; t < ms && !r->stop; t += 100)
		os_sleep_ms(100);
}

static void set_ws(struct run *r, alt_ws_t *ws)
{
	pthread_mutex_lock(&r->ws_mtx);
	r->ws = ws;
	pthread_mutex_unlock(&r->ws_mtx);
}

static const char *helix_base(void)
{
	const char *e = getenv("ALERTATRON_HELIX_URL");
	return e && *e ? e : DEFAULT_HELIX;
}

static int subscribe_all(struct run *r, const char *session)
{
	struct dstr hdr = {0};
	dstr_printf(&hdr, "Client-Id: %s\r\nAuthorization: Bearer %s\r\nContent-Type: application/json",
		    r->cfg.client_id, r->cfg.token);
	struct dstr url = {0};
	dstr_printf(&url, "%s/eventsub/subscriptions", helix_base());
	int ok = 0;
	bool chat_ok = false;
	for (size_t i = 0; i < NTYPES && !r->stop; i++) {
		bool en = r->cfg.enabled[types[i].kind];
		if (types[i].cond == C_CHAT)
			en = r->cfg.enabled[ALT_SUB] || r->cfg.enabled[ALT_RESUB];
		else if (chat_ok && (types[i].kind == ALT_SUB || types[i].kind == ALT_RESUB))
			en = false; /* ya llegan por el aviso del chat */
		if (!en)
			continue;
		const char *b = r->cfg.broadcaster_id;
		struct dstr cond = {0}, body = {0};
		if (types[i].cond == C_CHAT)
			dstr_printf(&cond, "{\"broadcaster_user_id\":\"%s\",\"user_id\":\"%s\"}", b, b);
		else if (types[i].cond == C_BROADCASTER_MOD)
			dstr_printf(&cond, "{\"broadcaster_user_id\":\"%s\",\"moderator_user_id\":\"%s\"}", b, b);
		else if (types[i].cond == C_TO_BROADCASTER)
			dstr_printf(&cond, "{\"to_broadcaster_user_id\":\"%s\"}", b);
		else
			dstr_printf(&cond, "{\"broadcaster_user_id\":\"%s\"}", b);
		long st = 0;
		char *resp = NULL;
		for (int v = 0; v < 2; v++) {
			const char *ver = v == 0 ? types[i].version : types[i].fallback_version;
			if (!ver)
				break;
			dstr_printf(&body,
				    "{\"type\":\"%s\",\"version\":\"%s\",\"condition\":%s,"
				    "\"transport\":{\"method\":\"websocket\",\"session_id\":\"%s\"}}",
				    types[i].type, ver, cond.array, session);
			bfree(resp);
			resp = alt_http("POST", url.array, hdr.array, body.array, &st);
			if (st != 400)
				break;
		}
		if (st == 202) {
			ok++;
			if (types[i].cond == C_CHAT)
				chat_ok = true;
		} else {
			blog(LOG_WARNING, "[Alertatron] Twitch no acepto %s (HTTP %ld): %.200s", types[i].type, st,
			     resp ? resp : "sin respuesta");
		}
		bfree(resp);
		dstr_free(&cond);
		dstr_free(&body);
	}
	dstr_free(&hdr);
	dstr_free(&url);
	return ok;
}

static void copy_str(char *dst, size_t n, obs_data_t *d, const char *key)
{
	const char *v = obs_data_get_string(d, key);
	snprintf(dst, n, "%s", v ? v : "");
}

/* channel.chat.notification: solo sub y resub (con nivel y Prime) */
static bool parse_chat_notification(obs_data_t *e, struct alt_event *ev)
{
	const char *nt = obs_data_get_string(e, "notice_type");
	bool resub = nt && !strcmp(nt, "resub");
	if (!nt || (strcmp(nt, "sub") != 0 && !resub))
		return false;
	obs_data_t *d = obs_data_get_obj(e, resub ? "resub" : "sub");
	if (!d)
		return false;
	/* resub regalado: lo cuenta la alerta de regalos */
	if (resub && obs_data_get_bool(d, "is_gift")) {
		obs_data_release(d);
		return false;
	}
	ev->kind = resub ? ALT_RESUB : ALT_SUB;
	copy_str(ev->user, sizeof(ev->user), e, "chatter_user_name");
	if (obs_data_get_bool(e, "chatter_is_anonymous"))
		ev->user[0] = 0;
	const char *tier = obs_data_get_string(d, "sub_tier");
	ev->tier = tier && *tier ? atoi(tier) / 1000 : 1;
	if (obs_data_get_bool(d, "is_prime"))
		ev->tier = ALT_TIER_PRIME;
	if (resub) {
		ev->months = (int)obs_data_get_int(d, "cumulative_months");
		obs_data_t *m = obs_data_get_obj(e, "message");
		if (m) {
			copy_str(ev->message, sizeof(ev->message), m, "text");
			obs_data_release(m);
		}
	} else {
		ev->months = 1;
	}
	obs_data_release(d);
	return true;
}

static bool parse_event(const char *type, obs_data_t *e, struct alt_event *ev)
{
	size_t i;
	for (i = 0; i < NTYPES; i++)
		if (strcmp(types[i].type, type) == 0)
			break;
	if (i == NTYPES)
		return false;
	ev->platform = ALT_TWITCH;
	ev->kind = types[i].kind;
	if (types[i].cond == C_CHAT)
		return parse_chat_notification(e, ev);
	/* sub regalada: ya sale la alerta de subs regaladas de quien regala */
	if (ev->kind == ALT_SUB && obs_data_get_bool(e, "is_gift"))
		return false;
	copy_str(ev->user, sizeof(ev->user), e, "user_name");
	if (obs_data_get_bool(e, "is_anonymous"))
		ev->user[0] = 0;
	const char *tier = obs_data_get_string(e, "tier");
	ev->tier = tier && *tier ? atoi(tier) / 1000 : 0;
	switch (ev->kind) {
	case ALT_RESUB: {
		ev->months = (int)obs_data_get_int(e, "cumulative_months");
		obs_data_t *m = obs_data_get_obj(e, "message");
		if (m) {
			copy_str(ev->message, sizeof(ev->message), m, "text");
			obs_data_release(m);
		}
		break;
	}
	case ALT_SUB_GIFT:
		ev->amount = obs_data_get_int(e, "total");
		break;
	case ALT_BITS:
		ev->amount = obs_data_get_int(e, "bits");
		copy_str(ev->message, sizeof(ev->message), e, "message");
		break;
	case ALT_RAID:
		copy_str(ev->user, sizeof(ev->user), e, "from_broadcaster_user_name");
		ev->amount = obs_data_get_int(e, "viewers");
		break;
	case ALT_SHOUTOUT:
		copy_str(ev->user, sizeof(ev->user), e, "from_broadcaster_user_name");
		ev->amount = obs_data_get_int(e, "viewer_count");
		break;
	case ALT_REDEMPTION: {
		copy_str(ev->message, sizeof(ev->message), e, "user_input");
		obs_data_t *rw = obs_data_get_obj(e, "reward");
		if (rw) {
			copy_str(ev->detail, sizeof(ev->detail), rw, "title");
			ev->amount = obs_data_get_int(rw, "cost");
			obs_data_release(rw);
		}
		break;
	}
	case ALT_HYPE_TRAIN:
	case ALT_HYPE_TRAIN_END:
		ev->amount = obs_data_get_int(e, "level");
		break;
	case ALT_POWERUP: {
		/* channel.bits.use tambien trae los cheers normales: esos ya
		 * llegan por channel.cheer */
		const char *t = obs_data_get_string(e, "type");
		if (!t || strcmp(t, "power_up") != 0)
			return false;
		ev->amount = obs_data_get_int(e, "bits");
		obs_data_t *pu = obs_data_get_obj(e, "power_up");
		if (pu) {
			copy_str(ev->detail, sizeof(ev->detail), pu, "type");
			obs_data_release(pu);
		}
		break;
	}
	case ALT_AUTO_REWARD: {
		obs_data_t *rw = obs_data_get_obj(e, "reward");
		if (rw) {
			copy_str(ev->detail, sizeof(ev->detail), rw, "type");
			ev->amount = obs_data_get_int(rw, "channel_points");
			if (!ev->amount)
				ev->amount = obs_data_get_int(rw, "cost");
			obs_data_release(rw);
		}
		obs_data_t *m = obs_data_get_obj(e, "message");
		if (m) {
			copy_str(ev->message, sizeof(ev->message), m, "text");
			obs_data_release(m);
		}
		break;
	}
	case ALT_POLL_BEGIN:
	case ALT_POLL_END:
	case ALT_PREDICTION_BEGIN:
	case ALT_PREDICTION_END:
		copy_str(ev->detail, sizeof(ev->detail), e, "title");
		snprintf(ev->user, sizeof(ev->user), "%s", obs_data_get_string(e, "broadcaster_user_name"));
		break;
	case ALT_GOAL_END:
		if (!obs_data_get_bool(e, "is_achieved"))
			return false; /* solo se avisa si se consigue */
		copy_str(ev->detail, sizeof(ev->detail), e, "type");
		copy_str(ev->message, sizeof(ev->message), e, "description");
		ev->amount = obs_data_get_int(e, "target_amount");
		snprintf(ev->user, sizeof(ev->user), "%s", obs_data_get_string(e, "broadcaster_user_name"));
		break;
	case ALT_AD_BREAK:
		ev->amount = obs_data_get_int(e, "duration_seconds");
		snprintf(ev->user, sizeof(ev->user), "%s", obs_data_get_string(e, "broadcaster_user_name"));
		break;
	case ALT_CHARITY: {
		obs_data_t *a = obs_data_get_obj(e, "amount");
		if (a) {
			ev->amount = obs_data_get_int(a, "value"); /* en unidades minimas */
			ev->months = (int)obs_data_get_int(a, "decimal_places");
			copy_str(ev->detail, sizeof(ev->detail), a, "currency");
			obs_data_release(a);
		}
		break;
	}
	default:
		break;
	}
	return true;
}

/* Ultimos ids vistos: Twitch puede repetir un mensaje tras reconectar */
static bool seen(char ids[][80], int *pos, const char *id)
{
	for (int i = 0; i < 64; i++)
		if (ids[i][0] && strcmp(ids[i], id) == 0)
			return true;
	snprintf(ids[*pos], 80, "%s", id);
	*pos = (*pos + 1) % 64;
	return false;
}

static void *thread_main(void *arg)
{
	struct run *r = arg;
	os_set_thread_name("alertatron-eventsub");
	const char *env = getenv("ALERTATRON_EVENTSUB_URL");
	struct dstr url = {0};
	dstr_copy(&url, env && *env ? env : DEFAULT_WS);
	char (*ids)[80] = bzalloc(64 * 80);
	int idpos = 0, backoff = 1;
	bool resubscribe = true;

	while (!r->stop) {
		char err[256] = "";
		alt_ws_t *ws = alt_ws_connect(url.array, err, sizeof(err));
		if (!ws) {
			blog(LOG_WARNING, "[Alertatron] Twitch: no conecta (%s); reintento en %d s", err, backoff);
			sleep_interruptible(r, backoff * 1000);
			backoff = backoff < 60 ? backoff * 2 : 60;
			dstr_copy(&url, env && *env ? env : DEFAULT_WS);
			resubscribe = true;
			continue;
		}
		set_ws(r, ws);
		int keepalive = 10;
		uint64_t last = os_gettime_ns();
		bool reconnect_to = false;
		while (!r->stop) {
			char *m = NULL;
			int got = alt_ws_recv(ws, &m, 500);
			if (got < 0)
				break;
			uint64_t now = os_gettime_ns();
			if (got == 0) {
				if (now - last > (uint64_t)(keepalive + 5) * 1000000000ULL) {
					blog(LOG_WARNING, "[Alertatron] Twitch: sin keepalive, reconecto");
					break;
				}
				continue;
			}
			last = now;
			obs_data_t *d = obs_data_create_from_json(m);
			bfree(m);
			if (!d)
				continue;
			obs_data_t *meta = obs_data_get_obj(d, "metadata");
			obs_data_t *pl = obs_data_get_obj(d, "payload");
			const char *mt = meta ? obs_data_get_string(meta, "message_type") : "";
			if (strcmp(mt, "session_welcome") == 0 && pl) {
				obs_data_t *s = obs_data_get_obj(pl, "session");
				if (s) {
					int ka = (int)obs_data_get_int(s, "keepalive_timeout_seconds");
					if (ka > 0)
						keepalive = ka;
					if (resubscribe) {
						int n = subscribe_all(r, obs_data_get_string(s, "id"));
						blog(LOG_INFO, "[Alertatron] Twitch conectado: %d eventos activos", n);
					} else {
						blog(LOG_INFO, "[Alertatron] Twitch: reconectado sin perder eventos");
					}
					os_atomic_set_long(&r->connected, 1);
					backoff = 1;
					obs_data_release(s);
				}
			} else if (strcmp(mt, "session_reconnect") == 0 && pl) {
				/* Twitch cambia de servidor: las suscripciones se conservan */
				obs_data_t *s = obs_data_get_obj(pl, "session");
				const char *ru = s ? obs_data_get_string(s, "reconnect_url") : "";
				if (ru && *ru) {
					dstr_copy(&url, ru);
					reconnect_to = true;
				}
				obs_data_release(s);
			} else if (strcmp(mt, "notification") == 0 && pl) {
				const char *id = obs_data_get_string(meta, "message_id");
				obs_data_t *sub = obs_data_get_obj(pl, "subscription");
				obs_data_t *e = obs_data_get_obj(pl, "event");
				struct alt_event ev = {0};
				if (sub && e && !seen(ids, &idpos, id) &&
				    parse_event(obs_data_get_string(sub, "type"), e, &ev)) {
					snprintf(ev.id, sizeof(ev.id), "%s", id);
					ev.time_ns = os_gettime_ns();
					emit(r, &ev);
				}
				obs_data_release(sub);
				obs_data_release(e);
			} else if (strcmp(mt, "revocation") == 0 && pl) {
				obs_data_t *sub = obs_data_get_obj(pl, "subscription");
				blog(LOG_WARNING, "[Alertatron] Twitch retiro %s (%s)",
				     sub ? obs_data_get_string(sub, "type") : "?",
				     sub ? obs_data_get_string(sub, "status") : "?");
				obs_data_release(sub);
			}
			obs_data_release(meta);
			obs_data_release(pl);
			obs_data_release(d);
			if (reconnect_to)
				break;
		}
		set_ws(r, NULL);
		alt_ws_close(ws);
		os_atomic_set_long(&r->connected, 0);
		if (reconnect_to) {
			resubscribe = false; /* la nueva sesion trae las suscripciones */
		} else if (!r->stop) {
			/* Corte: los eventos del hueco se pierden; nueva sesion */
			resubscribe = true;
			dstr_copy(&url, env && *env ? env : DEFAULT_WS);
			sleep_interruptible(r, backoff * 1000);
			backoff = backoff < 60 ? backoff * 2 : 60;
		}
	}
	bfree(ids);
	dstr_free(&url);
	run_release(r);
	return NULL;
}

void alt_eventsub_start(const struct alt_eventsub_config *cfg, alt_event_cb cb, void *data)
{
	int slot = cfg->account;
	if (slot < 0 || slot >= ALT_MAX_ACCOUNTS)
		return;
	alt_eventsub_stop(slot);
	struct run *r = bzalloc(sizeof(*r));
	r->cfg = *cfg;
	r->refs = 2; /* el hilo + g_run */
	pthread_mutex_init(&r->ws_mtx, NULL);
	pthread_mutex_lock(&g_cb_mtx);
	g_cb = cb;
	g_cb_data = data;
	pthread_mutex_unlock(&g_cb_mtx);
	pthread_t th;
	if (pthread_create(&th, NULL, thread_main, r) != 0) {
		pthread_mutex_destroy(&r->ws_mtx);
		bfree(r);
		return;
	}
	pthread_detach(th);
	pthread_mutex_lock(&g_mtx);
	g_run[slot] = r;
	pthread_mutex_unlock(&g_mtx);
}

void alt_eventsub_stop(int slot)
{
	if (slot < 0) {
		for (int i = 0; i < ALT_MAX_ACCOUNTS; i++)
			alt_eventsub_stop(i);
		return;
	}
	if (slot >= ALT_MAX_ACCOUNTS)
		return;
	pthread_mutex_lock(&g_mtx);
	struct run *r = g_run[slot];
	g_run[slot] = NULL;
	pthread_mutex_unlock(&g_mtx);
	if (!r)
		return;
	os_atomic_set_long(&r->stop, 1);
	pthread_mutex_lock(&r->ws_mtx);
	alt_ws_abort(r->ws);
	pthread_mutex_unlock(&r->ws_mtx);
	/* Tras esto el hilo ya no llamara al callback (emit mira r->stop con
	 * g_cb_mtx cogido): se espera a que acabe uno en curso */
	pthread_mutex_lock(&g_cb_mtx);
	pthread_mutex_unlock(&g_cb_mtx);
	run_release(r);
}

bool alt_eventsub_connected(int slot)
{
	if (slot < 0 || slot >= ALT_MAX_ACCOUNTS)
		return false;
	pthread_mutex_lock(&g_mtx);
	bool c = g_run[slot] && g_run[slot]->connected;
	pthread_mutex_unlock(&g_mtx);
	return c;
}
