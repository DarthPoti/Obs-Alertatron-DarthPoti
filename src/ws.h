/* Alertatron by DarthPoti - cliente WebSocket minimo (wss:// y ws://)
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Windows: WinHTTP (WebSocket del sistema). Mac y Linux: libcurl en modo
 * CONNECT_ONLY + protocolo WebSocket propio, porque el libcurl del sistema
 * (Ubuntu 24.04: 8.5.0, macOS) no trae WebSocket activado. */
#pragma once
#include <stddef.h>
#include <stdbool.h>

typedef struct alt_ws alt_ws_t;

/* Conecta (bloquea como mucho ~15 s). NULL si falla; err recibe el motivo. */
alt_ws_t *alt_ws_connect(const char *url, char *err, size_t errlen);

/* Espera un mensaje de texto hasta timeout_ms.
 * 1 = mensaje en *msg (terminado en 0, liberar con bfree)
 * 0 = no llego nada en ese tiempo
 * -1 = conexion cerrada o error (cerrar con alt_ws_close) */
int alt_ws_recv(alt_ws_t *ws, char **msg, int timeout_ms);

bool alt_ws_send_text(alt_ws_t *ws, const char *text);

/* Corta una espera en alt_ws_recv desde otro hilo (la hace devolver -1). */
void alt_ws_abort(alt_ws_t *ws);

void alt_ws_close(alt_ws_t *ws);
