/* Alertatron by DarthPoti - cola de alertas comun e historial
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "event.h"
#include "config.h"

void alt_alerts_init(void);
void alt_alerts_shutdown(void);

/* Desde cualquier hilo. Guarda en el historial y, si la casilla de ese
 * evento esta marcada (y supera el minimo), la pone en cola. */
void alt_alerts_push(const struct alt_event *ev);

/* Lo llama la fuente en cada fotograma: avanza la cola segun el reloj.
 * true si hay alerta en pantalla: copia evento y aspecto, *t = segundos
 * desde que empezo y *seq cambia con cada alerta nueva. */
bool alt_alerts_current(uint64_t now_ns, struct alt_event *ev, struct alt_look *look, float *t, uint32_t *seq);

void alt_alerts_skip(void);
void alt_alerts_set_paused(bool paused);
bool alt_alerts_paused(void);
int alt_alerts_queued(void);

/* Historial (del mas nuevo al mas antiguo) */
size_t alt_history_count(void);
bool alt_history_get(size_t i, struct alt_event *out);
/* Vuelve a lanzar una alerta del historial (no cuenta en metas ni totales) */
void alt_history_replay(size_t i);
void alt_history_clear(void);
/* Avisa cuando cambia el historial (para el panel); se llama sin mutex. */
void alt_history_set_listener(void (*cb)(void *), void *data);

/* Sonido de serie de cada evento (data/sonidos/) */
const char *alt_default_sound(enum alt_kind k);
