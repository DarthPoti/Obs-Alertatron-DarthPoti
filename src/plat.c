/* Alertatron by DarthPoti - conexiones de Kick, YouTube y TikTok (hilos y ajustes)
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include "plat.h"
#include "alerts.h"
#include "config.h"
#include <obs-module.h>
#include <util/bmem.h>
#include <util/dstr.h>
#include <util/platform.h>
#include <util/threading.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define NPLAT 4
#define NFIELDS 2
#define SEEN 128

struct alt_plat_run {
	enum alt_platform p;
	char field[NFIELDS][512];
	volatile long stop;
	volatile long connected;
	alt_ws_t *ws;
	pthread_mutex_t ws_mtx;
	long refs;
	char seen[SEEN][80];
	int seen_pos;
};

static pthread_mutex_t g_mtx = PTHREAD_MUTEX_INITIALIZER;
static struct alt_plat_run *g_run[NPLAT];
static bool g_active[NPLAT];
static char g_field[NPLAT][NFIELDS][512];
static enum alt_plat_state g_state[NPLAT];
static char g_key[NPLAT][64];
static char g_arg[NPLAT][256];

static const char *json_name[NPLAT] = {"twitch", "kick", "youtube", "tiktok"};

/* ---------- ajustes (plataformas.json) ---------- */

static void save(void)
{
	obs_data_t *root = obs_data_create();
	pthread_mutex_lock(&g_mtx);
	for (int p = ALT_KICK; p < NPLAT; p++) {
		obs_data_t *d = obs_data_create();
		obs_data_set_bool(d, "activa", g_active[p]);
		obs_data_set_string(d, "canal", g_field[p][ALT_PF_CHANNEL]);
		if (p == ALT_YOUTUBE)
			obs_data_set_string(d, "clave", g_field[p][ALT_PF_KEY]);
		obs_data_set_obj(root, json_name[p], d);
		obs_data_release(d);
	}
	pthread_mutex_unlock(&g_mtx);
	char *dir = obs_module_config_path("");
	if (dir) {
		os_mkdirs(dir);
		bfree(dir);
	}
	char *path = obs_module_config_path("plataformas.json");
	if (path)
		obs_data_save_json_safe(root, path, "tmp", "bak");
	bfree(path);
	obs_data_release(root);
}

static void load(void)
{
	char *path = obs_module_config_path("plataformas.json");
	obs_data_t *root = path ? obs_data_create_from_json_file_safe(path, "bak") : NULL;
	bfree(path);
	pthread_mutex_lock(&g_mtx);
	snprintf(g_field[ALT_TIKTOK][ALT_PF_CHANNEL], 512, "127.0.0.1:21213");
	for (int p = ALT_KICK; root && p < NPLAT; p++) {
		obs_data_t *d = obs_data_get_obj(root, json_name[p]);
		if (!d)
			continue;
		g_active[p] = obs_data_get_bool(d, "activa");
		const char *c = obs_data_get_string(d, "canal");
		if (c && *c)
			snprintf(g_field[p][ALT_PF_CHANNEL], 512, "%s", c);
		snprintf(g_field[p][ALT_PF_KEY], 512, "%s", obs_data_get_string(d, "clave"));
		obs_data_release(d);
	}
	pthread_mutex_unlock(&g_mtx);
	obs_data_release(root);
}

/* ---------- hilos ---------- */

static void run_release(struct alt_plat_run *r)
{
	if (os_atomic_dec_long(&r->refs) == 0) {
		pthread_mutex_destroy(&r->ws_mtx);
		bfree(r);
	}
}

static void *thread_main(void *param)
{
	struct alt_plat_run *r = param;
	os_set_thread_name(r->p == ALT_KICK ? "alertatron-kick" : r->p == ALT_YOUTUBE ? "alertatron-youtube"
										     : "alertatron-tiktok");
	if (r->p == ALT_KICK)
		alt_run_kick(r);
	else if (r->p == ALT_YOUTUBE)
		alt_run_youtube(r);
	else if (r->p == ALT_TIKTOK)
		alt_run_tiktok(r);
	run_release(r);
	return NULL;
}

static void stop_locked(enum alt_platform p, struct alt_plat_run **out)
{
	*out = g_run[p];
	g_run[p] = NULL;
}

static void stop_run(struct alt_plat_run *r)
{
	if (!r)
		return;
	os_atomic_set_long(&r->stop, 1);
	pthread_mutex_lock(&r->ws_mtx);
	alt_ws_abort(r->ws);
	pthread_mutex_unlock(&r->ws_mtx);
	run_release(r);
}

static void start(enum alt_platform p)
{
	struct alt_plat_run *old = NULL;
	struct alt_plat_run *r = bzalloc(sizeof(*r));
	r->p = p;
	r->refs = 2; /* el hilo + g_run */
	pthread_mutex_init(&r->ws_mtx, NULL);
	pthread_mutex_lock(&g_mtx);
	stop_locked(p, &old);
	memcpy(r->field, g_field[p], sizeof(r->field));
	g_state[p] = ALT_PS_CONNECTING;
	snprintf(g_key[p], sizeof(g_key[p]), "Estado.Conectando");
	g_arg[p][0] = 0;
	g_run[p] = r;
	pthread_mutex_unlock(&g_mtx);
	stop_run(old);
	pthread_t th;
	if (pthread_create(&th, NULL, thread_main, r) != 0) {
		pthread_mutex_lock(&g_mtx);
		if (g_run[p] == r)
			g_run[p] = NULL;
		pthread_mutex_unlock(&g_mtx);
		pthread_mutex_destroy(&r->ws_mtx);
		bfree(r);
		return;
	}
	pthread_detach(th);
}

void alt_plats_init(void)
{
	load();
	for (int p = ALT_KICK; p < NPLAT; p++) {
		bool on;
		pthread_mutex_lock(&g_mtx);
		on = g_active[p] && g_field[p][ALT_PF_CHANNEL][0];
		pthread_mutex_unlock(&g_mtx);
		if (on)
			start((enum alt_platform)p);
	}
}

void alt_plats_shutdown(void)
{
	for (int p = ALT_KICK; p < NPLAT; p++) {
		struct alt_plat_run *r;
		pthread_mutex_lock(&g_mtx);
		stop_locked((enum alt_platform)p, &r);
		pthread_mutex_unlock(&g_mtx);
		stop_run(r);
	}
}

void alt_plat_connect(enum alt_platform p)
{
	if (p <= ALT_TWITCH || p >= NPLAT)
		return;
	pthread_mutex_lock(&g_mtx);
	bool has = g_field[p][ALT_PF_CHANNEL][0] != 0;
	g_active[p] = has;
	if (!has) {
		g_state[p] = ALT_PS_ERROR;
		snprintf(g_key[p], sizeof(g_key[p]), "Estado.FaltaCanal");
	}
	pthread_mutex_unlock(&g_mtx);
	save();
	if (has)
		start(p);
}

void alt_plat_disconnect(enum alt_platform p)
{
	if (p <= ALT_TWITCH || p >= NPLAT)
		return;
	struct alt_plat_run *r;
	pthread_mutex_lock(&g_mtx);
	g_active[p] = false;
	stop_locked(p, &r);
	g_state[p] = ALT_PS_STOPPED;
	g_key[p][0] = g_arg[p][0] = 0;
	pthread_mutex_unlock(&g_mtx);
	stop_run(r);
	save();
}

bool alt_plat_active(enum alt_platform p)
{
	if (p <= ALT_TWITCH || p >= NPLAT)
		return false;
	pthread_mutex_lock(&g_mtx);
	bool a = g_active[p];
	pthread_mutex_unlock(&g_mtx);
	return a;
}

bool alt_plat_connected(enum alt_platform p)
{
	if (p <= ALT_TWITCH || p >= NPLAT)
		return false;
	pthread_mutex_lock(&g_mtx);
	bool c = g_run[p] && g_run[p]->connected;
	pthread_mutex_unlock(&g_mtx);
	return c;
}

bool alt_plat_status(enum alt_platform p, char *out, size_t n)
{
	if (p <= ALT_TWITCH || p >= NPLAT) {
		snprintf(out, n, "%s", "");
		return false;
	}
	char key[64], arg[256];
	enum alt_plat_state st;
	bool active;
	pthread_mutex_lock(&g_mtx);
	st = g_state[p];
	active = g_active[p];
	snprintf(key, sizeof(key), "%s", g_key[p]);
	snprintf(arg, sizeof(arg), "%s", g_arg[p]);
	pthread_mutex_unlock(&g_mtx);
	if (!active && st != ALT_PS_ERROR) {
		char k[64];
		snprintf(k, sizeof(k), "Estado.Sin%s", alt_platform_name(p));
		snprintf(out, n, "%s", obs_module_text(k));
		return false;
	}
	const char *fmt = key[0] ? obs_module_text(key) : "";
	struct dstr s = {0};
	const char *pc = strstr(fmt, "%s");
	if (pc)
		dstr_printf(&s, "%.*s%s%s", (int)(pc - fmt), fmt, arg, pc + 2);
	else
		dstr_copy(&s, fmt);
	snprintf(out, n, "%s", s.array ? s.array : "");
	dstr_free(&s);
	return st == ALT_PS_ERROR || st == ALT_PS_WAITING;
}

void alt_plat_get(enum alt_platform p, int field, char *out, size_t n)
{
	if (p <= ALT_TWITCH || p >= NPLAT || field < 0 || field >= NFIELDS) {
		snprintf(out, n, "%s", "");
		return;
	}
	pthread_mutex_lock(&g_mtx);
	snprintf(out, n, "%s", g_field[p][field]);
	pthread_mutex_unlock(&g_mtx);
}

static void trim_copy(char *dst, size_t n, const char *src)
{
	while (*src == ' ' || *src == '\t')
		src++;
	snprintf(dst, n, "%s", src);
	size_t l = strlen(dst);
	while (l && (dst[l - 1] == ' ' || dst[l - 1] == '\t' || dst[l - 1] == '\r' || dst[l - 1] == '\n'))
		dst[--l] = 0;
}

void alt_plat_set(enum alt_platform p, int field, const char *value)
{
	if (p <= ALT_TWITCH || p >= NPLAT || field < 0 || field >= NFIELDS)
		return;
	char v[512];
	trim_copy(v, sizeof(v), value ? value : "");
	if (p == ALT_TIKTOK && field == ALT_PF_CHANNEL && !v[0])
		snprintf(v, sizeof(v), "127.0.0.1:21213");
	pthread_mutex_lock(&g_mtx);
	bool changed = strcmp(g_field[p][field], v) != 0;
	snprintf(g_field[p][field], 512, "%s", v);
	bool restart = changed && g_active[p];
	pthread_mutex_unlock(&g_mtx);
	if (!changed)
		return;
	save();
	if (restart)
		start(p);
}

/* ---------- para los hilos ---------- */

bool alt_plat_stopping(struct alt_plat_run *r)
{
	return r->stop != 0;
}

bool alt_plat_sleep(struct alt_plat_run *r, int ms)
{
	for (int t = 0; t < ms && !r->stop; t += 100)
		os_sleep_ms(100);
	return !r->stop;
}

void alt_plat_state(struct alt_plat_run *r, enum alt_plat_state st, const char *key, const char *arg)
{
	os_atomic_set_long(&r->connected, st == ALT_PS_CONNECTED);
	pthread_mutex_lock(&g_mtx);
	if (g_run[r->p] == r) { /* un hilo viejo ya no cambia el estado */
		g_state[r->p] = st;
		snprintf(g_key[r->p], sizeof(g_key[r->p]), "%s", key ? key : "");
		snprintf(g_arg[r->p], sizeof(g_arg[r->p]), "%s", arg ? arg : "");
	}
	pthread_mutex_unlock(&g_mtx);
}

void alt_plat_set_ws(struct alt_plat_run *r, alt_ws_t *ws)
{
	pthread_mutex_lock(&r->ws_mtx);
	r->ws = ws;
	if (ws && r->stop)
		alt_ws_abort(ws);
	pthread_mutex_unlock(&r->ws_mtx);
}

void alt_plat_emit(struct alt_plat_run *r, struct alt_event *ev)
{
	if (r->stop)
		return;
	ev->platform = r->p;
	/* "me gusta" y entradas de TikTok llegan a cientos: si su casilla esta
	 * apagada ni siquiera van al historial */
	if (ev->kind == ALT_LIKE || ev->kind == ALT_JOIN) {
		struct alt_alert_cfg c;
		alt_config_get(ev->platform, ev->kind, &c);
		if (!c.enabled || ev->amount < c.min_amount)
			return;
	}
	if (ev->id[0]) {
		for (int i = 0; i < SEEN; i++)
			if (strcmp(r->seen[i], ev->id) == 0)
				return;
		snprintf(r->seen[r->seen_pos], sizeof(r->seen[0]), "%s", ev->id);
		r->seen_pos = (r->seen_pos + 1) % SEEN;
	}
	ev->platform = r->p;
	ev->time_ns = os_gettime_ns();
	alt_alerts_push(ev);
}

const char *alt_plat_field(struct alt_plat_run *r, int field)
{
	return field >= 0 && field < NFIELDS ? r->field[field] : "";
}

char *alt_extract_between(const char *hay, const char *prefix, char end)
{
	const char *s = hay ? strstr(hay, prefix) : NULL;
	if (!s)
		return NULL;
	s += strlen(prefix);
	const char *e = strchr(s, end);
	if (!e)
		return NULL;
	char *o = bmalloc((size_t)(e - s) + 1);
	memcpy(o, s, (size_t)(e - s));
	o[e - s] = 0;
	return o;
}

long long alt_json_int(void *data, const char *key)
{
	obs_data_t *d = data;
	if (!d || !obs_data_has_user_value(d, key))
		return 0;
	/* obs_data guarda los numeros como int o double y los textos como texto */
	const char *s = obs_data_get_string(d, key);
	if (s && *s)
		return atoll(s);
	long long v = obs_data_get_int(d, key);
	if (!v)
		v = (long long)obs_data_get_double(d, key);
	return v;
}
