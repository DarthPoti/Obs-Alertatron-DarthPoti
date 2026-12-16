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
/* account = 0..ALT_MAX_ACCOUNTS-1 */
void alt_twitch_login(int account);
void alt_twitch_logout(int account);
bool alt_twitch_connected(int account);
void alt_twitch_name(int account, char *out, size_t n);

/* Texto de estado para los ajustes. Devuelve true si es un aviso. */
bool alt_twitch_status(int account, char *out, size_t size);

/* Eventos elegidos (casillas); arranca o reinicia EventSub si cambia. */
void alt_twitch_set_enabled(const bool *enabled_kinds);
