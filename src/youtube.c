/* Alertatron by DarthPoti - YouTube (beta)
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * De serie lee el chat publico del directo igual que la pagina de YouTube
 * (sin clave ni cupo; no es una API oficial: va marcado como beta). Ahi salen
 * los Super Chats, Super Stickers, miembros nuevos, hitos, membresias
 * regaladas y regalos. Opcion avanzada: con una clave propia de Google se usa
 * la API oficial (liveChatMessages.list); si falla o se acaba el cupo, vuelve
 * sola a la lectura publica. Los suscriptores nuevos no salen en el chat:
 * YouTube no los da sin iniciar sesion. */
#include "plat.h"
#include "http.h"
#include <obs.h>
#include <util/bmem.h>
#include <util/dstr.h>
#include <util/platform.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define YT_UA "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36"
#define YT_HEADERS "User-Agent: " YT_UA "\r\nAccept-Language: es-ES,es;q=0.9,en;q=0.8\r\nCookie: SOCS=CAI"

static const char *yt_base(void)
{
	const char *e = getenv("ALERTATRON_YOUTUBE_URL"); /* pruebas */
	return e && *e ? e : "https://www.youtube.com";
}

static const char *api_base(void)
{
	const char *e = getenv("ALERTATRON_YOUTUBE_API"); /* pruebas */
	return e && *e ? e : "https://www.googleapis.com/youtube/v3";
}

static bool is_video_id(const char *s, size_t n)
{
	if (n != 11)
		return false;
	for (size_t i = 0; i < n; i++)
		if (!isalnum((unsigned char)s[i]) && s[i] != '-' && s[i] != '_')
			return false;
	return true;
}

/* Lo que escribe el usuario (@canal, enlace del canal o del directo) -> pagina */
static char *yt_page_url(const char *in)
{
	struct dstr u = {0};
	const char *b = yt_base();
	const char *v = strstr(in, "v=");
	const char *be = strstr(in, "youtu.be/");
	const char *live = strstr(in, "/live/");
	const char *at = strchr(in, '@');
	const char *ch = strstr(in, "channel/");
	if (v && is_video_id(v + 2, strcspn(v + 2, "&#?/ ")))
		dstr_printf(&u, "%s/watch?v=%.11s", b, v + 2);
	else if (be)
		dstr_printf(&u, "%s/watch?v=%.11s", b, be + 9);
	else if (live && is_video_id(live + 6, strcspn(live + 6, "&#?/ ")))
		dstr_printf(&u, "%s/watch?v=%.11s", b, live + 6);
	else if (at)
		dstr_printf(&u, "%s/@%.*s/live", b, (int)strcspn(at + 1, "/?# "), at + 1);
	else if (ch)
		dstr_printf(&u, "%s/channel/%.*s/live", b, (int)strcspn(ch + 8, "/?# "), ch + 8);
	else if (strncmp(in, "UC", 2) == 0 && strlen(in) == 24)
		dstr_printf(&u, "%s/channel/%s/live", b, in);
	else if (is_video_id(in, strlen(in)))
		dstr_printf(&u, "%s/watch?v=%s", b, in);
	else
		dstr_printf(&u, "%s/@%s/live", b, in);
	return u.array;
}

/* "5,00 €", "€5.00", "US$1,000.00", "¥1,000" -> 5, 5, 1000, 1000 */
static int64_t money_units(const char *s)
{
	char digits[32];
	size_t n = 0, after_sep = 0;
	bool had_sep = false;
	int64_t whole = 0;
	for (const char *p = s; *p && n + 1 < sizeof(digits); p++) {
		if (*p >= '0' && *p <= '9') {
			digits[n++] = *p;
			if (had_sep)
				after_sep++;
		} else if ((*p == '.' || *p == ',') && n) {
			had_sep = true;
			after_sep = 0;
		} else if (n && *p != ' ' && *p != '\xc2' && *p != '\xa0') {
			break;
		}
	}
	digits[n] = 0;
	/* dos cifras tras el ultimo separador = centimos */
	if (had_sep && after_sep == 2 && n >= 2)
		digits[n - 2] = 0;
	whole = atoll(digits);
	return whole;
}

static int first_number(const char *s)
{
	while (*s && !(*s >= '0' && *s <= '9'))
		s++;
	return atoi(s);
}

static void runs_text(obs_data_t *parent, const char *key, char *out, size_t n)
{
	struct dstr t = {0};
	dstr_copy(&t, "");
	obs_data_t *o = obs_data_get_obj(parent, key);
	const char *simple = o ? obs_data_get_string(o, "simpleText") : "";
	if (*simple)
		dstr_cat(&t, simple);
	obs_data_array_t *runs = o ? obs_data_get_array(o, "runs") : NULL;
	size_t cnt = obs_data_array_count(runs);
	for (size_t i = 0; i < cnt; i++) {
		obs_data_t *r = obs_data_array_item(runs, i);
		const char *txt = obs_data_get_string(r, "text");
		obs_data_t *emoji = obs_data_get_obj(r, "emoji");
		if (*txt) {
			dstr_cat(&t, txt);
		} else if (emoji) {
			const char *id = obs_data_get_string(emoji, "emojiId");
			if (id && (unsigned char)id[0] >= 0x80)
				dstr_cat(&t, id); /* emoji Unicode */
		}
		obs_data_release(emoji);
		obs_data_release(r);
	}
	obs_data_array_release(runs);
	obs_data_release(o);
	snprintf(out, n, "%s", t.array ? t.array : "");
	dstr_free(&t);
}

/* Un elemento del chat publico -> evento. true si es alerta. Expuesta para pruebas. */
bool alt_youtube_item(obs_data_t *item, struct alt_event *ev);
bool alt_youtube_item(obs_data_t *item, struct alt_event *ev)
{
	memset(ev, 0, sizeof(*ev));
	obs_data_t *r;
	bool ok = false;
	if ((r = obs_data_get_obj(item, "liveChatPaidMessageRenderer"))) {
		ev->kind = ALT_SUPERCHAT;
		runs_text(r, "purchaseAmountText", ev->detail, sizeof(ev->detail));
		runs_text(r, "message", ev->message, sizeof(ev->message));
		ok = true;
	} else if ((r = obs_data_get_obj(item, "liveChatPaidStickerRenderer"))) {
		ev->kind = ALT_SUPERSTICKER;
		runs_text(r, "purchaseAmountText", ev->detail, sizeof(ev->detail));
		ok = true;
	} else if ((r = obs_data_get_obj(item, "liveChatMembershipItemRenderer"))) {
		char head[160];
		runs_text(r, "headerPrimaryText", head, sizeof(head));
		if (head[0]) { /* "Miembro desde hace 12 meses" */
			ev->kind = ALT_MEMBER_MILESTONE;
			ev->months = first_number(head);
			snprintf(ev->detail, sizeof(ev->detail), "%.127s", head);
			runs_text(r, "message", ev->message, sizeof(ev->message));
		} else {
			ev->kind = ALT_MEMBER;
			runs_text(r, "headerSubtext", ev->detail, sizeof(ev->detail));
		}
		ok = true;
	} else if ((r = obs_data_get_obj(item, "liveChatSponsorshipsGiftPurchaseAnnouncementRenderer"))) {
		obs_data_t *h = obs_data_get_obj(r, "header");
		obs_data_t *hr = h ? obs_data_get_obj(h, "liveChatSponsorshipsHeaderRenderer") : NULL;
		if (hr) {
			ev->kind = ALT_MEMBER_GIFT;
			char prim[160];
			runs_text(hr, "primaryText", prim, sizeof(prim)); /* "Ha regalado 5 membresías" */
			ev->amount = first_number(prim);
			if (ev->amount < 1)
				ev->amount = 1;
			snprintf(ev->detail, sizeof(ev->detail), "%.127s", prim);
			runs_text(hr, "authorName", ev->user, sizeof(ev->user));
			ok = true;
		}
		obs_data_release(hr);
		obs_data_release(h);
	}
	if (r) {
		snprintf(ev->id, sizeof(ev->id), "%s", obs_data_get_string(r, "id"));
		if (!ev->user[0])
			runs_text(r, "authorName", ev->user, sizeof(ev->user));
		if (ev->kind == ALT_SUPERCHAT || ev->kind == ALT_SUPERSTICKER)
			ev->amount = money_units(ev->detail);
		obs_data_release(r);
		return ok;
	}
	/* Regalos de YouTube (Jewels) */
	obs_data_t *g = obs_data_get_obj(item, "giftMessageViewModel");
	if (g) {
		ev->kind = ALT_GIFT;
		snprintf(ev->id, sizeof(ev->id), "%s", obs_data_get_string(g, "id"));
		obs_data_t *an = obs_data_get_obj(g, "authorName");
		obs_data_t *tx = obs_data_get_obj(g, "text");
		snprintf(ev->user, sizeof(ev->user), "%s", an ? obs_data_get_string(an, "content") : "");
		size_t l = strlen(ev->user);
		while (l && ev->user[l - 1] == ' ')
			ev->user[--l] = 0;
		snprintf(ev->detail, sizeof(ev->detail), "%s", tx ? obs_data_get_string(tx, "content") : "");
		ev->amount = first_number(ev->detail);
		obs_data_release(an);
		obs_data_release(tx);
		obs_data_release(g);
		ok = true;
	}
	return ok;
}

/* ---------- lectura publica ---------- */

static bool find_live(const char *page, char **video, char **ver, char **cont)
{
	*video = *ver = *cont = NULL;
	const char *chat = strstr(page, "\"liveChatRenderer\":{");
	if (!chat)
		return false;
	*cont = alt_extract_between(chat, "\"continuation\":\"", '"');
	*ver = alt_extract_between(page, "\"INNERTUBE_CLIENT_VERSION\":\"", '"');
	const char *cv = strstr(page, "\"currentVideoEndpoint\":");
	*video = cv ? alt_extract_between(cv, "\"videoId\":\"", '"') : NULL;
	return *cont && *ver;
}

/* Lee el chat publico hasta que acaba el directo o hay que parar */
static void public_chat(struct alt_plat_run *r, const char *ver, char *cont)
{
	int fails = 0;
	long status = 0;
	struct dstr url = {0};
	dstr_printf(&url, "%s/youtubei/v1/live_chat/get_live_chat?prettyPrint=false", yt_base());
	while (!alt_plat_stopping(r) && cont && fails < 5) {
		struct dstr body = {0};
		dstr_printf(&body,
			    "{\"context\":{\"client\":{\"clientName\":\"WEB\",\"clientVersion\":\"%s\",\"hl\":\"es\"}},\"continuation\":\"%s\"}",
			    ver, cont);
		char *resp = alt_http("POST", url.array, YT_HEADERS "\r\nContent-Type: application/json", body.array,
				      &status);
		dstr_free(&body);
		obs_data_t *d = resp && status == 200 ? obs_data_create_from_json(resp) : NULL;
		bfree(resp);
		obs_data_t *cc = d ? obs_data_get_obj(d, "continuationContents") : NULL;
		obs_data_t *lc = cc ? obs_data_get_obj(cc, "liveChatContinuation") : NULL;
		int wait = 3000;
		if (!lc) {
			fails++;
			wait = 5000 * fails;
		} else {
			fails = 0;
			obs_data_array_t *acts = obs_data_get_array(lc, "actions");
			size_t n = obs_data_array_count(acts);
			for (size_t i = 0; i < n; i++) {
				obs_data_t *a = obs_data_array_item(acts, i);
				obs_data_t *add = obs_data_get_obj(a, "addChatItemAction");
				obs_data_t *item = add ? obs_data_get_obj(add, "item") : NULL;
				struct alt_event ev;
				if (item && alt_youtube_item(item, &ev))
					alt_plat_emit(r, &ev);
				obs_data_release(item);
				obs_data_release(add);
				obs_data_release(a);
			}
			obs_data_array_release(acts);
			bfree(cont);
			cont = NULL;
			obs_data_array_t *conts = obs_data_get_array(lc, "continuations");
			obs_data_t *c0 = obs_data_array_count(conts) ? obs_data_array_item(conts, 0) : NULL;
			static const char *kinds[] = {"invalidationContinuationData", "timedContinuationData",
						      "reloadContinuationData"};
			for (size_t k = 0; c0 && k < 3 && !cont; k++) {
				obs_data_t *kd = obs_data_get_obj(c0, kinds[k]);
				if (kd) {
					const char *s = obs_data_get_string(kd, "continuation");
					if (*s)
						cont = bstrdup(s);
					long long to = obs_data_get_int(kd, "timeoutMs");
					if (to > 0)
						wait = to < 3000 ? (int)to : 3000;
				}
				obs_data_release(kd);
			}
			obs_data_release(c0);
			obs_data_array_release(conts);
		}
		obs_data_release(lc);
		obs_data_release(cc);
		obs_data_release(d);
		if (!alt_plat_sleep(r, wait))
			break;
	}
	bfree(cont);
	dstr_free(&url);
}

/* ---------- API oficial con clave propia ---------- */

static bool api_item(obs_data_t *it, struct alt_event *ev)
{
	memset(ev, 0, sizeof(*ev));
	obs_data_t *sn = obs_data_get_obj(it, "snippet");
	obs_data_t *au = obs_data_get_obj(it, "authorDetails");
	if (!sn) {
		obs_data_release(au);
		return false;
	}
	bool ok = true;
	const char *type = obs_data_get_string(sn, "type");
	obs_data_t *x = NULL;
	if (!strcmp(type, "superChatEvent") && (x = obs_data_get_obj(sn, "superChatDetails"))) {
		ev->kind = ALT_SUPERCHAT;
		snprintf(ev->detail, sizeof(ev->detail), "%s", obs_data_get_string(x, "amountDisplayString"));
		snprintf(ev->message, sizeof(ev->message), "%s", obs_data_get_string(x, "userComment"));
		ev->amount = alt_json_int(x, "amountMicros") / 1000000;
	} else if (!strcmp(type, "superStickerEvent") && (x = obs_data_get_obj(sn, "superStickerDetails"))) {
		ev->kind = ALT_SUPERSTICKER;
		snprintf(ev->detail, sizeof(ev->detail), "%s", obs_data_get_string(x, "amountDisplayString"));
		ev->amount = alt_json_int(x, "amountMicros") / 1000000;
	} else if (!strcmp(type, "newSponsorEvent") && (x = obs_data_get_obj(sn, "newSponsorDetails"))) {
		ev->kind = ALT_MEMBER;
		snprintf(ev->detail, sizeof(ev->detail), "%s", obs_data_get_string(x, "memberLevelName"));
	} else if (!strcmp(type, "memberMilestoneChatEvent") && (x = obs_data_get_obj(sn, "memberMilestoneChatDetails"))) {
		ev->kind = ALT_MEMBER_MILESTONE;
		ev->months = (int)alt_json_int(x, "memberMonth");
		snprintf(ev->detail, sizeof(ev->detail), "%s", obs_data_get_string(x, "memberLevelName"));
		snprintf(ev->message, sizeof(ev->message), "%s", obs_data_get_string(x, "userComment"));
	} else if (!strcmp(type, "membershipGiftingEvent") && (x = obs_data_get_obj(sn, "membershipGiftingDetails"))) {
		ev->kind = ALT_MEMBER_GIFT;
		ev->amount = alt_json_int(x, "giftMembershipsCount");
		snprintf(ev->detail, sizeof(ev->detail), "%s", obs_data_get_string(x, "giftMembershipsLevelName"));
	} else {
		ok = false;
	}
	if (ok) {
		snprintf(ev->id, sizeof(ev->id), "%s", obs_data_get_string(it, "id"));
		snprintf(ev->user, sizeof(ev->user), "%s", au ? obs_data_get_string(au, "displayName") : "");
	}
	obs_data_release(x);
	obs_data_release(sn);
	obs_data_release(au);
	return ok;
}

/* Devuelve false si la clave no sirve (para volver a la lectura publica) */
static bool official_chat(struct alt_plat_run *r, const char *key, const char *video)
{
	long status = 0;
	struct dstr url = {0};
	char *k = alt_url_encode(key);
	dstr_printf(&url, "%s/videos?part=liveStreamingDetails&id=%s&key=%s", api_base(), video, k);
	char *resp = alt_http("GET", url.array, NULL, NULL, &status);
	char *chat = resp && status == 200 ? alt_extract_between(resp, "\"activeLiveChatId\": \"", '"') : NULL;
	if (!chat && resp && status == 200)
		chat = alt_extract_between(resp, "\"activeLiveChatId\":\"", '"');
	if (status != 200)
		blog(LOG_WARNING, "[Alertatron] YouTube: la clave propia no funciona (HTTP %ld)", status);
	bfree(resp);
	if (!chat) {
		bfree(k);
		dstr_free(&url);
		return status == 200; /* sin chat activo no es culpa de la clave */
	}
	alt_plat_state(r, ALT_PS_CONNECTED, "Estado.YouTubeConectadoApi", NULL);
	char *token = NULL;
	bool first = true, ok = true;
	while (!alt_plat_stopping(r)) {
		dstr_printf(&url, "%s/liveChat/messages?liveChatId=%s&part=snippet,authorDetails&maxResults=200&key=%s%s%s",
			    api_base(), chat, k, token ? "&pageToken=" : "", token ? token : "");
		resp = alt_http("GET", url.array, NULL, NULL, &status);
		obs_data_t *d = resp && status == 200 ? obs_data_create_from_json(resp) : NULL;
		if (!d) {
			bool quota = resp && strstr(resp, "quota");
			blog(LOG_WARNING, "[Alertatron] YouTube API: HTTP %ld%s", status, quota ? " (cupo agotado)" : "");
			bfree(resp);
			ok = status != 403 && status != 400 ? true : false;
			if (status == 403 && !quota)
				ok = true; /* chat terminado o desactivado */
			if (quota)
				ok = false;
			break;
		}
		bfree(resp);
		if (!first) { /* la primera pagina es historial: no se repite */
			obs_data_array_t *items = obs_data_get_array(d, "items");
			size_t n = obs_data_array_count(items);
			for (size_t i = 0; i < n; i++) {
				obs_data_t *it = obs_data_array_item(items, i);
				struct alt_event ev;
				if (api_item(it, &ev))
					alt_plat_emit(r, &ev);
				obs_data_release(it);
			}
			obs_data_array_release(items);
		}
		first = false;
		bfree(token);
		const char *nt = obs_data_get_string(d, "nextPageToken");
		token = nt && *nt ? bstrdup(nt) : NULL;
		bool offline = obs_data_has_user_value(d, "offlineAt");
		long long wait = obs_data_get_int(d, "pollingIntervalMillis");
		obs_data_release(d);
		if (offline || !token)
			break;
		/* cada consulta gasta 5 del cupo de 10.000: una cada 15 s = ~8 h al dia */
		if (wait < 15000)
			wait = 15000;
		if (!alt_plat_sleep(r, (int)wait))
			break;
	}
	bfree(token);
	bfree(chat);
	bfree(k);
	dstr_free(&url);
	return ok;
}

void alt_run_youtube(struct alt_plat_run *r)
{
	char *page_url = yt_page_url(alt_plat_field(r, ALT_PF_CHANNEL));
	bool use_key = alt_plat_field(r, ALT_PF_KEY)[0] != 0;
	while (!alt_plat_stopping(r)) {
		alt_plat_state(r, ALT_PS_CONNECTING, "Estado.YouTubeBuscando", NULL);
		long status = 0;
		char *page = alt_http("GET", page_url, YT_HEADERS, NULL, &status);
		char *video = NULL, *ver = NULL, *cont = NULL;
		bool live = page && status == 200 && find_live(page, &video, &ver, &cont);
		bfree(page);
		if (!live) {
			bfree(video);
			bfree(ver);
			bfree(cont);
			bool missing = status == 404;
			alt_plat_state(r, missing ? ALT_PS_ERROR : ALT_PS_WAITING,
				       missing ? "Estado.YouTubeNoExiste" : "Estado.YouTubeEsperando", NULL);
			if (!alt_plat_sleep(r, 60000))
				break;
			continue;
		}
		blog(LOG_INFO, "[Alertatron] YouTube: directo encontrado (%s)", video ? video : "?");
		if (use_key && video && *video) {
			if (!official_chat(r, alt_plat_field(r, ALT_PF_KEY), video)) {
				use_key = false; /* clave mala o sin cupo: hasta reconectar, lectura publica */
				blog(LOG_WARNING, "[Alertatron] YouTube: paso a la lectura publica");
			} else {
				bfree(video);
				bfree(ver);
				bfree(cont);
				if (!alt_plat_sleep(r, 10000))
					break;
				continue;
			}
		}
		alt_plat_state(r, ALT_PS_CONNECTED, "Estado.YouTubeConectado",
			       NULL);
		public_chat(r, ver, cont); /* libera cont */
		bfree(video);
		bfree(ver);
		if (!alt_plat_stopping(r))
			alt_plat_state(r, ALT_PS_WAITING, "Estado.YouTubeEsperando", NULL);
		if (!alt_plat_sleep(r, 10000))
			break;
	}
	bfree(page_url);
	alt_plat_state(r, ALT_PS_STOPPED, "", NULL);
}
