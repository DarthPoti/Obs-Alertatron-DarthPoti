/* Alertatron by DarthPoti - TikTok a traves de TikFinity (gratis, de terceros)
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * TikTok no tiene API oficial de directos. La app de escritorio de TikFinity
 * (zerody.one, no es nuestra) se conecta al directo y reparte los eventos en
 * un WebSocket local (ws://127.0.0.1:21213/) con mensajes
 * {"event":"gift","data":{...}}. Alertatron solo escucha ahi: si TikFinity
 * esta cerrado o falla, solo dejan de salir las alertas de TikTok. */
#include "plat.h"
#include <obs.h>
#include <util/bmem.h>
#include <util/dstr.h>
#include <util/platform.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Busca un texto en data o en data.user / data.giftDetails (los dos formatos) */
static const char *str2(obs_data_t *d, const char *sub, const char *key)
{
	const char *s = obs_data_get_string(d, key);
	if (s && *s)
		return s;
	obs_data_t *o = sub ? obs_data_get_obj(d, sub) : NULL;
	s = o ? obs_data_get_string(o, key) : "";
	obs_data_release(o); /* d conserva la cadena */
	return s ? s : "";
}

static long long int2(obs_data_t *d, const char *sub, const char *key)
{
	long long v = alt_json_int(d, key);
	if (v)
		return v;
	obs_data_t *o = sub ? obs_data_get_obj(d, sub) : NULL;
	v = o ? alt_json_int(o, key) : 0;
	obs_data_release(o);
	return v;
}

static bool bool2(obs_data_t *d, const char *key)
{
	if (!obs_data_has_user_value(d, key))
		return false;
	const char *s = obs_data_get_string(d, key);
	if (s && *s)
		return !strcmp(s, "true") || !strcmp(s, "1");
	return obs_data_get_bool(d, key) || obs_data_get_int(d, key) != 0;
}

bool alt_tiktok_parse(const char *json, struct alt_event *ev)
{
	memset(ev, 0, sizeof(*ev));
	obs_data_t *m = obs_data_create_from_json(json);
	if (!m)
		return false;
	const char *name = obs_data_get_string(m, "event");
	if (!*name)
		name = obs_data_get_string(m, "type");
	obs_data_t *d = obs_data_get_obj(m, "data");
	if (!d) {
		d = m;
		obs_data_addref(d);
	}
	bool ok = false;
	const char *nick = str2(d, "user", "nickname");
	const char *uid = str2(d, "user", "uniqueId");
	snprintf(ev->user, sizeof(ev->user), "%s", *nick ? nick : uid);
	const char *msg_id = str2(d, "common", "msgId");
	snprintf(ev->id, sizeof(ev->id), "%s", msg_id);

	if (!strcmp(name, "gift")) {
		/* regalos en racha (giftType 1): solo al terminar la racha */
		long long type = int2(d, "giftDetails", "giftType");
		if (type == 1 && !bool2(d, "repeatEnd"))
			goto out;
		long long rep = int2(d, NULL, "repeatCount");
		if (rep < 1)
			rep = 1;
		long long dia = int2(d, "giftDetails", "diamondCount");
		ev->kind = ALT_GIFT;
		ev->count = (int)rep;
		ev->amount = dia * rep;
		const char *g = str2(d, "giftDetails", "giftName");
		if (*g)
			snprintf(ev->detail, sizeof(ev->detail), rep > 1 ? "%s x%lld" : "%s", g, rep);
		if (!ev->id[0])
			snprintf(ev->id, sizeof(ev->id), "g:%s:%lld:%lld", uid, int2(d, NULL, "giftId"), rep);
		ok = true;
	} else if (!strcmp(name, "follow")) {
		ev->kind = ALT_FOLLOW;
		if (!ev->id[0])
			snprintf(ev->id, sizeof(ev->id), "f:%s", uid); /* una vez por persona */
		ok = true;
	} else if (!strcmp(name, "share")) {
		ev->kind = ALT_SHARE;
		ok = true;
	} else if (!strcmp(name, "social")) {
		/* formato antiguo: el tipo va en displayType */
		const char *dt = obs_data_get_string(d, "displayType");
		if (strstr(dt, "follow"))
			ev->kind = ALT_FOLLOW, ok = true;
		else if (strstr(dt, "share"))
			ev->kind = ALT_SHARE, ok = true;
	} else if (!strcmp(name, "subscribe")) {
		ev->kind = ALT_SUB;
		ev->months = (int)int2(d, NULL, "subMonth");
		if (ev->months < 1)
			ev->months = 1;
		ev->tier = 1;
		ok = true;
	} else if (!strcmp(name, "like")) {
		ev->kind = ALT_LIKE;
		ev->amount = int2(d, NULL, "likeCount");
		ok = ev->amount > 0;
	} else if (!strcmp(name, "member")) {
		ev->kind = ALT_JOIN;
		if (!ev->id[0])
			snprintf(ev->id, sizeof(ev->id), "j:%s", uid);
		ok = true;
	} else if (!strcmp(name, "envelope")) {
		ev->kind = ALT_TREASURE;
		ev->amount = int2(d, "envelopeInfo", "diamondCount");
		if (!ev->amount)
			ev->amount = int2(d, "envelopeInfo", "coins");
		ok = true;
	}
out:
	obs_data_release(d);
	obs_data_release(m);
	return ok;
}

void alt_run_tiktok(struct alt_plat_run *r)
{
	const char *addr = alt_plat_field(r, ALT_PF_CHANNEL);
	struct dstr url = {0};
	if (strncmp(addr, "ws://", 5) == 0 || strncmp(addr, "wss://", 6) == 0)
		dstr_copy(&url, addr);
	else
		dstr_printf(&url, "ws://%s/", *addr ? addr : "127.0.0.1:21213");
	bool warned = false;
	while (!alt_plat_stopping(r)) {
		char err[256] = "";
		alt_ws_t *ws = alt_ws_connect(url.array, err, sizeof(err));
		if (!ws) {
			if (!warned)
				blog(LOG_INFO, "[Alertatron] TikTok: TikFinity no responde en %s (%s)", url.array, err);
			warned = true;
			alt_plat_state(r, ALT_PS_WAITING, "Estado.TikTokSinTikFinity", NULL);
			if (!alt_plat_sleep(r, 5000))
				break;
			continue;
		}
		warned = false;
		alt_plat_set_ws(r, ws);
		alt_plat_state(r, ALT_PS_CONNECTED, "Estado.TikTokConectado", NULL);
		blog(LOG_INFO, "[Alertatron] TikTok: conectado a TikFinity (%s)", url.array);
		while (!alt_plat_stopping(r)) {
			char *m = NULL;
			int rc = alt_ws_recv(ws, &m, 1000);
			if (rc < 0)
				break;
			if (rc == 0)
				continue;
			struct alt_event ev;
			if (alt_tiktok_parse(m, &ev))
				alt_plat_emit(r, &ev);
			bfree(m);
		}
		alt_plat_set_ws(r, NULL);
		alt_ws_close(ws);
		if (!alt_plat_stopping(r)) {
			blog(LOG_INFO, "[Alertatron] TikTok: TikFinity se ha cerrado, espero a que vuelva");
			alt_plat_state(r, ALT_PS_WAITING, "Estado.TikTokSinTikFinity", NULL);
			if (!alt_plat_sleep(r, 3000))
				break;
		}
	}
	dstr_free(&url);
	alt_plat_state(r, ALT_PS_STOPPED, "", NULL);
}
