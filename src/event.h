/* Alertatron by DarthPoti - evento de alerta comun a todas las plataformas
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdint.h>
#include <stdbool.h>

enum alt_platform { ALT_TWITCH, ALT_KICK, ALT_YOUTUBE, ALT_TIKTOK };

/* Tipos de evento (se ampliaran con todos los de cada plataforma) */
enum alt_kind {
	ALT_FOLLOW,
	ALT_SUB,
	ALT_RESUB,
	ALT_SUB_GIFT,
	ALT_BITS,
	ALT_RAID,
	ALT_REDEMPTION,
	ALT_HYPE_TRAIN,
	ALT_CHARITY,
	ALT_SHOUTOUT,
	ALT_KIND_COUNT
};

struct alt_event {
	enum alt_platform platform;
	enum alt_kind kind;
	char id[80];        /* id del mensaje: para no repetir tras reconectar */
	char user[64];      /* quien lo hace ("" si es anonimo) */
	char detail[128];   /* recompensa, nivel, moneda... */
	char message[512];  /* mensaje del usuario, si lo hay */
	int64_t amount;     /* bits, espectadores, subs regaladas, centimos... */
	int months;         /* meses acumulados (resub) */
	int tier;           /* 1, 2, 3 (subs) */
	bool replay;        /* repetida desde el historial: no cuenta en metas */
	uint64_t time_ns;
};

const char *alt_kind_name(enum alt_kind k);
const char *alt_platform_name(enum alt_platform p);
