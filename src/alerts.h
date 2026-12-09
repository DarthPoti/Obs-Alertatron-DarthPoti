/* Alertatron by DarthPoti - cola de alertas comun e historial
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "event.h"

void alt_alerts_init(void);
void alt_alerts_shutdown(void);

/* Desde cualquier hilo. Guarda en el historial y pone en cola. */
void alt_alerts_push(const struct alt_event *ev);

/* Lo llama la fuente en cada fotograma (hilo grafico): avanza la cola segun
 * el tiempo. Devuelve true si hay una alerta en pantalla y la copia en *ev,
 * con *t = segundos desde que empezo y *dur = duracion total; *seq cambia con
 * cada alerta nueva. */
bool alt_alerts_current(uint64_t now_ns, struct alt_event *ev, float *t, float *dur, uint32_t *seq);

void alt_alerts_skip(void);
void alt_alerts_set_paused(bool paused);
