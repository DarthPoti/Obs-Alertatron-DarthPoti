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
#include "version.h"
#include "config.h"
#include "twitch.h"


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
	alt_config_load();
	obs_register_source(&alertatron_source_info);
	blog(LOG_INFO, "[Alertatron] by DarthPoti, version %s cargado", ALERTATRON_VERSION);
	return true;
}

/* Pasa a Twitch las casillas guardadas */
void alt_apply_enabled(void)
{
	bool en[ALT_KIND_COUNT];
	for (int k = 0; k < ALT_KIND_COUNT; k++) {
		struct alt_alert_cfg c;
		alt_config_get(ALT_TWITCH, (enum alt_kind)k, &c);
		en[k] = c.enabled;
	}
	alt_twitch_set_enabled(en);
}

void obs_module_post_load(void)
{
	alt_twitch_init();
	alt_apply_enabled();
}

void obs_module_unload(void)
{
	alt_twitch_shutdown();
	alt_eventsub_stop();
	alt_alerts_shutdown();
}
