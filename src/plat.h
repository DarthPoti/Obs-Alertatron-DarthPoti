/* Alertatron by DarthPoti - conexiones de Kick, YouTube y TikTok
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Cada plataforma tiene un hilo propio (detach) que se conecta, reconecta
 * solo y manda los eventos a la cola comun. Parar nunca espera a una
 * peticion lenta: el hilo guarda su propia copia y se libera al acabar. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "event.h"
#include "ws.h"

/* Ajustes de texto de cada plataforma */
enum alt_plat_field {
	ALT_PF_CHANNEL = 0, /* Kick: canal; YouTube: canal o enlace; TikTok: direccion de TikFinity */
	ALT_PF_KEY = 1,     /* YouTube: clave propia de Google (opcional) */
};

enum alt_plat_state {
	ALT_PS_STOPPED,
	ALT_PS_CONNECTING,
	ALT_PS_CONNECTED,
	ALT_PS_WAITING,   /* esperando al directo o a TikFinity */
	ALT_PS_ERROR,
};

void alt_plats_init(void);     /* carga ajustes y conecta las que estaban activas */
void alt_plats_shutdown(void); /* para todo sin esperar */

/* acc = cuenta 0..ALT_MAX_ACCOUNTS-1 de esa plataforma */
void alt_plat_connect(enum alt_platform p, int acc);
void alt_plat_disconnect(enum alt_platform p, int acc);
bool alt_plat_active(enum alt_platform p, int acc);    /* el usuario la tiene conectada */
bool alt_plat_connected(enum alt_platform p, int acc); /* recibe eventos ahora mismo */
/* Texto de estado; true si es un aviso */
bool alt_plat_status(enum alt_platform p, int acc, char *out, size_t n);

void alt_plat_get(enum alt_platform p, int acc, int field, char *out, size_t n);
void alt_plat_set(enum alt_platform p, int acc, int field, const char *value); /* guarda y reconecta si hace falta */

/* ---- para los hilos de cada plataforma ---- */
struct alt_plat_run;
bool alt_plat_stopping(struct alt_plat_run *r);
/* Espera troceada; false si hay que parar */
bool alt_plat_sleep(struct alt_plat_run *r, int ms);
/* key = clave de traduccion; arg puede ser NULL (se sustituye en %s) */
void alt_plat_state(struct alt_plat_run *r, enum alt_plat_state st, const char *key, const char *arg);
void alt_plat_set_ws(struct alt_plat_run *r, alt_ws_t *ws);
/* Rellena hora y plataforma, quita repetidos por id y lo pone en la cola */
void alt_plat_emit(struct alt_plat_run *r, struct alt_event *ev);
const char *alt_plat_field(struct alt_plat_run *r, int field);
/* Nombre del canal para la variable {cuenta} */
void alt_plat_set_channel(struct alt_plat_run *r, const char *name);

void alt_run_kick(struct alt_plat_run *r);
void alt_run_youtube(struct alt_plat_run *r);
void alt_run_tiktok(struct alt_plat_run *r);

/* Utilidades para los conectores */
char *alt_extract_between(const char *hay, const char *prefix, char end); /* bfree */
/* JSON: entero aunque venga como texto ("123") */
long long alt_json_int(void *obs_data, const char *key);

/* Para pruebas: traduce un mensaje de TikFinity / del rele de Kick a evento.
 * true si es una alerta. */
bool alt_tiktok_parse(const char *json, struct alt_event *ev);
bool alt_kick_parse(const char *json, struct alt_event *ev);
