/* Alertatron by DarthPoti - puente con la parte Qt (panel, guia, menu CodePoti)
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdbool.h>
#include "guide-qt.h"
#include "ui-api.h"

ct_guide_qt_show_fn alt_qt_guide_fn(void);
/* Abre el panel de alertas (hilo de la interfaz). false si no hay Qt. */
bool alt_qt_panel_show(void);
/* Paneles › Alertatron (llamar una vez, hilo de la interfaz) */
void alt_qt_dock_add(void);
/* Herramientas › CodePoti › Alertatron › text (o Herramientas › flat si no hay Qt) */
void *alt_menu_add(const char *text, const char *flat, int checked, void (*cb)(void *), void *data);
void alt_menu_check(void *item, bool checked);
void alt_menu_shutdown(void);
void alt_pin_module(void);
