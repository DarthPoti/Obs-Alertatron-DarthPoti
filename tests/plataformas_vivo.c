/* Alertatron by DarthPoti - prueba en vivo de los hilos de Kick, TikTok y YouTube
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Kick: rele local (wrangler dev + rele/test/kick-falso.mjs) con
 *   ALERTATRON_KICK_RELE=ws://127.0.0.1:8787/kick/ws
 * TikTok: TikFinity falso (tests/tikfinity_falso.mjs) en 127.0.0.1:21213
 * YouTube: un canal real en directo (argv[1], p. ej. @LofiGirl)
 * Uso: plataformas_vivo <canal-youtube> <segundos> */
#include <obs-module.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <util/platform.h>
#include "../src/plat.h"
#include "../src/alerts.h"
#include "../src/config.h"

const char *obs_module_text(const char *k) { return k; }
MODULE_EXPORT obs_module_t *obs_current_module(void) { return NULL; }
char *obs_module_get_config_path(obs_module_t *m, const char *f)
{
	char *p = bmalloc(512);
	snprintf(p, 512, "/tmp/alertatron-prueba/%s", f);
	return p;
}

int main(int argc, char **argv)
{
	int secs = argc > 2 ? atoi(argv[2]) : 20;
	os_mkdirs("/tmp/alertatron-prueba");
	base_set_log_handler(NULL, NULL);
	alt_alerts_init();
	alt_config_load();
	alt_plats_init();
	alt_plat_set(ALT_KICK, 0, ALT_PF_CHANNEL, "https://kick.com/DarthPoti");
	alt_plat_connect(ALT_KICK, 0);
	alt_plat_set(ALT_TIKTOK, 0, ALT_PF_CHANNEL, "");
	alt_plat_connect(ALT_TIKTOK, 0);
	if (argc > 1 && *argv[1]) {
		alt_plat_set(ALT_YOUTUBE, 0, ALT_PF_CHANNEL, argv[1]);
		alt_plat_connect(ALT_YOUTUBE, 0);
	}
	for (int t = 0; t < secs; t++) {
		os_sleep_ms(1000);
		if (t % 5 == 4)
			for (int p = 1; p < 4; p++) {
				char s[512];
				alt_plat_status((enum alt_platform)p, 0, s, sizeof(s));
				printf("[%2ds] %-7s %s %s\n", t + 1, alt_platform_name((enum alt_platform)p),
				       alt_plat_connected((enum alt_platform)p, 0) ? "CONECTADO" : "-", s);
			}
	}
	printf("Historial (%zu):\n", alt_history_count());
	for (size_t i = 0; i < alt_history_count(); i++) {
		struct alt_event ev;
		alt_history_get(i, &ev);
		printf("  %s %-14s %-12s %lld %s %s\n", alt_platform_name(ev.platform), alt_kind_name(ev.kind), ev.user,
		       (long long)ev.amount, ev.detail, ev.message);
	}
	alt_plats_shutdown();
	os_sleep_ms(300);
	return 0;
}
