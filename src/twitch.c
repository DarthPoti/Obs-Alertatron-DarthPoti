/* Alertatron by DarthPoti - cuenta de Twitch (device code) y arranque de EventSub
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Usa la API oficial de Twitch (Helix). La cuenta se conecta con el
 * "device code flow": Twitch da un codigo, el streamer lo confirma en
 * twitch.tv/activate y el plugin recibe un permiso que guarda en su carpeta
 * de configuracion. Es un cliente publico: no hay secreto que guardar. */
#include <obs-module.h>
#include <util/bmem.h>
#include <util/dstr.h>
#include <util/platform.h>
#include <util/threading.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "twitch.h"
#include "eventsub.h"
#include "alerts.h"
#include "http.h"
#include "version.h"
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#include <objbase.h>
#else
#include <spawn.h>
#include <sys/wait.h>
extern char **environ;
#endif

#define T_(s) obs_module_text(s)
#define SCOPES                                                                                          \
	"moderator:read:followers channel:read:subscriptions bits:read channel:read:redemptions "        \
	"channel:read:hype_train channel:read:charity moderator:read:shoutouts channel:read:polls "     \
	"channel:read:predictions channel:read:goals channel:read:ads user:read:chat"
#define ID_URL "https://id.twitch.tv/oauth2"
#define HELIX "https://api.twitch.tv/helix"

enum login_state { LOGIN_NONE, LOGIN_WAITING, LOGIN_OK };


static pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
static pthread_t worker;
static bool worker_ok = false;
static os_event_t *wake = NULL;
static volatile bool stopping = false;

/* todo protegido por mtx */
static char *access_token = NULL, *refresh_token = NULL;
static char user_id[32] = "", login_name[64] = "";
static enum login_state lstate = LOGIN_NONE;
static bool want_login = false;
static char user_code[32] = "", device_code[128] = "", verify_url[256] = "";
static double login_deadline = 0, login_interval = 5, login_next = 0;
static char last_msg[256] = "";
static bool last_msg_warn = false;
static obs_source_t *watchers[16];
static int nwatchers = 0;

/* Pide a OBS que vuelva a pintar los ajustes de los filtros abiertos.
 * Solo desde el hilo de Twitch y nunca con mtx cogido: OBS vuelve a pedir
 * los ajustes (y el estado, que coge mtx) en el mismo momento. */
static void notify(void)
{
	obs_source_t *list[16];
	pthread_mutex_lock(&mtx);
	int n = 0;
	for (int i = 0; i < nwatchers; i++) {
		obs_source_t *src = obs_source_get_ref(watchers[i]);
		if (src)
			list[n++] = src;
	}
	pthread_mutex_unlock(&mtx);
	for (int i = 0; i < n; i++) {
		obs_source_update_properties(list[i]);
		obs_source_release(list[i]);
	}
}

void alt_twitch_watch(obs_source_t *src, bool on)
{
	pthread_mutex_lock(&mtx);
	if (on && nwatchers < 16) {
		watchers[nwatchers++] = src;
	} else if (!on) {
		for (int i = 0; i < nwatchers; i++) {
			if (watchers[i] == src) {
				watchers[i] = watchers[--nwatchers];
				break;
			}
		}
	}
	pthread_mutex_unlock(&mtx);
}

static double now_s(void)
{
	return (double)os_gettime_ns() / 1e9;
}

static const char *client_id(void)
{
	const char *env = getenv("ALERTATRON_TWITCH_CLIENT_ID");
	return env && *env ? env : ALERTATRON_TWITCH_CLIENT_ID;
}

static void set_msg_quiet(bool warn, const char *fmt, const char *arg)
{
	pthread_mutex_lock(&mtx);
	snprintf(last_msg, sizeof(last_msg), fmt, arg ? arg : "");
	last_msg_warn = warn;
	pthread_mutex_unlock(&mtx);
}

/* desde el hilo de Twitch: ademas repinta los ajustes */
static void set_msg(bool warn, const char *fmt, const char *arg)
{
	set_msg_quiet(warn, fmt, arg);
	notify();
}

/* ---------- guardar el permiso ---------- */

static char *store_path(void)
{
	return obs_module_config_path("twitch.json");
}

static void save_tokens(void)
{
	char *dir = obs_module_config_path("");
	if (dir) {
		os_mkdirs(dir);
		bfree(dir);
	}
	char *path = store_path();
	if (!path)
		return;
	obs_data_t *d = obs_data_create();
	pthread_mutex_lock(&mtx);
	if (refresh_token) {
		obs_data_set_string(d, "access_token", access_token ? access_token : "");
		obs_data_set_string(d, "refresh_token", refresh_token);
		obs_data_set_string(d, "user_id", user_id);
		obs_data_set_string(d, "login", login_name);
	}
	pthread_mutex_unlock(&mtx);
	obs_data_save_json_safe(d, path, "tmp", "bak");
	obs_data_release(d);
	bfree(path);
}

static void load_tokens(void)
{
	char *path = store_path();
	if (!path)
		return;
	obs_data_t *d = obs_data_create_from_json_file_safe(path, "bak");
	bfree(path);
	if (!d)
		return;
	const char *rt = obs_data_get_string(d, "refresh_token");
	pthread_mutex_lock(&mtx);
	if (rt && *rt) {
		refresh_token = bstrdup(rt);
		access_token = bstrdup(obs_data_get_string(d, "access_token"));
		snprintf(user_id, sizeof(user_id), "%s", obs_data_get_string(d, "user_id"));
		snprintf(login_name, sizeof(login_name), "%s", obs_data_get_string(d, "login"));
		lstate = LOGIN_OK;
	}
	pthread_mutex_unlock(&mtx);
	obs_data_release(d);
}

static void clear_tokens(void)
{
	pthread_mutex_lock(&mtx);
	bfree(access_token);
	bfree(refresh_token);
	access_token = refresh_token = NULL;
	user_id[0] = login_name[0] = 0;
	lstate = LOGIN_NONE;
	pthread_mutex_unlock(&mtx);
	save_tokens();
}

/* ---------- ayuda ---------- */

static obs_data_t *parse(const char *json)
{
	return json && *json ? obs_data_create_from_json(json) : NULL;
}

#ifdef _WIN32
static void *browser_thread(void *param)
{
	wchar_t *w = param;
	CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
	HINSTANCE h = ShellExecuteW(NULL, L"open", w, NULL, NULL, SW_SHOWNORMAL);
	if ((INT_PTR)h <= 32)
		blog(LOG_WARNING, "[Alertatron] no se pudo abrir el navegador (error %d)", (int)(INT_PTR)h);
	CoUninitialize();
	bfree(w);
	return NULL;
}
#endif

static void open_browser(const char *url)
{
#ifdef _WIN32
	int n = MultiByteToWideChar(CP_UTF8, 0, url, -1, NULL, 0);
	wchar_t *w = bzalloc(sizeof(wchar_t) * (n > 0 ? n : 1));
	MultiByteToWideChar(CP_UTF8, 0, url, -1, w, n);
	pthread_t th;
	if (pthread_create(&th, NULL, browser_thread, w) == 0)
		pthread_detach(th);
	else
		bfree(w);
#else
#ifdef __APPLE__
	char *argv[] = {"open", (char *)url, NULL};
#else
	char *argv[] = {"xdg-open", (char *)url, NULL};
#endif
	pid_t pid;
	if (posix_spawnp(&pid, argv[0], NULL, NULL, argv, environ) == 0)
		waitpid(pid, NULL, 0);
#endif
}

/* Comprueba el permiso y saca el id de usuario. */
static bool validate(const char *token)
{
	struct dstr h = {0};
	dstr_printf(&h, "Authorization: OAuth %s\r\n", token);
	long st = 0;
	char *r = alt_http("GET", ID_URL "/validate", h.array, NULL, &st);
	dstr_free(&h);
	bool ok = false;
	obs_data_t *d = st == 200 ? parse(r) : NULL;
	if (d) {
		pthread_mutex_lock(&mtx);
		snprintf(user_id, sizeof(user_id), "%s", obs_data_get_string(d, "user_id"));
		snprintf(login_name, sizeof(login_name), "%s", obs_data_get_string(d, "login"));
		pthread_mutex_unlock(&mtx);
		ok = user_id[0] != 0;
		obs_data_release(d);
	}
	bfree(r);
	return ok;
}

static bool take_tokens(const char *json)
{
	obs_data_t *d = parse(json);
	if (!d)
		return false;
	const char *at = obs_data_get_string(d, "access_token");
	const char *rt = obs_data_get_string(d, "refresh_token");
	bool ok = at && *at;
	if (ok) {
		pthread_mutex_lock(&mtx);
		bfree(access_token);
		access_token = bstrdup(at);
		if (rt && *rt) {
			bfree(refresh_token);
			refresh_token = bstrdup(rt);
		}
		pthread_mutex_unlock(&mtx);
	}
	obs_data_release(d);
	return ok;
}

/* Renueva el permiso caducado. Devuelve false si Twitch ya no lo acepta. */
static bool refresh(void)
{
	pthread_mutex_lock(&mtx);
	char *rt = refresh_token ? alt_url_encode(refresh_token) : NULL;
	pthread_mutex_unlock(&mtx);
	if (!rt)
		return false;
	struct dstr body = {0};
	dstr_printf(&body, "client_id=%s&grant_type=refresh_token&refresh_token=%s", client_id(), rt);
	bfree(rt);
	long st = 0;
	char *r = alt_http("POST", ID_URL "/token",
			    "Content-Type: application/x-www-form-urlencoded\r\n", body.array, &st);
	dstr_free(&body);
	bool ok = st == 200 && take_tokens(r);
	bfree(r);
	if (ok) {
		save_tokens();
	} else if (st == 400 || st == 401) {
		blog(LOG_WARNING, "[Alertatron] Twitch ya no acepta el permiso: vuelve a conectar la cuenta");
		clear_tokens();
		set_msg(true, "%s", T_("Twitch.Caducado"));
	}
	return ok;
}

/* ---------- conectar la cuenta ---------- */

static void login_begin(void)
{
	blog(LOG_INFO, "[Alertatron] Twitch: pidiendo codigo de conexion");
	struct dstr body = {0};
	char *sc = alt_url_encode(SCOPES);
	dstr_printf(&body, "client_id=%s&scopes=%s", client_id(), sc);
	bfree(sc);
	long st = 0;
	char *r = alt_http("POST", ID_URL "/device",
			    "Content-Type: application/x-www-form-urlencoded\r\n", body.array, &st);
	dstr_free(&body);
	obs_data_t *d = st == 200 ? parse(r) : NULL;
	if (!d) {
		blog(LOG_WARNING, "[Alertatron] Twitch no dio codigo de conexion (HTTP %ld): %s", st, r ? r : "sin conexion");
		set_msg(true, "%s", T_("Twitch.ErrorConexion"));
		pthread_mutex_lock(&mtx);
		lstate = refresh_token ? LOGIN_OK : LOGIN_NONE;
		pthread_mutex_unlock(&mtx);
		bfree(r);
		return;
	}
	pthread_mutex_lock(&mtx);
	snprintf(user_code, sizeof(user_code), "%s", obs_data_get_string(d, "user_code"));
	snprintf(device_code, sizeof(device_code), "%s", obs_data_get_string(d, "device_code"));
	snprintf(verify_url, sizeof(verify_url), "%s", obs_data_get_string(d, "verification_uri"));
	double interval = (double)obs_data_get_int(d, "interval");
	login_interval = interval >= 1 ? interval : 5;
	double exp = (double)obs_data_get_int(d, "expires_in");
	login_deadline = now_s() + (exp > 0 ? exp : 1800);
	login_next = now_s() + login_interval;
	lstate = LOGIN_WAITING;
	last_msg[0] = 0;
	pthread_mutex_unlock(&mtx);
	notify();
	pthread_mutex_lock(&mtx);
	char url[256];
	snprintf(url, sizeof(url), "%s", verify_url);
	pthread_mutex_unlock(&mtx);
	obs_data_release(d);
	bfree(r);
	blog(LOG_INFO, "[Alertatron] conectar Twitch: abre %s y confirma el codigo", url);
	if (*url)
		open_browser(url);
}

static void login_poll(void)
{
	pthread_mutex_lock(&mtx);
	char *dc = alt_url_encode(device_code);
	bool expired = now_s() > login_deadline;
	pthread_mutex_unlock(&mtx);
	if (expired) {
		bfree(dc);
		pthread_mutex_lock(&mtx);
		lstate = refresh_token ? LOGIN_OK : LOGIN_NONE;
		pthread_mutex_unlock(&mtx);
		set_msg(true, "%s", T_("Twitch.CodigoCaducado"));
		return;
	}
	char *sc = alt_url_encode(SCOPES);
	struct dstr body = {0};
	dstr_printf(&body,
		    "client_id=%s&scopes=%s&device_code=%s&grant_type=urn%%3Aietf%%3Aparams%%3Aoauth%%3Agrant-type%%3Adevice_code",
		    client_id(), sc, dc);
	bfree(sc);
	bfree(dc);
	long st = 0;
	char *r = alt_http("POST", ID_URL "/token",
			    "Content-Type: application/x-www-form-urlencoded\r\n", body.array, &st);
	dstr_free(&body);
	if (st == 200 && take_tokens(r)) {
		pthread_mutex_lock(&mtx);
		char *at = bstrdup(access_token);
		pthread_mutex_unlock(&mtx);
		bool ok = validate(at);
		bfree(at);
		pthread_mutex_lock(&mtx);
		lstate = ok ? LOGIN_OK : LOGIN_NONE;
		user_code[0] = device_code[0] = 0;
		pthread_mutex_unlock(&mtx);
		notify();
		if (ok) {
			save_tokens();
			set_msg(false, "", NULL);
			blog(LOG_INFO, "[Alertatron] cuenta de Twitch conectada: %s", login_name);
		} else {
			set_msg(true, "%s", T_("Twitch.ErrorConexion"));
		}
	} else if (st == 400 && r && strstr(r, "authorization_pending")) {
		/* aun no lo ha confirmado */
	} else if (st == 0) {
		/* sin red: se reintenta */
	} else {
		blog(LOG_WARNING, "[Alertatron] Twitch rechazo la conexion (HTTP %ld): %s", st, r ? r : "");
		pthread_mutex_lock(&mtx);
		lstate = refresh_token ? LOGIN_OK : LOGIN_NONE;
		user_code[0] = device_code[0] = 0;
		pthread_mutex_unlock(&mtx);
		set_msg(true, "%s", T_("Twitch.Rechazado"));
	}
	bfree(r);
	pthread_mutex_lock(&mtx);
	login_next = now_s() + login_interval;
	pthread_mutex_unlock(&mtx);
}

/* ---------- eventos (EventSub) ---------- */

static bool enabled_kinds[ALT_KIND_COUNT];
static bool enabled_dirty = true;
static char running_token[128] = "";
static double next_validate = 0;

static void on_event(const struct alt_event *ev, void *data)
{
	(void)data;
	alt_alerts_push(ev);
}

void alt_twitch_set_enabled(const bool *en)
{
	pthread_mutex_lock(&mtx);
	if (memcmp(enabled_kinds, en, sizeof(enabled_kinds)) != 0) {
		memcpy(enabled_kinds, en, sizeof(enabled_kinds));
		enabled_dirty = true;
	}
	pthread_mutex_unlock(&mtx);
	if (wake)
		os_event_signal(wake);
}

/* Arranca, reinicia o para EventSub segun la cuenta y los eventos elegidos.
 * Solo desde el hilo de Twitch. */
static void maybe_eventsub(void)
{
	struct alt_eventsub_config cfg = {0};
	pthread_mutex_lock(&mtx);
	bool ok = lstate == LOGIN_OK && access_token && *access_token && user_id[0];
	bool any = false;
	for (int i = 0; i < ALT_KIND_COUNT; i++)
		any = any || enabled_kinds[i];
	bool want = ok && any;
	bool changed = want && (strcmp(running_token, access_token) != 0 || enabled_dirty);
	bool stop = !want && running_token[0];
	if (changed) {
		snprintf(cfg.client_id, sizeof(cfg.client_id), "%s", client_id());
		snprintf(cfg.token, sizeof(cfg.token), "%s", access_token);
		snprintf(cfg.broadcaster_id, sizeof(cfg.broadcaster_id), "%s", user_id);
		memcpy(cfg.enabled, enabled_kinds, sizeof(cfg.enabled));
		snprintf(running_token, sizeof(running_token), "%s", access_token);
		enabled_dirty = false;
	}
	if (stop)
		running_token[0] = 0;
	pthread_mutex_unlock(&mtx);
	if (changed)
		alt_eventsub_start(&cfg, on_event, NULL);
	else if (stop)
		alt_eventsub_stop();
}

static void *worker_main(void *param)
{
	(void)param;
	os_set_thread_name("alertatron-twitch");
	blog(LOG_INFO, "[Alertatron] Twitch: listo (%s)", *client_id() ? "app configurada" : "sin app");
	load_tokens();
	bool validated = false;
	while (!stopping) {
		os_event_timedwait(wake, 500);
		if (stopping)
			break;
		pthread_mutex_lock(&mtx);
		bool start = want_login;
		want_login = false;
		bool poll = lstate == LOGIN_WAITING && now_s() >= login_next;
		if (validated && now_s() >= next_validate)
			validated = false; /* Twitch pide comprobar el permiso cada hora */
		bool check = !validated && lstate == LOGIN_OK;
		char *at = check && access_token ? bstrdup(access_token) : NULL;
		pthread_mutex_unlock(&mtx);

		if (check) {
			/* al arrancar: comprobar que el permiso guardado sigue valiendo */
			validated = true;
			next_validate = now_s() + 3600;
			if (!at || !validate(at)) {
				if (refresh()) {
					pthread_mutex_lock(&mtx);
					char *nt = bstrdup(access_token);
					pthread_mutex_unlock(&mtx);
					validate(nt);
					bfree(nt);
					save_tokens();
				}
			}
			bfree(at);
		}
		if (start)
			login_begin();
		if (poll)
			login_poll();
		maybe_eventsub();
	}
	return NULL;
}

void alt_twitch_init(void)
{
	stopping = false;
	if (os_event_init(&wake, OS_EVENT_TYPE_AUTO) != 0)
		return;
	worker_ok = pthread_create(&worker, NULL, worker_main, NULL) == 0;
}

void alt_twitch_shutdown(void)
{
	alt_eventsub_stop();
	stopping = true;
	if (worker_ok) {
		os_event_signal(wake);
		pthread_join(worker, NULL);
		worker_ok = false;
	}
	if (wake) {
		os_event_destroy(wake);
		wake = NULL;
	}
	pthread_mutex_lock(&mtx);
	bfree(access_token);
	bfree(refresh_token);
	access_token = refresh_token = NULL;
	pthread_mutex_unlock(&mtx);
}

void alt_twitch_login(void)
{
	if (!*client_id()) {
		set_msg_quiet(true, "%s", T_("Twitch.SinClientId"));
		return;
	}
	blog(LOG_INFO, "[Alertatron] Twitch: boton Conectar pulsado%s", worker_ok ? "" : " (hilo NO iniciado)");
	pthread_mutex_lock(&mtx);
	want_login = true;
	pthread_mutex_unlock(&mtx);
	if (wake)
		os_event_signal(wake);
}

void alt_twitch_logout(void)
{
	clear_tokens();
	if (wake)
		os_event_signal(wake); /* el hilo para EventSub */
	set_msg_quiet(false, "", NULL);
	blog(LOG_INFO, "[Alertatron] cuenta de Twitch desconectada");
}

bool alt_twitch_connected(void)
{
	pthread_mutex_lock(&mtx);
	bool ok = lstate == LOGIN_OK;
	pthread_mutex_unlock(&mtx);
	return ok;
}

bool alt_twitch_status(char *out, size_t size)
{
	bool warn = false;
	pthread_mutex_lock(&mtx);
	struct dstr t = {0};
	if (!*client_id()) {
		dstr_copy(&t, T_("Twitch.SinClientId"));
		warn = true;
	} else if (lstate == LOGIN_WAITING) {
		dstr_printf(&t, T_("Twitch.Codigo"), user_code);
	} else if (lstate == LOGIN_OK) {
		dstr_printf(&t, T_("Twitch.Conectado"), login_name[0] ? login_name : "?");
	} else {
		dstr_copy(&t, T_("Twitch.NoConectado"));
		warn = true;
	}
	if (last_msg[0]) {
		dstr_cat(&t, "\n");
		dstr_cat(&t, last_msg);
		warn = warn || last_msg_warn;
	}
	snprintf(out, size, "%s", t.array ? t.array : "");
	dstr_free(&t);
	pthread_mutex_unlock(&mtx);
	return warn;
}

