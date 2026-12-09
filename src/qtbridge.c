/* Alertatron by DarthPoti - puente con la parte Qt (panel, guia y menu CodePoti)
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * En Windows la parte Qt va en alertatron-ui.dll (compilada con MSVC como el
 * Qt de OBS) y el plugin, compilado con MinGW, solo la llama en C. En macOS
 * y Linux va dentro del propio plugin. */
#if !defined(_WIN32) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE /* dladdr */
#endif
#include <obs-module.h>
#include <obs-frontend-api.h>
#include <util/platform.h>
#include "qtbridge.h"

struct qt_fns {
	ct_guide_qt_show_fn show;
	ct_codepoti_menu_add_fn menu_add;
	ct_codepoti_menu_check_fn menu_check;
	ct_codepoti_menu_remove_fn menu_remove;
	alt_panel_show_fn panel_show;
	alt_panel_close_fn panel_close;
	alt_dock_create_fn dock_create;
};

#ifdef _WIN32
#include <windows.h>
static const struct qt_fns *qt(void)
{
	static struct qt_fns f;
	static bool tried = false;
	if (tried)
		return &f;
	tried = true;
	char *rel = obs_module_file("alertatron-ui.dll");
	/* obs_module_file da una ruta relativa con '/': LoadLibraryEx con
	 * LOAD_WITH_ALTERED_SEARCH_PATH necesita una ruta absoluta con '\\' */
	char *path = rel ? os_get_abs_path_ptr(rel) : NULL;
	if (path) {
		for (char *c = path; *c; c++)
			if (*c == '/')
				*c = '\\';
		int n = MultiByteToWideChar(CP_UTF8, 0, path, -1, NULL, 0);
		wchar_t *w = bzalloc(sizeof(wchar_t) * (n > 0 ? n : 1));
		MultiByteToWideChar(CP_UTF8, 0, path, -1, w, n);
		HMODULE h = LoadLibraryExW(w, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
		DWORD err = h ? 0 : GetLastError();
		if (!h)
			h = LoadLibraryW(w);
		bfree(w);
		if (h) {
			f.show = (ct_guide_qt_show_fn)(void *)GetProcAddress(h, "ct_guide_qt_show");
			f.menu_add = (ct_codepoti_menu_add_fn)(void *)GetProcAddress(h, "ct_codepoti_menu_add");
			f.menu_check = (ct_codepoti_menu_check_fn)(void *)GetProcAddress(h, "ct_codepoti_menu_check");
			f.menu_remove = (ct_codepoti_menu_remove_fn)(void *)GetProcAddress(h, "ct_codepoti_menu_remove");
			f.panel_show = (alt_panel_show_fn)(void *)GetProcAddress(h, "alt_panel_show");
			f.panel_close = (alt_panel_close_fn)(void *)GetProcAddress(h, "alt_panel_close");
			f.dock_create = (alt_dock_create_fn)(void *)GetProcAddress(h, "alt_dock_create");
		}
		if (!f.show)
			blog(LOG_WARNING, "[Alertatron] no se pudo cargar la parte Qt (%s, error %lu/%lu)", path,
			     (unsigned long)err, (unsigned long)GetLastError());
	}
	bfree(path);
	bfree(rel);
	return &f;
}
#elif defined(CT_NO_QT)
static const struct qt_fns *qt(void)
{
	static const struct qt_fns f = {NULL, NULL, NULL, NULL, NULL, NULL, NULL};
	return &f;
}
#else
static const struct qt_fns *qt(void)
{
	static const struct qt_fns f = {ct_guide_qt_show, ct_codepoti_menu_add, ct_codepoti_menu_check,
					ct_codepoti_menu_remove, alt_panel_show, alt_panel_close, alt_dock_create};
	return &f;
}
#endif

ct_guide_qt_show_fn alt_qt_guide_fn(void)
{
	return qt()->show;
}

const struct alt_core_api *alt_core_api_get(void);

bool alt_qt_panel_show(void)
{
	const struct qt_fns *f = qt();
	if (!f->panel_show || !obs_frontend_get_main_window())
		return false;
	return f->panel_show(ALT_UI_ABI, obs_frontend_get_main_window(), alt_core_api_get()) != 0;
}

static bool dock_added = false;

/* Paneles › Alertatron (acoplable junto a Escenas, Fuentes...) */
void alt_qt_dock_add(void)
{
	const struct qt_fns *f = qt();
	/* sin ventana de OBS (pruebas sin interfaz) no hay QApplication */
	if (dock_added || !f->dock_create || !obs_frontend_get_main_window())
		return;
	void *w = f->dock_create(ALT_UI_ABI, alt_core_api_get());
	if (w && obs_frontend_add_dock_by_id("alertatron-dock", obs_module_text("Dock.Titulo"), w))
		dock_added = true;
}

static bool exit_hooked = false;

static void on_exit_event(enum obs_frontend_event ev, void *data)
{
	(void)data;
	if (ev != OBS_FRONTEND_EVENT_EXIT)
		return;
	const struct qt_fns *f = qt();
	void *mw = obs_frontend_get_main_window();
	if (f->panel_close)
		f->panel_close();
	if (f->menu_remove && mw)
		f->menu_remove(CT_GUIDE_ABI, mw, "Alertatron");
}

void alt_menu_shutdown(void)
{
	if (exit_hooked) {
		obs_frontend_remove_event_callback(on_exit_event, NULL);
		exit_hooked = false;
	}
}

void *alt_menu_add(const char *text, const char *flat, int checked, void (*cb)(void *), void *data)
{
	const struct qt_fns *f = qt();
	void *mw = obs_frontend_get_main_window();
	if (!exit_hooked) {
		obs_frontend_add_event_callback(on_exit_event, NULL);
		exit_hooked = true;
	}
	if (f->menu_add && mw) {
		void *item = f->menu_add(CT_GUIDE_ABI, mw, "alertatron", "Alertatron", text, checked, cb, data);
		if (item)
			return item;
	}
	obs_frontend_add_tools_menu_item(flat, cb, data);
	return NULL;
}

void alt_menu_check(void *item, bool checked)
{
	const struct qt_fns *f = qt();
	if (item && f->menu_check)
		f->menu_check(item, checked ? 1 : 0);
}

#ifdef _WIN32
void alt_pin_module(void)
{
	HMODULE h = NULL;
	if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
				(LPCWSTR)(void *)alt_pin_module, &h))
		blog(LOG_WARNING, "[Alertatron] no se pudo fijar el modulo en memoria");
}
#else
#include <dlfcn.h>
void alt_pin_module(void)
{
	Dl_info info;
	if (dladdr((void *)alt_pin_module, &info) && info.dli_fname) {
		void *h = dlopen(info.dli_fname, RTLD_NOW | RTLD_NOLOAD | RTLD_NODELETE);
		if (!h)
			blog(LOG_WARNING, "[Alertatron] no se pudo fijar el modulo en memoria");
	}
}
#endif
