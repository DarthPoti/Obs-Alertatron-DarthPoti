/* Alertatron by DarthPoti - actualizador integrado
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdbool.h>
/* Compara versiones "1.2.3" (acepta "v" delante). <0, 0, >0 */
int alertatron_version_compare(const char *a, const char *b);
bool alertatron_is_prerelease(const char *v);
void alertatron_updater_init(void);
void alertatron_updater_shutdown(void);
