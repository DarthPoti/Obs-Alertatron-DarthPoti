/* Alertatron by DarthPoti - cola de alertas comun e historial
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Todas las fuentes "Alertatron · Alertas" muestran la misma alerta a la vez:
 * el estado es global y avanza con el reloj, sea cual sea la fuente que lo
 * consulte. El mutex solo protege esta memoria: nunca se llama a OBS con el
 * cogido. */
#include "alerts.h"
#include <util/threading.h>
#include <util/bmem.h>
#include <string.h>

#define QMAX 256
#define DUR 6.0f
#define GAP_NS 800000000ULL /* pausa entre alertas */

static pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
static struct alt_event queue[QMAX];
static int q_head, q_len;
static struct alt_event cur;
static bool cur_on, paused;
static uint64_t cur_start, idle_since;
static uint32_t seq;

void alt_alerts_init(void) {}

void alt_alerts_shutdown(void)
{
	pthread_mutex_lock(&mtx);
	q_len = 0;
	cur_on = false;
	pthread_mutex_unlock(&mtx);
}

void alt_alerts_push(const struct alt_event *ev)
{
	pthread_mutex_lock(&mtx);
	if (q_len < QMAX) {
		queue[(q_head + q_len) % QMAX] = *ev;
		q_len++;
	}
	pthread_mutex_unlock(&mtx);
}

bool alt_alerts_current(uint64_t now, struct alt_event *ev, float *t, float *dur, uint32_t *s)
{
	pthread_mutex_lock(&mtx);
	if (cur_on && (float)(now - cur_start) / 1e9f >= DUR) {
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
		*ev = cur;
		*t = (float)(now - cur_start) / 1e9f;
		*dur = DUR;
		*s = seq;
	}
	pthread_mutex_unlock(&mtx);
	return on;
}

void alt_alerts_skip(void)
{
	pthread_mutex_lock(&mtx);
	cur_on = false;
	idle_since = 0;
	pthread_mutex_unlock(&mtx);
}

void alt_alerts_set_paused(bool p)
{
	pthread_mutex_lock(&mtx);
	paused = p;
	pthread_mutex_unlock(&mtx);
}
