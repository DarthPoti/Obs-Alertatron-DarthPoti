/* Alertatron by DarthPoti - eventos de Twitch por EventSub (WebSocket)
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdbool.h>
#include "event.h"

typedef void (*alt_event_cb)(const struct alt_event *ev, void *data);

struct alt_eventsub_config {
	char client_id[64];
	char token[128];        /* token de usuario (device code) */
	char broadcaster_id[32];
	int account;            /* 0..ALT_MAX_ACCOUNTS-1 */
	char login[64];         /* nombre del canal (variable {cuenta}) */
	bool enabled[ALT_KIND_COUNT];
};

/* Arranca el hilo que mantiene la conexion (reconecta solo). */
void alt_eventsub_start(const struct alt_eventsub_config *cfg, alt_event_cb cb, void *data);
/* Para el hilo; nunca deja a OBS esperando mas de ~1 s. */
void alt_eventsub_stop(int account); /* -1 = todas */
bool alt_eventsub_connected(int account);
