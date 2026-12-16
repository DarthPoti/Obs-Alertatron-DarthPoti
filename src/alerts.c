/* Alertatron by DarthPoti - cola de alertas comun e historial
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Todas las fuentes "Alertatron · Alertas" muestran la misma alerta a la vez:
 * el estado es global y avanza con el reloj, sea cual sea la fuente que lo
 * consulte. El mutex solo protege esta memoria: nunca se llama a OBS con el
 * cogido. */
#include "alerts.h"
#include <obs-module.h>
#include <util/threading.h>
#include <util/platform.h>
#include <util/bmem.h>
#include <string.h>
#include <time.h>

#define QMAX 256
#define HMAX 500
#define GAP_NS 800000000ULL /* pausa entre alertas */

struct item {
	struct alt_event ev;
	struct alt_look look;
};

static pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
static struct item queue[QMAX];
static int q_head, q_len;
static struct item cur;
static bool cur_on, paused;
static uint64_t cur_start, idle_since;
static uint32_t seq;
static struct alt_event *hist; /* anillo: hist_head = el mas nuevo */
static size_t hist_len, hist_head;
static void (*listener)(void *);
static void *listener_data;

void alt_alerts_init(void)
{
	pthread_mutex_lock(&mtx);
	if (!hist)
		hist = bzalloc(sizeof(*hist) * HMAX);
	pthread_mutex_unlock(&mtx);
}

void alt_alerts_shutdown(void)
{
	pthread_mutex_lock(&mtx);
	q_len = 0;
	cur_on = false;
	listener = NULL;
	bfree(hist);
	hist = NULL;
	hist_len = hist_head = 0;
	pthread_mutex_unlock(&mtx);
}

static void enqueue(const struct alt_event *ev, const struct alt_look *look)
{
	if (q_len < QMAX) {
		struct item *it = &queue[(q_head + q_len) % QMAX];
		it->ev = *ev;
		it->look = *look;
		q_len++;
	}
}

static void notify_history(void)
{
	pthread_mutex_lock(&mtx);
	void (*cb)(void *) = listener;
	void *d = listener_data;
	pthread_mutex_unlock(&mtx);
	if (cb)
		cb(d);
}

void alt_alerts_push(const struct alt_event *ev)
{
	struct alt_look look;
	bool show = alt_config_resolve(ev, &look);
	pthread_mutex_lock(&mtx);
	if (hist && !ev->replay) {
		struct alt_event stamped = *ev;
		time_t now = time(NULL);
		struct tm tmv;
#ifdef _WIN32
		localtime_s(&tmv, &now);
#else
		localtime_r(&now, &tmv);
#endif
		strftime(stamped.clock, sizeof(stamped.clock), "%H:%M:%S", &tmv);
		hist_head = (hist_head + HMAX - 1) % HMAX;
		hist[hist_head] = stamped;
		if (hist_len < HMAX)
			hist_len++;
	}
	if (show)
		enqueue(ev, &look);
	pthread_mutex_unlock(&mtx);
	if (!ev->replay)
		notify_history();
}

bool alt_alerts_current(uint64_t now, struct alt_event *ev, struct alt_look *look, float *t, uint32_t *s)
{
	pthread_mutex_lock(&mtx);
	if (cur_on && (now - cur_start) / 1000000ULL >= (uint64_t)cur.look.duration_ms) {
		cur_on = false;
		idle_since = now;
	}
	if (!cur_on && !paused && q_len > 0 && now - idle_since >= GAP_NS) {
		cur = queue[q_head];
		q_head = (q_head + 1) % QMAX;
		q_len--;
		cur_on = true;
		cur_start = now;
		seq++;
	}
	bool on = cur_on;
	if (on) {
		*ev = cur.ev;
		*look = cur.look;
		*t = (float)(now - cur_start) / 1e9f;
		*s = seq;
	}
	pthread_mutex_unlock(&mtx);
	return on;
}

void alt_alerts_skip(void)
{
	pthread_mutex_lock(&mtx);
	if (cur_on) {
		cur_on = false;
		idle_since = os_gettime_ns();
	}
	pthread_mutex_unlock(&mtx);
}

void alt_alerts_set_paused(bool p)
{
	pthread_mutex_lock(&mtx);
	paused = p;
	pthread_mutex_unlock(&mtx);
}

bool alt_alerts_paused(void)
{
	pthread_mutex_lock(&mtx);
	bool p = paused;
	pthread_mutex_unlock(&mtx);
	return p;
}

int alt_alerts_queued(void)
{
	pthread_mutex_lock(&mtx);
	int n = q_len;
	pthread_mutex_unlock(&mtx);
	return n;
}

size_t alt_history_count(void)
{
	pthread_mutex_lock(&mtx);
	size_t n = hist_len;
	pthread_mutex_unlock(&mtx);
	return n;
}

bool alt_history_get(size_t i, struct alt_event *out)
{
	pthread_mutex_lock(&mtx);
	bool ok = hist && i < hist_len;
	if (ok)
		*out = hist[(hist_head + i) % HMAX];
	pthread_mutex_unlock(&mtx);
	return ok;
}

void alt_history_replay(size_t i)
{
	struct alt_event ev;
	if (!alt_history_get(i, &ev))
		return;
	ev.replay = true; /* no cuenta en metas ni totales; se ve aunque la casilla este quitada */
	alt_alerts_push(&ev);
}

void alt_history_clear(void)
{
	pthread_mutex_lock(&mtx);
	hist_len = 0;
	pthread_mutex_unlock(&mtx);
	notify_history();
}

void alt_history_set_listener(void (*cb)(void *), void *data)
{
	pthread_mutex_lock(&mtx);
	listener = cb;
	listener_data = data;
	pthread_mutex_unlock(&mtx);
}

const char *alt_default_sound(enum alt_kind k)
{
	switch (k) {
	case ALT_FOLLOW: return "sonidos/01-seguidor.ogg";
	case ALT_SUB: return "sonidos/02-suscripcion.ogg";
	case ALT_RESUB: return "sonidos/03-resuscripcion.ogg";
	case ALT_SUB_GIFT:
	case ALT_MEMBER_GIFT: return "sonidos/04-regalo-subs.ogg";
	case ALT_BITS:
	case ALT_POWERUP:
	case ALT_KICKS:
	case ALT_GIFT:
	case ALT_TREASURE: return "sonidos/05-bits.ogg";
	case ALT_CHARITY:
	case ALT_SUPERCHAT:
	case ALT_SUPERSTICKER: return "sonidos/06-donacion.ogg";
	case ALT_RAID:
	case ALT_SHOUTOUT: return "sonidos/07-raid.ogg";
	case ALT_MEMBER:
	case ALT_MEMBER_MILESTONE: return "sonidos/09-miembro.ogg";
	case ALT_HYPE_TRAIN:
	case ALT_HYPE_TRAIN_END:
	case ALT_GOAL_END: return "sonidos/08-hype-meta.ogg";
	default: return "sonidos/10-generico.ogg";
	}
}
