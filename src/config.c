/* Alertatron by DarthPoti - ajustes de cada alerta (se guardan en el perfil)
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include "config.h"
#include <obs-module.h>
#include <util/dstr.h>
#include <util/platform.h>
#include <util/threading.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define T_(s) obs_module_text(s)

static pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
static struct alt_alert_cfg cfg[ALT_PLATFORMS][ALT_KIND_COUNT];

bool alt_kind_supported(enum alt_platform p, enum alt_kind k)
{
	switch (p) {
	case ALT_TWITCH:
		return k <= ALT_AD_BREAK;
	case ALT_KICK: /* lo que Kick manda por webhook (no tiene raids) */
		return k == ALT_FOLLOW || k == ALT_SUB || k == ALT_RESUB || k == ALT_SUB_GIFT || k == ALT_KICKS ||
		       k == ALT_REDEMPTION || k == ALT_STREAM_ON;
	case ALT_YOUTUBE: /* lo que sale en el chat publico del directo */
		return k == ALT_SUPERCHAT || k == ALT_SUPERSTICKER || k == ALT_MEMBER || k == ALT_MEMBER_MILESTONE ||
		       k == ALT_MEMBER_GIFT || k == ALT_GIFT;
	case ALT_TIKTOK: /* lo que reenvia TikFinity */
		return k == ALT_FOLLOW || k == ALT_SUB || k == ALT_GIFT || k == ALT_SHARE || k == ALT_LIKE ||
		       k == ALT_JOIN || k == ALT_TREASURE;
	}
	return false;
}

const char *alt_kind_label(enum alt_kind k)
{
	char key[64];
	snprintf(key, sizeof(key), "Evento.%s", alt_kind_name(k));
	return T_(key);
}

/* Nombre del evento en esa plataforma (en Kick y TikTok algunos cambian:
 * "Canje de recompensa", "Suscripción renovada"...) */
const char *alt_kind_label_on(enum alt_platform p, enum alt_kind k)
{
	char key[80];
	snprintf(key, sizeof(key), "Evento.%s.%s", alt_platform_name(p), alt_kind_name(k));
	const char *t = T_(key);
	if (t && strcmp(t, key) != 0)
		return t;
	return alt_kind_label(k);
}

static void set_look(struct alt_look *l, const char *title, const char *text)
{
	snprintf(l->tpl, sizeof(l->tpl), "tron-escaner");
	l->character[0] = 0;
	snprintf(l->title, sizeof(l->title), "%s", title);
	snprintf(l->text, sizeof(l->text), "%s", text);
	l->image[0] = l->sound[0] = 0;
	l->volume = 70;
	l->duration_ms = 6000;
}

static void defaults(void)
{
	memset(cfg, 0, sizeof(cfg));
	for (int p = 0; p < ALT_PLATFORMS; p++)
		for (int k = 0; k < ALT_KIND_COUNT; k++) {
			struct alt_alert_cfg *c = &cfg[p][k];
			char key[64];
			snprintf(key, sizeof(key), "Titulo.%s", alt_kind_name((enum alt_kind)k));
			const char *text = "{usuario}";
			switch ((enum alt_kind)k) {
			case ALT_SUB_GIFT: text = T_("Texto.subgift"); break;
			case ALT_BITS:
			case ALT_POWERUP: text = "{usuario} · {cantidad}"; break;
			case ALT_RAID:
			case ALT_SHOUTOUT: text = T_("Texto.espectadores"); break;
			case ALT_HYPE_TRAIN:
			case ALT_HYPE_TRAIN_END: text = T_("Texto.nivel"); break;
			case ALT_POLL_BEGIN:
			case ALT_POLL_END:
			case ALT_PREDICTION_BEGIN:
			case ALT_PREDICTION_END:
			case ALT_GOAL_END: text = "{detalle}"; break;
			case ALT_AD_BREAK: text = T_("Texto.anuncios"); break;
			case ALT_KICKS: text = T_("Texto.kicks"); break;
			case ALT_SUPERCHAT:
			case ALT_SUPERSTICKER: text = "{usuario} · {detalle}"; break;
			case ALT_MEMBER: text = "{usuario}"; break;
			case ALT_MEMBER_MILESTONE: text = "{usuario} · {meses}"; break;
			case ALT_MEMBER_GIFT: text = T_("Texto.membergift"); break;
			case ALT_GIFT: text = T_("Texto.gift"); break;
			case ALT_LIKE: text = T_("Texto.like"); break;
			case ALT_TREASURE: text = T_("Texto.treasure"); break;
			case ALT_STREAM_ON: text = "{detalle}"; break;
			default: break;
			}
			/* titulo propio de la plataforma si lo hay (Titulo.Kick.resub...) */
			char pkey[80];
			snprintf(pkey, sizeof(pkey), "Titulo.%s.%s", alt_platform_name((enum alt_platform)p),
				 alt_kind_name((enum alt_kind)k));
			const char *pt = T_(pkey);
			set_look(&c->look, pt && strcmp(pt, pkey) != 0 ? pt : T_(key), text);
			/* De serie: las alertas clasicas activadas, el resto no. En
			 * TikTok los "me gusta" y las entradas son muchisimos: apagados. */
			if (k <= ALT_AD_BREAK)
				c->enabled = k <= ALT_SHOUTOUT && k != ALT_CHARITY;
			else
				c->enabled = k != ALT_LIKE && k != ALT_JOIN && k != ALT_STREAM_ON;
			/* minimos razonables donde hay avalanchas */
			if (k == ALT_LIKE)
				c->min_amount = 50;
		}
}

static char *path(void)
{
	return obs_module_config_path("alertas.json");
}

static void look_to(obs_data_t *d, const struct alt_look *l)
{
	obs_data_set_string(d, "plantilla", l->tpl);
	obs_data_set_string(d, "personaje", l->character);
	obs_data_set_string(d, "titulo", l->title);
	obs_data_set_string(d, "texto", l->text);
	obs_data_set_string(d, "imagen", l->image);
	obs_data_set_string(d, "sonido", l->sound);
	obs_data_set_int(d, "volumen", l->volume);
	obs_data_set_int(d, "duracion_ms", l->duration_ms);
}

static void look_from(obs_data_t *d, struct alt_look *l)
{
	const char *s;
#define GETS(key, field)                                               \
	if ((s = obs_data_get_string(d, key)) && obs_data_has_user_value(d, key)) \
		snprintf(l->field, sizeof(l->field), "%s", s);
	GETS("plantilla", tpl);
	GETS("personaje", character);
	GETS("titulo", title);
	GETS("texto", text);
	GETS("imagen", image);
	GETS("sonido", sound);
#undef GETS
	if (obs_data_has_user_value(d, "volumen"))
		l->volume = (int)obs_data_get_int(d, "volumen");
	if (obs_data_has_user_value(d, "duracion_ms"))
		l->duration_ms = (int)obs_data_get_int(d, "duracion_ms");
	if (l->volume < 0 || l->volume > 100)
		l->volume = 70;
	if (l->duration_ms < 2000 || l->duration_ms > 30000)
		l->duration_ms = 6000;
}

void alt_config_load(void)
{
	pthread_mutex_lock(&mtx);
	defaults();
	char *p = path();
	obs_data_t *root = p ? obs_data_create_from_json_file_safe(p, "bak") : NULL;
	bfree(p);
	if (root) {
		for (int pl = 0; pl < ALT_PLATFORMS; pl++) {
			obs_data_t *pd = obs_data_get_obj(root, alt_platform_name((enum alt_platform)pl));
			if (!pd)
				continue;
			for (int k = 0; k < ALT_KIND_COUNT; k++) {
				obs_data_t *kd = obs_data_get_obj(pd, alt_kind_name((enum alt_kind)k));
				if (!kd)
					continue;
				struct alt_alert_cfg *c = &cfg[pl][k];
				c->enabled = obs_data_get_bool(kd, "activa");
				c->min_amount = obs_data_get_int(kd, "minimo");
				look_from(kd, &c->look);
				obs_data_array_t *va = obs_data_get_array(kd, "variaciones");
				size_t n = va ? obs_data_array_count(va) : 0;
				for (size_t i = 0; i < n && i < ALT_MAX_VARIATIONS; i++) {
					obs_data_t *vd = obs_data_array_item(va, i);
					c->var[i].used = true;
					c->var[i].cond = (int)obs_data_get_int(vd, "condicion");
					if (c->var[i].cond < 0 || c->var[i].cond >= ALT_VC_COUNT)
						c->var[i].cond = ALT_VC_MIN_AMOUNT;
					c->var[i].value = obs_data_get_int(vd, "desde");
					c->var[i].look = c->look;
					look_from(vd, &c->var[i].look);
					obs_data_release(vd);
				}
				obs_data_array_release(va);
				obs_data_release(kd);
			}
			obs_data_release(pd);
		}
		obs_data_release(root);
	}
	pthread_mutex_unlock(&mtx);
}

void alt_config_save(void)
{
	obs_data_t *root = obs_data_create();
	pthread_mutex_lock(&mtx);
	for (int pl = 0; pl < ALT_PLATFORMS; pl++) {
		obs_data_t *pd = obs_data_create();
		for (int k = 0; k < ALT_KIND_COUNT; k++) {
			const struct alt_alert_cfg *c = &cfg[pl][k];
			obs_data_t *kd = obs_data_create();
			obs_data_set_bool(kd, "activa", c->enabled);
			obs_data_set_int(kd, "minimo", c->min_amount);
			look_to(kd, &c->look);
			obs_data_array_t *va = obs_data_array_create();
			for (int i = 0; i < ALT_MAX_VARIATIONS; i++) {
				if (!c->var[i].used)
					continue;
				obs_data_t *vd = obs_data_create();
				obs_data_set_int(vd, "condicion", c->var[i].cond);
				obs_data_set_int(vd, "desde", c->var[i].value);
				look_to(vd, &c->var[i].look);
				obs_data_array_push_back(va, vd);
				obs_data_release(vd);
			}
			obs_data_set_array(kd, "variaciones", va);
			obs_data_array_release(va);
			obs_data_set_obj(pd, alt_kind_name((enum alt_kind)k), kd);
			obs_data_release(kd);
		}
		obs_data_set_obj(root, alt_platform_name((enum alt_platform)pl), pd);
		obs_data_release(pd);
	}
	pthread_mutex_unlock(&mtx);
	char *dir = obs_module_config_path("");
	if (dir) {
		os_mkdirs(dir);
		bfree(dir);
	}
	char *p = path();
	if (p)
		obs_data_save_json_safe(root, p, "tmp", "bak");
	bfree(p);
	obs_data_release(root);
}

void alt_config_get(enum alt_platform p, enum alt_kind k, struct alt_alert_cfg *out)
{
	pthread_mutex_lock(&mtx);
	*out = cfg[p][k];
	pthread_mutex_unlock(&mtx);
}

void alt_config_set(enum alt_platform p, enum alt_kind k, const struct alt_alert_cfg *in)
{
	pthread_mutex_lock(&mtx);
	cfg[p][k] = *in;
	pthread_mutex_unlock(&mtx);
}

bool alt_config_resolve(const struct alt_event *ev, struct alt_look *out)
{
	struct alt_alert_cfg c;
	alt_config_get(ev->platform, ev->kind, &c);
	if (!c.enabled && !ev->replay)
		return false;
	if (ev->amount < c.min_amount && !ev->replay)
		return false;
	*out = c.look;
	if (ev->force_var > 0 && ev->force_var <= ALT_MAX_VARIATIONS && c.var[ev->force_var - 1].used) {
		*out = c.var[ev->force_var - 1].look;
		return true;
	}
	int best = -1, best_rank = 0;
	int64_t best_val = INT64_MIN;
	for (int i = 0; i < ALT_MAX_VARIATIONS; i++) {
		const struct alt_variation *v = &c.var[i];
		if (!v->used || !alt_var_cond_supported(ev->kind, v->cond))
			continue;
		int rank = 0;
		switch (v->cond) {
		case ALT_VC_EXACT:
			rank = ev->amount == v->value ? 5 : 0;
			break;
		case ALT_VC_TIER:
			rank = ev->tier == v->value ? 4 : 0;
			break;
		case ALT_VC_MONTHS:
			rank = ev->months >= v->value ? 3 : 0;
			break;
		case ALT_VC_MIN_AMOUNT:
			rank = ev->amount >= v->value ? 2 : 0;
			break;
		case ALT_VC_RANDOM:
			/* una tirada por variacion; gana la primera que salga */
			rank = (best_rank < 1 && (rand() % 100) < v->value) ? 1 : 0;
			break;
		}
		if (rank > best_rank || (rank && rank == best_rank && rank != 1 && v->value > best_val)) {
			best = i;
			best_rank = rank;
			best_val = v->value;
		}
	}
	if (best >= 0)
		*out = c.var[best].look;
	return true;
}

/* Eventos con cantidad: subs regaladas, bits, espectadores, puntos, nivel,
 * meta, segundos de anuncio, donacion... */
bool alt_kind_has_amount(enum alt_kind k)
{
	return k == ALT_SUB_GIFT || k == ALT_BITS || k == ALT_RAID || k == ALT_SHOUTOUT || k == ALT_REDEMPTION ||
	       k == ALT_HYPE_TRAIN || k == ALT_HYPE_TRAIN_END || k == ALT_CHARITY || k == ALT_POWERUP ||
	       k == ALT_AUTO_REWARD || k == ALT_GOAL_END || k == ALT_AD_BREAK || k == ALT_KICKS ||
	       k == ALT_SUPERCHAT || k == ALT_SUPERSTICKER || k == ALT_MEMBER_GIFT || k == ALT_GIFT ||
	       k == ALT_LIKE || k == ALT_TREASURE;
}

bool alt_var_cond_supported(enum alt_kind k, int cond)
{
	switch (cond) {
	case ALT_VC_RANDOM:
		return true;
	case ALT_VC_MIN_AMOUNT:
	case ALT_VC_EXACT:
		return alt_kind_has_amount(k);
	case ALT_VC_TIER:
		return k == ALT_SUB || k == ALT_RESUB || k == ALT_SUB_GIFT;
	case ALT_VC_MONTHS:
		return k == ALT_RESUB || k == ALT_MEMBER_MILESTONE;
	}
	return false;
}

char *alt_format(const char *tpl, const struct alt_event *ev)
{
	struct dstr o = {0};
	char num[32];
	dstr_copy(&o, "");
	for (const char *p = tpl; *p;) {
		if (*p == '{') {
			const char *e = strchr(p, '}');
			if (e) {
				size_t n = (size_t)(e - p - 1);
				const char *v = NULL;
				if (n == 7 && !strncmp(p + 1, "usuario", 7))
					v = ev->user[0] ? ev->user : T_("Anonimo");
				else if (n == 8 && !strncmp(p + 1, "cantidad", 8))
					snprintf(num, sizeof(num), "%lld", (long long)ev->amount), v = num;
				else if (n == 5 && !strncmp(p + 1, "nivel", 5)) {
					bool sub = ev->kind == ALT_SUB || ev->kind == ALT_RESUB || ev->kind == ALT_SUB_GIFT;
					if (sub && ev->tier == ALT_TIER_PRIME)
						v = "Prime";
					else
						snprintf(num, sizeof(num), "%lld", sub ? (long long)ev->tier : (long long)ev->amount),
							v = num;
				}
				else if (n == 5 && !strncmp(p + 1, "meses", 5))
					snprintf(num, sizeof(num), "%d", ev->months), v = num;
				else if (n == 7 && !strncmp(p + 1, "mensaje", 7))
					v = ev->message;
				else if (n == 7 && !strncmp(p + 1, "detalle", 7))
					v = ev->detail;
				else if (n == 6 && !strncmp(p + 1, "cuenta", 6))
					v = ev->channel;
				if (v) {
					dstr_cat(&o, v);
					p = e + 1;
					continue;
				}
			}
		}
		dstr_ncat(&o, p, 1);
		p++;
	}
	return o.array;
}
