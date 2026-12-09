/*
 * Alertatron by DarthPoti - alertas nativas multiplataforma para OBS
 * (gama Tron). Fase 0: prueba de concepto.
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <obs-module.h>
#include <curl/curl.h>
#include "alerts.h"
#include "eventsub.h"

#ifndef ALERTATRON_VERSION
#define ALERTATRON_VERSION "0.0.0-fase0"
#endif

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("alertatron", "es-ES")
OBS_MODULE_AUTHOR("DarthPoti")

extern struct obs_source_info alertatron_source_info;

const char *obs_module_name(void)
{
	return "Alertatron";
}

const char *obs_module_description(void)
{
	return "Alertatron by DarthPoti: alertas nativas de Twitch, Kick, YouTube y TikTok";
}

bool obs_module_load(void)
{
	alt_alerts_init();
	obs_register_source(&alertatron_source_info);
	blog(LOG_INFO, "[Alertatron] by DarthPoti, version %s cargado", ALERTATRON_VERSION);
	return true;
}

void obs_module_unload(void)
{
	alt_eventsub_stop();
	alt_alerts_shutdown();
}
