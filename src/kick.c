/* Alertatron by DarthPoti - Kick (eventos oficiales por webhook, via el rele)
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Kick solo manda los eventos por webhook a una URL publica. El rele de
 * Alertatron (Cloudflare, carpeta rele/) los recibe, comprueba la firma de
 * Kick y los reenvia por WebSocket a este hilo. No hace falta iniciar
 * sesion: basta con el nombre del canal. */
#include "plat.h"
#include "version.h"
#include <obs.h>
#include <util/bmem.h>
#include <util/dstr.h>
#include <util/platform.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#ifndef ALERTATRON_KICK_RELE
#define ALERTATRON_KICK_RELE "wss://alertatron.codepoti.com/kick/ws"
#endif

/* "https://kick.com/DarthPoti" o "@DarthPoti" -> "darthpoti" */
static void kick_slug(const char *in, char *out, size_t n)
{
	const char *s = strstr(in, "kick.com/");
	s = s ? s + 9 : in;
	while (*s == '@' || *s == ' ')
		s++;
	size_t o = 0;
	for (; *s && *s != '/' && *s != '?' && *s != '#' && *s != ' ' && o + 1 < n; s++)
		if (isalnum((unsigned char)*s) || *s == '_' || *s == '-')
			out[o++] = (char)tolower((unsigned char)*s);
	out[o] = 0;
}

static const char *user_of(obs_data_t *d, const char *key, obs_data_t **hold)
{
	obs_data_t *u = obs_data_get_obj(d, key);
	*hold = u;
	if (!u || obs_data_get_bool(u, "is_anonymous"))
		return "";
	return obs_data_get_string(u, "username");
}

bool alt_kick_parse(const char *json, struct alt_event *ev)
{
	memset(ev, 0, sizeof(*ev));
	obs_data_t *m = obs_data_create_from_json(json);
	if (!m)
		return false;
	bool ok = false;
	const char *t = obs_data_get_string(m, "t");
	const char *tipo = obs_data_get_string(m, "tipo");
	obs_data_t *d = obs_data_get_obj(m, "datos");
	obs_data_t *u = NULL;
	if (strcmp(t, "ev") != 0 || !d)
		goto out;
	snprintf(ev->id, sizeof(ev->id), "%s", obs_data_get_string(m, "id"));
	if (!strcmp(tipo, "channel.followed")) {
		ev->kind = ALT_FOLLOW;
		snprintf(ev->user, sizeof(ev->user), "%s", user_of(d, "follower", &u));
		ok = true;
	} else if (!strcmp(tipo, "channel.subscription.new") || !strcmp(tipo, "channel.subscription.renewal")) {
		bool renew = strstr(tipo, "renewal") != NULL;
		ev->kind = renew ? ALT_RESUB : ALT_SUB;
		snprintf(ev->user, sizeof(ev->user), "%s", user_of(d, "subscriber", &u));
		ev->months = (int)alt_json_int(d, "duration");
		if (ev->months < 1)
			ev->months = 1;
		ev->tier = 1;
		ok = true;
	} else if (!strcmp(tipo, "channel.subscription.gifts")) {
		ev->kind = ALT_SUB_GIFT;
		snprintf(ev->user, sizeof(ev->user), "%s", user_of(d, "gifter", &u));
		obs_data_array_t *g = obs_data_get_array(d, "giftees");
		ev->amount = (int64_t)obs_data_array_count(g);
		obs_data_array_release(g);
		if (ev->amount < 1)
			ev->amount = 1;
		ev->tier = 1;
		ok = true;
	} else if (!strcmp(tipo, "kicks.gifted")) {
		ev->kind = ALT_KICKS;
		snprintf(ev->user, sizeof(ev->user), "%s", user_of(d, "sender", &u));
		obs_data_t *g = obs_data_get_obj(d, "gift");
		if (g) {
			ev->amount = alt_json_int(g, "amount");
			snprintf(ev->detail, sizeof(ev->detail), "%s", obs_data_get_string(g, "name"));
			snprintf(ev->message, sizeof(ev->message), "%s", obs_data_get_string(g, "message"));
			obs_data_release(g);
		}
		ok = true;
	} else if (!strcmp(tipo, "channel.reward.redemption.updated")) {
		const char *st = obs_data_get_string(d, "status");
		if (!strcmp(st, "rejected"))
			goto out;
		ev->kind = ALT_REDEMPTION;
		/* pendiente y luego aceptado llegan con el mismo canje: una sola alerta */
		snprintf(ev->id, sizeof(ev->id), "canje:%s", obs_data_get_string(d, "id"));
		snprintf(ev->user, sizeof(ev->user), "%s", user_of(d, "redeemer", &u));
		snprintf(ev->message, sizeof(ev->message), "%s", obs_data_get_string(d, "user_input"));
		obs_data_t *rw = obs_data_get_obj(d, "reward");
		if (rw) {
			snprintf(ev->detail, sizeof(ev->detail), "%s", obs_data_get_string(rw, "title"));
			ev->amount = alt_json_int(rw, "cost");
			obs_data_release(rw);
		}
		ok = true;
	} else if (!strcmp(tipo, "livestream.status.updated")) {
		if (!obs_data_get_bool(d, "is_live"))
			goto out;
		ev->kind = ALT_STREAM_ON;
		snprintf(ev->user, sizeof(ev->user), "%s", user_of(d, "broadcaster", &u));
		snprintf(ev->detail, sizeof(ev->detail), "%s", obs_data_get_string(d, "title"));
		ok = true;
	}
out:
	obs_data_release(u);
	obs_data_release(d);
	obs_data_release(m);
	return ok;
}

void alt_run_kick(struct alt_plat_run *r)
{
	char slug[64];
	kick_slug(alt_plat_field(r, ALT_PF_CHANNEL), slug, sizeof(slug));
	if (!slug[0]) {
		alt_plat_state(r, ALT_PS_ERROR, "Estado.FaltaCanal", NULL);
		return;
	}
	const char *env = getenv("ALERTATRON_KICK_RELE");
	struct dstr url = {0};
	dstr_printf(&url, "%s?canal=%s&v=%s", env && *env ? env : ALERTATRON_KICK_RELE, slug, ALERTATRON_VERSION);
	int backoff = 2;
	while (!alt_plat_stopping(r)) {
		alt_plat_state(r, ALT_PS_CONNECTING, "Estado.KickConectando", slug);
		char err[256] = "";
		alt_ws_t *ws = alt_ws_connect(url.array, err, sizeof(err));
		if (!ws) {
			blog(LOG_WARNING, "[Alertatron] Kick: no conecta con el rele (%s)", err);
			/* el rele contesta 404 si el canal no existe */
			bool noexiste = strstr(err, "404") != NULL;
			alt_plat_state(r, ALT_PS_ERROR, noexiste ? "Estado.KickNoExiste" : "Estado.KickSinRele",
				       noexiste ? slug : err);
			if (!alt_plat_sleep(r, (noexiste ? 60 : backoff) * 1000))
				break;
			backoff = backoff < 60 ? backoff * 2 : 60;
			continue;
		}
		alt_plat_set_ws(r, ws);
		uint64_t last = os_gettime_ns(), last_ping = last;
		bool hello = false;
		while (!alt_plat_stopping(r)) {
			char *m = NULL;
			int rc = alt_ws_recv(ws, &m, 1000);
			uint64_t now = os_gettime_ns();
			if (rc < 0)
				break;
			if (rc == 0) {
				if (hello && now - last_ping > 30000000000ULL) {
					alt_ws_send_text(ws, "ping");
					last_ping = now;
				}
				if (now - last > 75000000000ULL) {
					blog(LOG_WARNING, "[Alertatron] Kick: el rele no responde, reconecto");
					break;
				}
				continue;
			}
			last = now;
			if (strcmp(m, "pong") == 0) {
				bfree(m);
				continue;
			}
			obs_data_t *d = obs_data_create_from_json(m);
			const char *t = d ? obs_data_get_string(d, "t") : "";
			if (!strcmp(t, "ok")) {
				hello = true;
				backoff = 2;
				const char *aviso = obs_data_get_string(d, "aviso");
				const char *nombre = obs_data_get_string(d, "canal");
				const char *visible = obs_data_get_string(d, "nombre");
				alt_plat_set_channel(r, visible && *visible ? visible : nombre);
				if (aviso && *aviso) {
					blog(LOG_WARNING, "[Alertatron] Kick: aviso del rele: %s", aviso);
					alt_plat_state(r, ALT_PS_WAITING, "Estado.KickAviso", nombre);
				} else {
					alt_plat_state(r, ALT_PS_CONNECTED, "Estado.KickConectado", nombre);
				}
				blog(LOG_INFO, "[Alertatron] Kick conectado al canal %s", nombre);
			} else if (!strcmp(t, "ev")) {
				struct alt_event ev;
				if (alt_kick_parse(m, &ev))
					alt_plat_emit(r, &ev);
			}
			obs_data_release(d);
			bfree(m);
		}
		alt_plat_set_ws(r, NULL);
		alt_ws_close(ws);
		if (alt_plat_stopping(r))
			break;
		alt_plat_state(r, ALT_PS_CONNECTING, "Estado.KickConectando", slug);
		if (!alt_plat_sleep(r, backoff * 1000))
			break;
		backoff = backoff < 60 ? backoff * 2 : 60;
	}
	dstr_free(&url);
	alt_plat_state(r, ALT_PS_STOPPED, "", NULL);
}
