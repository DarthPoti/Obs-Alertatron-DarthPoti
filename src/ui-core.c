/* Alertatron by DarthPoti - funciones del nucleo para el panel Qt
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <obs-module.h>
#include <obs-frontend-api.h>
#include <util/dstr.h>
#include <util/platform.h>
#include <time.h>
#include <string.h>
#include <stdio.h>
#include "ui-api.h"
#include "alerts.h"
#include "config.h"
#include "twitch.h"
#include "plat.h"

#define SOURCE_ID "alertatron_alerts"

void alt_apply_enabled(void);

static bool c_supported(int p, int k)
{
	return alt_kind_supported((enum alt_platform)p, (enum alt_kind)k);
}

static void c_label(int k, char *out, size_t n)
{
	snprintf(out, n, "%s", alt_kind_label((enum alt_kind)k));
}

static void c_get(int p, int k, struct alt_alert_cfg *out)
{
	alt_config_get((enum alt_platform)p, (enum alt_kind)k, out);
}

static void c_set(int p, int k, const struct alt_alert_cfg *in)
{
	alt_config_set((enum alt_platform)p, (enum alt_kind)k, in);
	alt_config_save();
	alt_apply_enabled();
}

static bool c_import(const char *src, char *out, size_t n)
{
	if (!src || !*src || !os_file_exists(src))
		return false;
	char *dir = obs_module_config_path("archivos");
	if (!dir)
		return false;
	os_mkdirs(dir);
	const char *base = strrchr(src, '/');
	const char *b2 = strrchr(src, '\\');
	if (b2 > base)
		base = b2;
	base = base ? base + 1 : src;
	struct dstr dst = {0};
	dstr_printf(&dst, "%s/%s", dir, base);
	/* si ya existe uno distinto con ese nombre, se le pone delante la hora */
	if (os_file_exists(dst.array) && strcmp(dst.array, src) != 0)
		dstr_printf(&dst, "%s/%lld-%s", dir, (long long)time(NULL), base);
	bool ok = strcmp(dst.array, src) == 0 || os_copyfile(src, dst.array) == 0;
	if (ok)
		snprintf(out, n, "%s", dst.array);
	else
		blog(LOG_WARNING, "[Alertatron] no se pudo copiar %s", src);
	dstr_free(&dst);
	bfree(dir);
	return ok;
}

static void c_default_sound(int k, char *out, size_t n)
{
	char *p = obs_module_file(alt_default_sound((enum alt_kind)k));
	char *abs = p ? os_get_abs_path_ptr(p) : NULL;
	snprintf(out, n, "%s", abs ? abs : "");
	bfree(abs);
	bfree(p);
}

/* Paneles prefabricados (diseno de Patricia, by DarthPoti) */
static bool c_template(int i, char *id, size_t idn, char *name, size_t namen)
{
	static const char *ids[] = {"tron-escaner", "radar", "expediente", "senal", "hex", "objetivo", "hex-oro"};
	static const char *keys[] = {"Plantilla.Escaner", "Plantilla.Radar", "Plantilla.Expediente",
				     "Plantilla.Senal", "Plantilla.Hex", "Plantilla.Objetivo",
				     "Plantilla.HexOro"};
	if (i < 0 || i >= 7)
		return false;
	snprintf(id, idn, "%s", ids[i]);
	snprintf(name, namen, "%s", obs_module_text(keys[i]));
	return true;
}

/* Personajes animados (WebM con transparencia en data/personajes/) */
static bool c_character(int i, char *id, size_t idn, char *name, size_t namen)
{
	static const char *ids[] = {"", "poti", "voltio", "rex", "chispa"};
	static const char *keys[] = {"Personaje.Ninguno", "Personaje.Poti", "Personaje.Voltio", "Personaje.Rex",
				     "Personaje.Chispa"};
	if (i < 0 || i >= 5)
		return false;
	snprintf(id, idn, "%s", ids[i]);
	snprintf(name, namen, "%s", obs_module_text(keys[i]));
	return true;
}

static void c_test(int p, int k, int var)
{
	static const char *names[] = {"DarthPoti", "Patricia", "Pepe", "Elisa", "Luck", "Mara", "Ernesto"};
	static int n;
	struct alt_event ev = {0};
	ev.platform = (enum alt_platform)p;
	ev.kind = (enum alt_kind)k;
	snprintf(ev.user, sizeof(ev.user), "%s", names[n++ % 7]);
	ev.amount = k == ALT_BITS || k == ALT_POWERUP ? 500 : k == ALT_RAID || k == ALT_SHOUTOUT ? 42 : k == ALT_AD_BREAK ? 90 : 5;
	ev.months = 12;
	ev.tier = 1;
	snprintf(ev.detail, sizeof(ev.detail), "%s", obs_module_text("Prueba.Detalle"));
	switch (k) {
	case ALT_KICKS: ev.amount = 100; snprintf(ev.detail, sizeof(ev.detail), "%s", "Hype"); break;
	case ALT_SUPERCHAT:
	case ALT_SUPERSTICKER: ev.amount = 5; snprintf(ev.detail, sizeof(ev.detail), "%s", "5,00 €"); break;
	case ALT_MEMBER: snprintf(ev.detail, sizeof(ev.detail), "%s", obs_module_text("Prueba.Nivel")); break;
	case ALT_GIFT:
		ev.amount = 299;
		ev.count = 1;
		snprintf(ev.detail, sizeof(ev.detail), "%s", p == ALT_TIKTOK ? "Rosa x5" : "Joyas");
		break;
	case ALT_LIKE: ev.amount = 100; break;
	case ALT_TREASURE: ev.amount = 200; break;
	case ALT_STREAM_ON: snprintf(ev.detail, sizeof(ev.detail), "%s", obs_module_text("Prueba.Titulo")); break;
	default: break;
	}
	if (k == ALT_BITS || k == ALT_RESUB || k == ALT_REDEMPTION || k == ALT_SUPERCHAT || k == ALT_MEMBER_MILESTONE ||
	    k == ALT_KICKS)
		snprintf(ev.message, sizeof(ev.message), "%s", obs_module_text("Prueba.Mensaje"));
	if (var > 0 && var <= ALT_MAX_VARIATIONS) {
		/* datos que cumplen la condicion, para que el texto cuadre */
		struct alt_alert_cfg c;
		alt_config_get(ev.platform, ev.kind, &c);
		const struct alt_variation *v = &c.var[var - 1];
		if (v->cond == ALT_VC_MIN_AMOUNT || v->cond == ALT_VC_EXACT)
			ev.amount = v->value;
		else if (v->cond == ALT_VC_TIER)
			ev.tier = (int)v->value;
		else if (v->cond == ALT_VC_MONTHS)
			ev.months = (int)v->value;
		ev.force_var = var;
	}
	ev.replay = true; /* prueba: no va al historial ni a metas */
	ev.time_ns = os_gettime_ns();
	alt_alerts_push(&ev);
}

static void c_skip(void)
{
	alt_alerts_skip();
}
static void c_set_paused(bool p)
{
	alt_alerts_set_paused(p);
}
static bool c_paused(void)
{
	return alt_alerts_paused();
}
static int c_queued(void)
{
	return alt_alerts_queued();
}
static int c_hcount(void)
{
	return (int)alt_history_count();
}

static bool c_hrow(int i, struct alt_history_row *r)
{
	struct alt_event ev;
	if (i < 0 || !alt_history_get((size_t)i, &ev))
		return false;
	memset(r, 0, sizeof(*r));
	r->platform = ev.platform;
	r->kind = ev.kind;
	r->account = ev.account;
	snprintf(r->channel, sizeof(r->channel), "%s", ev.channel);
	/* time_ns es reloj monotono: se guarda tambien la hora local al llegar */
	snprintf(r->when, sizeof(r->when), "%s", ev.clock);
	snprintf(r->user, sizeof(r->user), "%s", ev.user[0] ? ev.user : obs_module_text("Anonimo"));
	struct dstr s = {0};
	if (ev.amount)
		dstr_printf(&s, "%lld", (long long)ev.amount);
	if (ev.detail[0])
		dstr_catf(&s, "%s%s", s.len ? " · " : "", ev.detail);
	if (ev.message[0])
		dstr_catf(&s, "%s%s", s.len ? " · " : "", ev.message);
	snprintf(r->summary, sizeof(r->summary), "%s", s.array ? s.array : "");
	dstr_free(&s);
	return true;
}

static void c_hreplay(int i)
{
	if (i >= 0)
		alt_history_replay((size_t)i);
}
static void c_hclear(void)
{
	alt_history_clear();
}

/* hueco = plataforma + 4 * cuenta (ver ALT_UI_SLOT) */
#define SP(slot) ((enum alt_platform)((slot) & 3))
#define SA(slot) (((slot) >> 2) & 3)

static bool c_status(int s, char *out, size_t n)
{
	if (SP(s) == ALT_TWITCH)
		return alt_twitch_status(SA(s), out, n);
	return alt_plat_status(SP(s), SA(s), out, n);
}

static bool c_connected(int s)
{
	if (SP(s) == ALT_TWITCH)
		return alt_twitch_connected(SA(s));
	return alt_plat_connected(SP(s), SA(s));
}

static bool c_active(int s)
{
	if (SP(s) == ALT_TWITCH)
		return alt_twitch_connected(SA(s));
	return alt_plat_active(SP(s), SA(s));
}

static void c_login(int s)
{
	if (SP(s) == ALT_TWITCH)
		alt_twitch_login(SA(s));
	else
		alt_plat_connect(SP(s), SA(s));
}

static void c_logout(int s)
{
	if (SP(s) == ALT_TWITCH)
		alt_twitch_logout(SA(s));
	else
		alt_plat_disconnect(SP(s), SA(s));
}

static void c_label_on(int p, int k, char *out, size_t n)
{
	snprintf(out, n, "%s", alt_kind_label_on(SP(p), (enum alt_kind)k));
}

static void c_plat_get(int s, int f, char *out, size_t n)
{
	alt_plat_get(SP(s), SA(s), f, out, n);
}

static void c_plat_set(int s, int f, const char *v)
{
	alt_plat_set(SP(s), SA(s), f, v);
}

static void c_account_name(int s, char *out, size_t n)
{
	if (SP(s) == ALT_TWITCH)
		alt_twitch_name(SA(s), out, n);
	else if (SP(s) == ALT_TIKTOK)
		snprintf(out, n, "%s", "");
	else
		alt_plat_get(SP(s), SA(s), ALT_PF_CHANNEL, out, n);
}

static bool count_cb(void *data, obs_source_t *src)
{
	const char *id = obs_source_get_unversioned_id(src);
	if (id && strcmp(id, SOURCE_ID) == 0)
		(*(int *)data)++;
	return true;
}

static int c_source_count(void)
{
	int n = 0;
	obs_enum_sources(count_cb, &n);
	return n;
}

static bool find_cb(void *data, obs_source_t *src)
{
	const char *id = obs_source_get_unversioned_id(src);
	if (id && strcmp(id, SOURCE_ID) == 0) {
		*(obs_source_t **)data = obs_source_get_ref(src);
		return false;
	}
	return true;
}

static bool c_add_source(void)
{
	obs_source_t *scene_src = obs_frontend_preview_program_mode_active() ? obs_frontend_get_current_preview_scene()
									  : obs_frontend_get_current_scene();
	if (!scene_src)
		return false;
	obs_scene_t *scene = obs_scene_from_source(scene_src);
	/* una sola fuente para todas las escenas: se reutiliza si ya existe */
	obs_source_t *src = NULL;
	obs_enum_sources(find_cb, &src);
	if (!src)
		src = obs_source_create(SOURCE_ID, obs_module_text("Fuente.Nombre"), NULL, NULL);
	bool ok = false;
	if (scene && src) {
		obs_sceneitem_t *item = obs_scene_find_source(scene, obs_source_get_name(src));
		if (!item)
			item = obs_scene_add(scene, src);
		if (item) {
			/* arriba del todo para que se vea encima de la camara y el juego */
			obs_sceneitem_set_order(item, OBS_ORDER_MOVE_TOP);
			ok = true;
		}
	}
	obs_source_release(src);
	obs_source_release(scene_src);
	return ok;
}

/* La primera vez que se abre el panel, si no hay fuente en ninguna escena,
 * se crea sola en la escena actual (una sola vez: si luego la borras, el
 * panel avisa con el boton para volver a ponerla). */
static bool c_auto_source(char *scene_name, size_t n)
{
	char *p = obs_module_config_path("estado.json");
	if (!p)
		return false;
	obs_data_t *st = obs_data_create_from_json_file_safe(p, "bak");
	if (!st)
		st = obs_data_create();
	bool done = obs_data_get_bool(st, "fuente_auto");
	bool created = false;
	if (!done) {
		if (c_source_count() == 0 && c_add_source()) {
			created = true;
			obs_source_t *sc = obs_frontend_preview_program_mode_active()
						   ? obs_frontend_get_current_preview_scene()
						   : obs_frontend_get_current_scene();
			snprintf(scene_name, n, "%s", sc ? obs_source_get_name(sc) : "");
			obs_source_release(sc);
		}
		obs_data_set_bool(st, "fuente_auto", true);
		char *dir = obs_module_config_path("");
		if (dir) {
			os_mkdirs(dir);
			bfree(dir);
		}
		obs_data_save_json_safe(st, p, "tmp", "bak");
	}
	obs_data_release(st);
	bfree(p);
	return created;
}

/* true solo la primera vez (para mostrar el panel acoplable al estrenarlo) */
static bool c_dock_first(void)
{
	char *p = obs_module_config_path("estado.json");
	if (!p)
		return false;
	obs_data_t *st = obs_data_create_from_json_file_safe(p, "bak");
	if (!st)
		st = obs_data_create();
	bool first = !obs_data_get_bool(st, "panel_acoplable_visto");
	if (first) {
		obs_data_set_bool(st, "panel_acoplable_visto", true);
		char *dir = obs_module_config_path("");
		if (dir) {
			os_mkdirs(dir);
			bfree(dir);
		}
		obs_data_save_json_safe(st, p, "tmp", "bak");
	}
	obs_data_release(st);
	bfree(p);
	return first;
}

static bool c_data_path(const char *rel, char *out, size_t n)
{
	char *f = obs_module_file(rel);
	char *abs = f ? os_get_abs_path_ptr(f) : NULL;
	bfree(f);
	if (!abs)
		return false;
	snprintf(out, n, "%s", abs);
	bfree(abs);
	return true;
}

static const char *c_text(const char *key)
{
	return obs_module_text(key);
}

static bool c_var_cond(int k, int cond)
{
	return alt_var_cond_supported((enum alt_kind)k, cond);
}

const struct alt_core_api *alt_core_api_get(void)
{
	static const struct alt_core_api api = {
		ALT_UI_ABI,  c_supported, c_label,  c_get,     c_set,      c_import,   c_default_sound,
		c_template,  c_test,      c_skip,   c_set_paused, c_paused, c_queued,  c_hcount,
		c_hrow,      c_hreplay,   c_hclear, c_status,  c_connected, c_login,   c_logout,
		c_source_count, c_add_source, c_text, c_var_cond, c_auto_source, c_dock_first, c_character, c_data_path,
		c_label_on, c_plat_get, c_plat_set, c_active, c_account_name,
	};
	return &api;
}
