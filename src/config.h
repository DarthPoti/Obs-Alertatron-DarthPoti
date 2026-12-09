/* Alertatron by DarthPoti - ajustes de cada alerta (se guardan en el perfil)
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "event.h"

#define ALT_MAX_VARIATIONS 4
#define ALT_PLATFORMS 4

/* Como se ve y suena una alerta */
struct alt_look {
	char tpl[32];        /* plantilla: "tron-escaner", personaje, ... */
	char title[160];     /* admite {usuario} {cantidad} {meses} {mensaje} {detalle} {nivel} */
	char text[256];
	char image[512];     /* archivo propio (PNG/JPG/GIF/WebM/MOV); "" = el de la plantilla */
	char sound[512];     /* archivo propio (MP3/OGG/WAV); "" = el de la plantilla */
	int volume;          /* 0-100 */
	int duration_ms;     /* 2000-30000 */
};

struct alt_variation {
	bool used;
	int64_t from_amount; /* desde esta cantidad se usa este aspecto */
	struct alt_look look;
};

struct alt_alert_cfg {
	bool enabled;        /* la casilla */
	int64_t min_amount;  /* por debajo no se muestra */
	struct alt_look look;
	struct alt_variation var[ALT_MAX_VARIATIONS];
};

void alt_config_load(void);
void alt_config_save(void);

/* Copia de los ajustes de un evento (seguro desde cualquier hilo) */
void alt_config_get(enum alt_platform p, enum alt_kind k, struct alt_alert_cfg *out);
void alt_config_set(enum alt_platform p, enum alt_kind k, const struct alt_alert_cfg *in);

/* Que eventos tiene cada plataforma (para la lista con casillas) */
bool alt_kind_supported(enum alt_platform p, enum alt_kind k);
/* Nombre visible del evento, traducido */
const char *alt_kind_label(enum alt_kind k);

/* Decide si una alerta se muestra y con que aspecto (variacion por cantidad). */
bool alt_config_resolve(const struct alt_event *ev, struct alt_look *out);

/* Sustituye las variables del texto. Liberar con bfree. */
char *alt_format(const char *tpl, const struct alt_event *ev);
