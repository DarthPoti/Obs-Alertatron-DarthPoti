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

/* Una por cuenta (hasta ALT_MAX_ACCOUNTS); todo protegido por mtx */
struct acct {
	char *access_token, *refresh_token;
	char user_id[32], login_name[64];
	enum login_state lstate;
	bool want_login, want_logout;
	char user_code[32], device_code[128], verify_url[256];
	double login_deadline, login_interval, login_next;
	char last_msg[256];
	bool last_msg_warn;
	char running_token[128];
	double next_validate;
	bool validated;
};
static struct acct A[ALT_MAX_ACCOUNTS];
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

static void set_msg_quiet(struct acct *a, bool warn, const char *fmt, const char *arg)
{
	pthread_mutex_lock(&mtx);
	snprintf(a->last_msg, sizeof(a->last_msg), fmt, arg ? arg : "");
	a->last_msg_warn = warn;
	pthread_mutex_unlock(&mtx);
}

/* desde el hilo de Twitch: ademas repinta los ajustes */
static void set_msg(struct acct *a, bool warn, const char *fmt, const char *arg)
{
	set_msg_quiet(a, warn, fmt, arg);
	notify();
}

/* ---------- guardar el permiso ---------- */

/* twitch.json (cuenta 1, como en la beta), twitch-2.json, twitch-3.json... */
static char *store_path(struct acct *a)
{
	int i = (int)(a - A);
	if (i == 0)
		return obs_module_config_path("twitch.json");
	char name[32];
	snprintf(name, sizeof(name), "twitch-%d.json", i + 1);
	return obs_module_config_path(name);
}

static void save_tokens(struct acct *a)
{
	char *dir = obs_module_config_path("");
	if (dir) {
		os_mkdirs(dir);
		bfree(dir);
	}
	char *path = store_path(a);
	if (!path)
		return;
	obs_data_t *d = obs_data_create();
	pthread_mutex_lock(&mtx);
	if (a->refresh_token) {
		obs_data_set_string(d, "a->access_token", a->access_token ? a->access_token : "");
		obs_data_set_string(d, "a->refresh_token", a->refresh_token);
		obs_data_set_string(d, "a->user_id", a->user_id);
		obs_data_set_string(d, "login", a->login_name);
	}
	pthread_mutex_unlock(&mtx);
	obs_data_save_json_safe(d, path, "tmp", "bak");
	obs_data_release(d);
	bfree(path);
}

static void load_tokens(struct acct *a)
{
	char *path = store_path(a);
	if (!path)
		return;
	obs_data_t *d = obs_data_create_from_json_file_safe(path, "bak");
	bfree(path);
	if (!d)
		return;
	const char *rt = obs_data_get_string(d, "a->refresh_token");
	pthread_mutex_lock(&mtx);
	if (rt && *rt) {
		a->refresh_token = bstrdup(rt);
		a->access_token = bstrdup(obs_data_get_string(d, "a->access_token"));
		snprintf(a->user_id, sizeof(a->user_id), "%s", obs_data_get_string(d, "a->user_id"));
		snprintf(a->login_name, sizeof(a->login_name), "%s", obs_data_get_string(d, "login"));
		a->lstate = LOGIN_OK;
	}
	pthread_mutex_unlock(&mtx);
	obs_data_release(d);
}

static void clear_tokens(struct acct *a)
{
	pthread_mutex_lock(&mtx);
	bfree(a->access_token);
	bfree(a->refresh_token);
	a->access_token = a->refresh_token = NULL;
	a->user_id[0] = a->login_name[0] = 0;
	a->lstate = LOGIN_NONE;
	pthread_mutex_unlock(&mtx);
	save_tokens(a);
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
static bool validate(struct acct *a, const char *token)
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
		snprintf(a->user_id, sizeof(a->user_id), "%s", obs_data_get_string(d, "a->user_id"));
		snprintf(a->login_name, sizeof(a->login_name), "%s", obs_data_get_string(d, "login"));
		pthread_mutex_unlock(&mtx);
		ok = a->user_id[0] != 0;
		obs_data_release(d);
	}
	bfree(r);
	return ok;
}

static bool take_tokens(struct acct *a, const char *json)
{
	obs_data_t *d = parse(json);
	if (!d)
		return false;
	const char *at = obs_data_get_string(d, "a->access_token");
	const char *rt = obs_data_get_string(d, "a->refresh_token");
	bool ok = at && *at;
	if (ok) {
		pthread_mutex_lock(&mtx);
		bfree(a->access_token);
		a->access_token = bstrdup(at);
		if (rt && *rt) {
			bfree(a->refresh_token);
			a->refresh_token = bstrdup(rt);
		}
		pthread_mutex_unlock(&mtx);
	}
	obs_data_release(d);
	return ok;
}

/* Renueva el permiso caducado. Devuelve false si Twitch ya no lo acepta. */
static bool refresh(struct acct *a)
{
	pthread_mutex_lock(&mtx);
	char *rt = a->refresh_token ? alt_url_encode(a->refresh_token) : NULL;
	pthread_mutex_unlock(&mtx);
	if (!rt)
		return false;
	struct dstr body = {0};
	dstr_printf(&body, "client_id=%s&grant_type=a->refresh_token&a->refresh_token=%s", client_id(), rt);
	bfree(rt);
	long st = 0;
	char *r = alt_http("POST", ID_URL "/token",
			    "Content-Type: application/x-www-form-urlencoded\r\n", body.array, &st);
	dstr_free(&body);
	bool ok = st == 200 && take_tokens(a, r);
	bfree(r);
	if (ok) {
		save_tokens(a);
	} else if (st == 400 || st == 401) {
		blog(LOG_WARNING, "[Alertatron] Twitch ya no acepta el permiso: vuelve a conectar la cuenta");
		clear_tokens(a);
		set_msg(a, true, "%s", T_("Twitch.Caducado"));
	}
	return ok;
}

/* ---------- conectar la cuenta ---------- */

static void login_begin(struct acct *a)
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
		set_msg(a, true, "%s", T_("Twitch.ErrorConexion"));
		pthread_mutex_lock(&mtx);
		a->lstate = a->refresh_token ? LOGIN_OK : LOGIN_NONE;
		pthread_mutex_unlock(&mtx);
		bfree(r);
		return;
	}
	pthread_mutex_lock(&mtx);
	snprintf(a->user_code, sizeof(a->user_code), "%s", obs_data_get_string(d, "a->user_code"));
	snprintf(a->device_code, sizeof(a->device_code), "%s", obs_data_get_string(d, "a->device_code"));
	snprintf(a->verify_url, sizeof(a->verify_url), "%s", obs_data_get_string(d, "verification_uri"));
	double interval = (double)obs_data_get_int(d, "interval");
	a->login_interval = interval >= 1 ? interval : 5;
	double exp = (double)obs_data_get_int(d, "expires_in");
	a->login_deadline = now_s() + (exp > 0 ? exp : 1800);
	a->login_next = now_s() + a->login_interval;
	a->lstate = LOGIN_WAITING;
	a->last_msg[0] = 0;
	pthread_mutex_unlock(&mtx);
	notify();
	pthread_mutex_lock(&mtx);
	char url[256];
	snprintf(url, sizeof(url), "%s", a->verify_url);
	pthread_mutex_unlock(&mtx);
	obs_data_release(d);
	bfree(r);
	blog(LOG_INFO, "[Alertatron] conectar Twitch: abre %s y confirma el codigo", url);
	if (*url)
		open_browser(url);
}

static void login_poll(struct acct *a)
{
	pthread_mutex_lock(&mtx);
	char *dc = alt_url_encode(a->device_code);
	bool expired = now_s() > a->login_deadline;
	pthread_mutex_unlock(&mtx);
	if (expired) {
		bfree(dc);
		pthread_mutex_lock(&mtx);
		a->lstate = a->refresh_token ? LOGIN_OK : LOGIN_NONE;
		pthread_mutex_unlock(&mtx);
		set_msg(a, true, "%s", T_("Twitch.CodigoCaducado"));
		return;
	}
	char *sc = alt_url_encode(SCOPES);
	struct dstr body = {0};
	dstr_printf(&body,
		    "client_id=%s&scopes=%s&a->device_code=%s&grant_type=urn%%3Aietf%%3Aparams%%3Aoauth%%3Agrant-type%%3Adevice_code",
		    client_id(), sc, dc);
	bfree(sc);
	bfree(dc);
	long st = 0;
	char *r = alt_http("POST", ID_URL "/token",
			    "Content-Type: application/x-www-form-urlencoded\r\n", body.array, &st);
	dstr_free(&body);
	if (st == 200 && take_tokens(a, r)) {
		pthread_mutex_lock(&mtx);
		char *at = bstrdup(a->access_token);
		pthread_mutex_unlock(&mtx);
		bool ok = validate(a, at);
		bfree(at);
		pthread_mutex_lock(&mtx);
		a->lstate = ok ? LOGIN_OK : LOGIN_NONE;
		a->user_code[0] = a->device_code[0] = 0;
		pthread_mutex_unlock(&mtx);
		notify();
		if (ok) {
			save_tokens(a);
			set_msg(a, false, "", NULL);
			blog(LOG_INFO, "[Alertatron] cuenta de Twitch conectada: %s", a->login_name);
		} else {
			set_msg(a, true, "%s", T_("Twitch.ErrorConexion"));
		}
	} else if (st == 400 && r && strstr(r, "authorization_pending")) {
		/* aun no lo ha confirmado */
	} else if (st == 0) {
		/* sin red: se reintenta */
	} else {
		blog(LOG_WARNING, "[Alertatron] Twitch rechazo la conexion (HTTP %ld): %s", st, r ? r : "");
		pthread_mutex_lock(&mtx);
		a->lstate = a->refresh_token ? LOGIN_OK : LOGIN_NONE;
		a->user_code[0] = a->device_code[0] = 0;
		pthread_mutex_unlock(&mtx);
		set_msg(a, true, "%s", T_("Twitch.Rechazado"));
	}
	bfree(r);
	pthread_mutex_lock(&mtx);
	a->login_next = now_s() + a->login_interval;
	pthread_mutex_unlock(&mtx);
}

/* ---------- eventos (EventSub) ---------- */

static bool enabled_kinds[ALT_KIND_COUNT];
static int enabled_gen = 1; /* cambia con las casillas: reinicia EventSub de cada cuenta */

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
		enabled_gen++;
	}
	pthread_mutex_unlock(&mtx);
	if (wake)
		os_event_signal(wake);
}

static struct acct *acct_of(int i)
{
	return i >= 0 && i < ALT_MAX_ACCOUNTS ? &A[i] : NULL;
}

/* Arranca, reinicia o para EventSub segun la cuenta y los eventos elegidos.
 * Solo desde el hilo de Twitch. */
static int running_gen[ALT_MAX_ACCOUNTS];
static void maybe_eventsub(struct acct *a)
{
	int i = (int)(a - A);
	struct alt_eventsub_config cfg = {0};
	pthread_mutex_lock(&mtx);
	bool ok = a->lstate == LOGIN_OK && a->access_token && *a->access_token && a->user_id[0];
	bool any = false;
	for (int k = 0; k < ALT_KIND_COUNT; k++)
		any = any || enabled_kinds[k];
	bool want = ok && any;
	bool changed = want && (strcmp(a->running_token, a->access_token) != 0 || running_gen[i] != enabled_gen);
	bool stop = !want && a->running_token[0];
	if (changed) {
		snprintf(cfg.client_id, sizeof(cfg.client_id), "%s", client_id());
		snprintf(cfg.token, sizeof(cfg.token), "%s", a->access_token);
		snprintf(cfg.broadcaster_id, sizeof(cfg.broadcaster_id), "%s", a->user_id);
		snprintf(cfg.login, sizeof(cfg.login), "%s", a->login_name);
		cfg.account = i;
		memcpy(cfg.enabled, enabled_kinds, sizeof(cfg.enabled));
		snprintf(a->running_token, sizeof(a->running_token), "%s", a->access_token);
		running_gen[i] = enabled_gen;
	}
	if (stop)
		a->running_token[0] = 0;
	pthread_mutex_unlock(&mtx);
	if (changed)
		alt_eventsub_start(&cfg, on_event, NULL);
	else if (stop)
		alt_eventsub_stop(i);
}

static void account_tick(struct acct *a)
{
	pthread_mutex_lock(&mtx);
	bool start = a->want_login;
	a->want_login = false;
	bool poll = a->lstate == LOGIN_WAITING && now_s() >= a->login_next;
	if (a->validated && now_s() >= a->next_validate)
		a->validated = false; /* Twitch pide comprobar el permiso cada hora */
	bool check = !a->validated && a->lstate == LOGIN_OK;
	char *at = check && a->access_token ? bstrdup(a->access_token) : NULL;
	pthread_mutex_unlock(&mtx);

	if (check) {
		/* al arrancar: comprobar que el permiso guardado sigue valiendo */
		a->validated = true;
		a->next_validate = now_s() + 3600;
		if (!at || !validate(a, at)) {
			if (refresh(a)) {
				pthread_mutex_lock(&mtx);
				char *nt = bstrdup(a->access_token);
				pthread_mutex_unlock(&mtx);
				validate(a, nt);
				bfree(nt);
				save_tokens(a);
			}
		}
		bfree(at);
	}
	if (start)
		login_begin(a);
	if (poll)
		login_poll(a);
	maybe_eventsub(a);
}

static void *worker_main(void *param)
{
	(void)param;
	os_set_thread_name("alertatron-twitch");
	blog(LOG_INFO, "[Alertatron] Twitch: listo (%s)", *client_id() ? "app configurada" : "sin app");
	for (int i = 0; i < ALT_MAX_ACCOUNTS; i++)
		load_tokens(&A[i]);
	while (!stopping) {
		os_event_timedwait(wake, 500);
		for (int i = 0; i < ALT_MAX_ACCOUNTS && !stopping; i++)
			account_tick(&A[i]);
	}
	return NULL;
}

void alt_twitch_init(void)
{
	stopping = false;
	for (int i = 0; i < ALT_MAX_ACCOUNTS; i++)
		A[i].login_interval = 5;
	if (os_event_init(&wake, OS_EVENT_TYPE_AUTO) != 0)
		return;
	worker_ok = pthread_create(&worker, NULL, worker_main, NULL) == 0;
}

void alt_twitch_shutdown(void)
{
	alt_eventsub_stop(-1);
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
	for (int i = 0; i < ALT_MAX_ACCOUNTS; i++) {
		bfree(A[i].access_token);
		bfree(A[i].refresh_token);
		A[i].access_token = A[i].refresh_token = NULL;
	}
	pthread_mutex_unlock(&mtx);
}

void alt_twitch_login(int account)
{
	struct acct *a = acct_of(account);
	if (!a)
		return;
	if (!*client_id()) {
		set_msg_quiet(a, true, "%s", T_("Twitch.SinClientId"));
		return;
	}
	blog(LOG_INFO, "[Alertatron] Twitch: boton Conectar pulsado (cuenta %d)%s", account + 1,
	     worker_ok ? "" : " (hilo NO iniciado)");
	pthread_mutex_lock(&mtx);
	a->want_login = true;
	pthread_mutex_unlock(&mtx);
	if (wake)
		os_event_signal(wake);
}

void alt_twitch_logout(int account)
{
	struct acct *a = acct_of(account);
	if (!a)
		return;
	clear_tokens(a);
	if (wake)
		os_event_signal(wake); /* el hilo para EventSub */
	set_msg_quiet(a, false, "", NULL);
	blog(LOG_INFO, "[Alertatron] cuenta de Twitch %d desconectada", account + 1);
}

bool alt_twitch_connected(int account)
{
	struct acct *a = acct_of(account);
	if (!a)
		return false;
	pthread_mutex_lock(&mtx);
	bool ok = a->lstate == LOGIN_OK;
	pthread_mutex_unlock(&mtx);
	return ok;
}

void alt_twitch_name(int account, char *out, size_t n)
{
	struct acct *a = acct_of(account);
	pthread_mutex_lock(&mtx);
	snprintf(out, n, "%s", a && a->lstate == LOGIN_OK ? a->login_name : "");
	pthread_mutex_unlock(&mtx);
}

bool alt_twitch_status(int account, char *out, size_t size)
{
	struct acct *a = acct_of(account);
	if (!a) {
		snprintf(out, size, "%s", "");
		return false;
	}
	bool warn = false;
	pthread_mutex_lock(&mtx);
	struct dstr t = {0};
	if (!*client_id()) {
		dstr_copy(&t, T_("Twitch.SinClientId"));
		warn = true;
	} else if (a->lstate == LOGIN_WAITING) {
		dstr_printf(&t, T_("Twitch.Codigo"), a->user_code);
	} else if (a->lstate == LOGIN_OK) {
		dstr_printf(&t, T_("Twitch.Conectado"), a->login_name[0] ? a->login_name : "?");
	} else {
		dstr_copy(&t, T_("Twitch.NoConectado"));
		warn = true;
	}
	if (a->last_msg[0]) {
		dstr_cat(&t, "\n");
		dstr_cat(&t, a->last_msg);
		warn = warn || a->last_msg_warn;
	}
	snprintf(out, size, "%s", t.array ? t.array : "");
	dstr_free(&t);
	pthread_mutex_unlock(&mtx);
	return warn;
}
