/* Alertatron by DarthPoti - ajustes de cada alerta (se guardan en el perfil)
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "event.h"

#define ALT_MAX_VARIATIONS 8
#define ALT_PLATFORMS 4

/* Como se ve y suena una alerta */
struct alt_look {
	char tpl[32];        /* panel: "tron-escaner", "radar", "expediente", "senal", "hex", "objetivo", "hex-oro" */
	char character[32];  /* personaje animado: "", "poti", "voltio", "rex", "chispa" */
	char title[160];     /* admite {usuario} {cantidad} {meses} {mensaje} {detalle} {nivel} {cuenta} */
	char text[256];
	char image[512];     /* archivo propio (PNG/JPG/GIF/WebM/MOV); "" = el de la plantilla */
	char sound[512];     /* archivo propio (MP3/OGG/WAV); "" = el de la plantilla */
	int volume;          /* 0-100 */
	int duration_ms;     /* 2000-30000 */
};

/* Condiciones de una variacion (como en StreamElements) */
enum alt_var_cond {
	ALT_VC_MIN_AMOUNT = 0, /* cantidad >= valor (bits, espectadores, subs regaladas...) */
	ALT_VC_EXACT = 1,      /* cantidad == valor */
	ALT_VC_RANDOM = 2,     /* al azar: valor = % de probabilidad (1-100) */
	ALT_VC_TIER = 3,       /* nivel de sub == valor (1, 2, 3; 4 = Prime) */
	ALT_VC_MONTHS = 4,     /* meses >= valor (resub) */
	ALT_VC_COUNT
};

struct alt_variation {
	bool used;
	int cond;            /* enum alt_var_cond */
	int64_t value;
	struct alt_look look; /* diseno completo propio */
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
const char *alt_kind_label_on(enum alt_platform p, enum alt_kind k);

bool alt_kind_has_amount(enum alt_kind k);
/* Que condiciones de variacion tienen sentido en cada evento */
bool alt_var_cond_supported(enum alt_kind k, int cond);

/* Decide si una alerta se muestra y con que aspecto. Prioridad entre las
 * variaciones que se cumplen: cantidad exacta > nivel > meses (el mas alto) >
 * cantidad minima (la mas alta) > al azar. ev->force_var (1..N) fuerza una. */
bool alt_config_resolve(const struct alt_event *ev, struct alt_look *out);

/* Sustituye las variables del texto. Liberar con bfree. */
char *alt_format(const char *tpl, const struct alt_event *ev);
