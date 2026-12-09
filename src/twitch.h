/* Alertatron by DarthPoti - cuenta de Twitch
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdbool.h>
#include <stddef.h>

#include <obs.h>

void alt_twitch_init(void);
/* Los filtros se apuntan para que sus ajustes se repinten solos. */
void alt_twitch_watch(obs_source_t *src, bool on);
void alt_twitch_shutdown(void);

/* Empieza a conectar la cuenta: pide un codigo a Twitch y abre el navegador
 * en twitch.tv/activate. */
void alt_twitch_login(void);
void alt_twitch_logout(void);
bool alt_twitch_connected(void);

/* Texto de estado para los ajustes. Devuelve true si es un aviso. */
bool alt_twitch_status(char *out, size_t size);

/* Eventos elegidos (casillas); arranca o reinicia EventSub si cambia. */
void alt_twitch_set_enabled(const bool *enabled_kinds);
