/*
 * Alertatron by DarthPoti - alertas nativas multiplataforma para OBS
 * (gama Tron).
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <obs-module.h>
#include <stdlib.h>
#include <obs-frontend-api.h>
#include <util/platform.h>
#include "alerts.h"
#include "eventsub.h"
#include "version.h"
#include "config.h"
#include "twitch.h"
#include "plat.h"
#include "qtbridge.h"
#include "guide.h"
#include "updater.h"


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

static void open_panel(void *data)
{
	(void)data;
	if (!alt_qt_panel_show())
		blog(LOG_WARNING, "[Alertatron] el panel no esta disponible (falta la parte Qt)");
}

static void test_open(enum obs_frontend_event ev, void *data)
{
	if (ev == OBS_FRONTEND_EVENT_FINISHED_LOADING)
		open_panel(data);
}

/* La ventana del panel se abre sola la primera vez (la guia sale encima).
 * El panel acoplable queda oculto: se activa en Paneles › Alertatron. */
static void first_open(enum obs_frontend_event ev, void *data)
{
	if (ev != OBS_FRONTEND_EVENT_FINISHED_LOADING)
		return;
	char *p = obs_module_config_path("estado.json");
	if (!p)
		return;
	obs_data_t *st = obs_data_create_from_json_file_safe(p, "bak");
	if (!st)
		st = obs_data_create();
	if (!obs_data_get_bool(st, "panel_abierto")) {
		obs_data_set_bool(st, "panel_abierto", true);
		char *dir = obs_module_config_path("");
		if (dir) {
			os_mkdirs(dir);
			bfree(dir);
		}
		obs_data_save_json_safe(st, p, "tmp", "bak");
		open_panel(data);
	}
	obs_data_release(st);
	bfree(p);
}

bool obs_module_load(void)
{
	alt_pin_module();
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
	alt_plats_init();
	alt_menu_add(obs_module_text("Menu.Panel"), obs_module_text("Menu.PanelPlano"), -1, open_panel, NULL);
	alt_qt_dock_add();
	if (!getenv("ALERTATRON_ABRIR_PANEL"))
		obs_frontend_add_event_callback(first_open, NULL);
	alertatron_guide_init();
	alertatron_updater_init();
	/* pruebas automaticas: abre el panel al arrancar */
	if (getenv("ALERTATRON_ABRIR_PANEL"))
		obs_frontend_add_event_callback(test_open, NULL);
}

void obs_module_unload(void)
{
	obs_frontend_remove_event_callback(first_open, NULL);
	alertatron_guide_shutdown();
	alt_menu_shutdown();
	alertatron_updater_shutdown();
	alt_twitch_shutdown();
	alt_eventsub_stop(-1);
	alt_plats_shutdown();
	alt_alerts_shutdown();
}
