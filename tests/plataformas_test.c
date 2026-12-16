/* Alertatron by DarthPoti - prueba de Kick, TikTok y YouTube: de cada mensaje
 * real (formato del rele, de TikFinity y del chat de YouTube) a alerta.
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * gcc -I/usr/include/obs tests/plataformas_test.c src/{kick,tiktok,youtube,plat,config,alerts,event,http,ws}.c -lobs -lcurl -lpthread -lm -o /tmp/pt && /tmp/pt */
#include <obs-module.h>
#include <stdio.h>
#include <string.h>
#include "../src/plat.h"

const char *obs_module_text(const char *k) { return k; }
MODULE_EXPORT obs_module_t *obs_current_module(void) { return NULL; }
bool alt_youtube_item(obs_data_t *item, struct alt_event *ev);

static int fails;
#define OK(c) do { if (!(c)) { printf("FALLO %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static void yt(const char *json, struct alt_event *ev, bool want)
{
	obs_data_t *d = obs_data_create_from_json(json);
	bool got = d && alt_youtube_item(d, ev);
	obs_data_release(d);
	OK(got == want);
}

int main(void)
{
	struct alt_event ev;
	/* ---- Kick (lo que reenvia el rele) ---- */
	OK(alt_kick_parse("{\"t\":\"ev\",\"tipo\":\"channel.followed\",\"id\":\"m1\",\"datos\":{\"broadcaster\":{\"user_id\":1},\"follower\":{\"username\":\"pepito\",\"is_anonymous\":false}}}", &ev));
	OK(ev.kind == ALT_FOLLOW && !strcmp(ev.user, "pepito") && !strcmp(ev.id, "m1"));
	OK(alt_kick_parse("{\"t\":\"ev\",\"tipo\":\"channel.subscription.renewal\",\"id\":\"m2\",\"datos\":{\"subscriber\":{\"username\":\"ana\"},\"duration\":7}}", &ev));
	OK(ev.kind == ALT_RESUB && ev.months == 7 && !strcmp(ev.user, "ana"));
	OK(alt_kick_parse("{\"t\":\"ev\",\"tipo\":\"channel.subscription.gifts\",\"id\":\"m3\",\"datos\":{\"gifter\":{\"is_anonymous\":true,\"username\":null},\"giftees\":[{\"username\":\"a\"},{\"username\":\"b\"},{\"username\":\"c\"}]}}", &ev));
	OK(ev.kind == ALT_SUB_GIFT && ev.amount == 3 && ev.user[0] == 0);
	OK(alt_kick_parse("{\"t\":\"ev\",\"tipo\":\"kicks.gifted\",\"id\":\"m4\",\"datos\":{\"sender\":{\"username\":\"rico\"},\"gift\":{\"amount\":500,\"name\":\"Rage Quit\",\"message\":\"w\"}}}", &ev));
	OK(ev.kind == ALT_KICKS && ev.amount == 500 && !strcmp(ev.detail, "Rage Quit") && !strcmp(ev.message, "w"));
	OK(alt_kick_parse("{\"t\":\"ev\",\"tipo\":\"channel.reward.redemption.updated\",\"id\":\"m5\",\"datos\":{\"id\":\"R1\",\"status\":\"pending\",\"user_input\":\"hola\",\"reward\":{\"title\":\"Hidratate\",\"cost\":1000},\"redeemer\":{\"username\":\"luis\"}}}", &ev));
	OK(ev.kind == ALT_REDEMPTION && ev.amount == 1000 && !strcmp(ev.id, "canje:R1") && !strcmp(ev.detail, "Hidratate"));
	OK(!alt_kick_parse("{\"t\":\"ev\",\"tipo\":\"channel.reward.redemption.updated\",\"id\":\"m6\",\"datos\":{\"id\":\"R2\",\"status\":\"rejected\"}}", &ev));
	OK(!alt_kick_parse("{\"t\":\"ev\",\"tipo\":\"livestream.status.updated\",\"id\":\"m7\",\"datos\":{\"is_live\":false}}", &ev));
	OK(!alt_kick_parse("{\"t\":\"ok\"}", &ev));

	/* ---- TikTok (TikFinity, formato plano y anidado) ---- */
	OK(!alt_tiktok_parse("{\"event\":\"gift\",\"data\":{\"uniqueId\":\"u1\",\"nickname\":\"Uno\",\"giftType\":1,\"repeatEnd\":false,\"repeatCount\":3,\"diamondCount\":1,\"giftName\":\"Rose\",\"msgId\":\"g1\"}}", &ev));
	OK(alt_tiktok_parse("{\"event\":\"gift\",\"data\":{\"uniqueId\":\"u1\",\"nickname\":\"Uno\",\"giftType\":1,\"repeatEnd\":true,\"repeatCount\":5,\"diamondCount\":1,\"giftName\":\"Rose\",\"msgId\":\"g2\"}}", &ev));
	OK(ev.kind == ALT_GIFT && ev.amount == 5 && ev.count == 5 && !strcmp(ev.user, "Uno") && !strcmp(ev.detail, "Rose x5"));
	OK(alt_tiktok_parse("{\"event\":\"gift\",\"data\":{\"user\":{\"uniqueId\":\"u2\",\"nickname\":\"Dos\"},\"giftDetails\":{\"giftName\":\"Universe\",\"diamondCount\":34999,\"giftType\":2},\"repeatCount\":1}}", &ev));
	OK(ev.kind == ALT_GIFT && ev.amount == 34999 && !strcmp(ev.user, "Dos") && !strcmp(ev.detail, "Universe"));
	OK(alt_tiktok_parse("{\"event\":\"follow\",\"data\":{\"uniqueId\":\"u3\",\"nickname\":\"Tres\"}}", &ev) && ev.kind == ALT_FOLLOW);
	OK(alt_tiktok_parse("{\"event\":\"share\",\"data\":{\"uniqueId\":\"u3\"}}", &ev) && ev.kind == ALT_SHARE && !strcmp(ev.user, "u3"));
	OK(alt_tiktok_parse("{\"event\":\"subscribe\",\"data\":{\"uniqueId\":\"u4\",\"subMonth\":4}}", &ev) && ev.kind == ALT_SUB && ev.months == 4);
	OK(alt_tiktok_parse("{\"event\":\"like\",\"data\":{\"uniqueId\":\"u5\",\"likeCount\":15,\"totalLikeCount\":900}}", &ev) && ev.kind == ALT_LIKE && ev.amount == 15);
	OK(alt_tiktok_parse("{\"event\":\"member\",\"data\":{\"uniqueId\":\"u6\"}}", &ev) && ev.kind == ALT_JOIN);
	OK(!alt_tiktok_parse("{\"event\":\"chat\",\"data\":{\"uniqueId\":\"u7\",\"comment\":\"hola\"}}", &ev));
	OK(!alt_tiktok_parse("{\"event\":\"roomUser\",\"data\":{\"viewerCount\":3}}", &ev));

	/* ---- YouTube (chat publico) ---- */
	yt("{\"liveChatPaidMessageRenderer\":{\"id\":\"y1\",\"authorName\":{\"simpleText\":\"Marta\"},\"purchaseAmountText\":{\"simpleText\":\"5,00 €\"},\"message\":{\"runs\":[{\"text\":\"¡Grande!\"}]}}}", &ev, true);
	OK(ev.kind == ALT_SUPERCHAT && ev.amount == 5 && !strcmp(ev.user, "Marta") && !strcmp(ev.message, "¡Grande!") && !strcmp(ev.detail, "5,00 €"));
	yt("{\"liveChatPaidMessageRenderer\":{\"id\":\"y2\",\"authorName\":{\"simpleText\":\"Bob\"},\"purchaseAmountText\":{\"simpleText\":\"US$1,000.00\"}}}", &ev, true);
	OK(ev.amount == 1000);
	yt("{\"liveChatPaidStickerRenderer\":{\"id\":\"y3\",\"authorName\":{\"simpleText\":\"Eva\"},\"purchaseAmountText\":{\"simpleText\":\"¥500\"}}}", &ev, true);
	OK(ev.kind == ALT_SUPERSTICKER && ev.amount == 500);
	yt("{\"liveChatMembershipItemRenderer\":{\"id\":\"y4\",\"authorName\":{\"simpleText\":\"Leo\"},\"headerSubtext\":{\"runs\":[{\"text\":\"¡Te damos la bienvenida a \"},{\"text\":\"Escuadrón\"},{\"text\":\"!\"}]}}}", &ev, true);
	OK(ev.kind == ALT_MEMBER && !strcmp(ev.user, "Leo") && strstr(ev.detail, "Escuadrón"));
	yt("{\"liveChatMembershipItemRenderer\":{\"id\":\"y5\",\"authorName\":{\"simpleText\":\"Leo\"},\"headerPrimaryText\":{\"runs\":[{\"text\":\"Miembro desde hace \"},{\"text\":\"12\"},{\"text\":\" meses\"}]},\"message\":{\"runs\":[{\"text\":\"un año!\"}]}}}", &ev, true);
	OK(ev.kind == ALT_MEMBER_MILESTONE && ev.months == 12 && !strcmp(ev.message, "un año!"));
	yt("{\"liveChatSponsorshipsGiftPurchaseAnnouncementRenderer\":{\"id\":\"y6\",\"header\":{\"liveChatSponsorshipsHeaderRenderer\":{\"authorName\":{\"simpleText\":\"Generoso\"},\"primaryText\":{\"runs\":[{\"text\":\"Ha regalado \"},{\"text\":\"10\"},{\"text\":\" membresías\"}]}}}}}", &ev, true);
	OK(ev.kind == ALT_MEMBER_GIFT && ev.amount == 10 && !strcmp(ev.user, "Generoso"));
	yt("{\"giftMessageViewModel\":{\"id\":\"y7\",\"authorName\":{\"content\":\"Ana \"},\"text\":{\"content\":\"envió 50 joyas\"}}}", &ev, true);
	OK(ev.kind == ALT_GIFT && ev.amount == 50 && !strcmp(ev.user, "Ana"));
	yt("{\"liveChatTextMessageRenderer\":{\"id\":\"y8\",\"message\":{\"runs\":[{\"text\":\"hola\"}]}}}", &ev, false);

	printf(fails ? "%d FALLOS\n" : "Plataformas OK\n", fails);
	return fails ? 1 : 0;
}
