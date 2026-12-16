/* Alertatron by DarthPoti - evento de alerta comun a todas las plataformas
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdint.h>
#include <stdbool.h>

#define ALT_TIER_PRIME 4
#define ALT_MAX_ACCOUNTS 4 /* cuentas por plataforma */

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
	ALT_POWERUP,        /* Twitch: power-ups con bits */
	ALT_AUTO_REWARD,    /* Twitch: recompensas automaticas de puntos */
	ALT_HYPE_TRAIN_END,
	ALT_POLL_BEGIN,
	ALT_POLL_END,
	ALT_PREDICTION_BEGIN,
	ALT_PREDICTION_END,
	ALT_GOAL_END,       /* meta conseguida */
	ALT_AD_BREAK,       /* empieza una pausa publicitaria */
	/* Kick, YouTube y TikTok (1.0.0) */
	ALT_KICKS,          /* Kick: kicks regalados (amount = kicks) */
	ALT_SUPERCHAT,      /* YouTube: Super Chat (amount = importe entero, detail = "5,00 EUR") */
	ALT_SUPERSTICKER,   /* YouTube: Super Sticker */
	ALT_MEMBER,         /* YouTube: miembro nuevo (detail = nivel) */
	ALT_MEMBER_MILESTONE, /* YouTube: hito de miembro (months) */
	ALT_MEMBER_GIFT,    /* YouTube: regala membresias (amount = cuantas) */
	ALT_GIFT,           /* TikTok/YouTube: regalo (amount = diamantes/joyas, detail = regalo) */
	ALT_SHARE,          /* TikTok: comparte el directo */
	ALT_LIKE,           /* TikTok: me gusta (amount = cuantos en esa tanda) */
	ALT_JOIN,           /* TikTok: entra al directo */
	ALT_TREASURE,       /* TikTok: cofre (amount = monedas) */
	ALT_STREAM_ON,      /* Kick: empieza el directo */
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
	int tier;           /* 1, 2, 3 (subs); ALT_TIER_PRIME = sub con Prime */
	int count;          /* TikTok: regalos de la racha (x5) */
	int account;        /* 0..ALT_MAX_ACCOUNTS-1: que cuenta de la plataforma */
	char channel[64];   /* canal de esa cuenta (variable {cuenta}) */
	int force_var;      /* pruebas: 1..N fuerza esa variacion; 0 = normal */
	bool replay;        /* repetida desde el historial: no cuenta en metas */
	uint64_t time_ns;
	char clock[16];     /* hora local al llegar, "21:04:33" */
};

const char *alt_kind_name(enum alt_kind k);
const char *alt_platform_name(enum alt_platform p);
