/* Alertatron by DarthPoti - interfaz en C entre el nucleo y el panel Qt
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * El panel (Qt, C++) solo habla con el nucleo por esta tabla de funciones.
 * En Windows el panel va en alertatron-ui.dll (MSVC, como el Qt de OBS) y el
 * nucleo es MinGW: nunca se pasan objetos ni memoria entre los dos, solo
 * tipos simples y textos copiados en buferes del que llama. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ALT_UI_ABI 4

/* ABI 4: varias cuentas por plataforma. Las funciones account_* y plat_*
 * reciben un "hueco" = plataforma + 4 * cuenta (cuenta 0..3). */
#define ALT_UI_SLOT(platform, account) ((platform) + 4 * (account))
#define ALT_MAX_CUENTAS 4

struct alt_history_row {
	int platform, kind;
	char when[16];      /* "21:04:33" */
	char user[64];
	char summary[256];  /* "500 bits · mensaje..." */
	int account;        /* ABI 4: cuenta 0..3 de esa plataforma */
	char channel[64];   /* canal que recibio el evento */
};

struct alt_core_api {
	int abi;
	/* eventos y ajustes */
	bool (*kind_supported)(int platform, int kind);
	void (*kind_label)(int kind, char *out, size_t n);
	void (*get_cfg)(int platform, int kind, struct alt_alert_cfg *out);
	void (*set_cfg)(int platform, int kind, const struct alt_alert_cfg *in); /* guarda y aplica */
	/* copia un archivo propio a la carpeta de Alertatron; out = ruta nueva */
	bool (*import_file)(const char *src, char *out, size_t n);
	void (*default_sound)(int kind, char *out, size_t n); /* ruta absoluta */
	/* plantillas disponibles: id y nombre visible; false si i se pasa */
	bool (*template_at)(int i, char *id, size_t idn, char *name, size_t namen);
	/* probar en OBS con datos de ejemplo; variation 0 = diseno base,
	 * 1..N = esa variacion (con datos que cumplen su condicion) */
	void (*test_alert)(int platform, int kind, int variation);
	/* cola */
	void (*skip)(void);
	void (*set_paused)(bool paused);
	bool (*paused)(void);
	int (*queued)(void);
	/* historial (0 = el mas nuevo) */
	int (*history_count)(void);
	bool (*history_row)(int i, struct alt_history_row *out);
	void (*history_replay)(int i);
	void (*history_clear)(void);
	/* cuentas (0 = Twitch, 1 = Kick, 2 = YouTube, 3 = TikTok) */
	bool (*account_status)(int platform, char *out, size_t n); /* true = aviso */
	bool (*account_connected)(int platform);
	void (*account_login)(int platform);
	void (*account_logout)(int platform);
	/* fuente "Alertatron · Alertas" */
	int (*source_count)(void);            /* cuantas hay en las escenas */
	bool (*add_source_to_current_scene)(void);
	/* textos traducidos del plugin */
	const char *(*text)(const char *key);
	/* variaciones: que condiciones admite cada evento */
	bool (*var_cond_supported)(int kind, int cond);
	/* primera vez: crea la fuente en la escena actual; true = creada */
	bool (*auto_source)(char *scene_name, size_t n);
	/* true solo la primera vez que se crea el panel acoplable */
	bool (*dock_first_time)(void);
	/* personajes animados: id y nombre visible; false si i se pasa */
	bool (*character_at)(int i, char *id, size_t idn, char *name, size_t namen);
	/* ruta absoluta de un archivo de data/ del plugin */
	bool (*data_path)(const char *rel, char *out, size_t n);
	/* ABI 3: Kick, YouTube y TikTok */
	void (*kind_label_on)(int platform, int kind, char *out, size_t n);
	/* campo 0 = canal (Kick/YouTube) o direccion de TikFinity; 1 = clave de Google */
	void (*plat_get)(int platform, int field, char *out, size_t n);
	void (*plat_set)(int platform, int field, const char *value);
	bool (*account_active)(int platform); /* conectada por el usuario (aunque espere) */
	/* ABI 4: nombre visible de la cuenta del hueco ("" si no hay) */
	void (*account_name)(int slot, char *out, size_t n);
};

#if defined(_WIN32) && defined(CT_GUIDE_DLL)
#define ALT_UI_API __declspec(dllexport)
#else
#define ALT_UI_API
#endif

/* Abre (o trae al frente) el panel. parent = ventana principal de OBS. */
ALT_UI_API int alt_panel_show(int abi, void *parent, const struct alt_core_api *api);
typedef int (*alt_panel_show_fn)(int abi, void *parent, const struct alt_core_api *api);
/* Panel compacto para acoplar en OBS (obs_frontend_add_dock_by_id). Devuelve
 * un QWidget* que pasa a ser de OBS. */
ALT_UI_API void *alt_dock_create(int abi, const struct alt_core_api *api);
typedef void *(*alt_dock_create_fn)(int abi, const struct alt_core_api *api);
/* Al cerrar OBS */
ALT_UI_API void alt_panel_close(void);
typedef void (*alt_panel_close_fn)(void);

#ifdef __cplusplus
}
#endif
