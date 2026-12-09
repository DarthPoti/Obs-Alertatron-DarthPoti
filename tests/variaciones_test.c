/* Alertatron by DarthPoti - prueba de las variaciones (como StreamElements)
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <obs-module.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../src/config.h"

const char *obs_module_text(const char *k) { return k; }
MODULE_EXPORT obs_module_t *obs_current_module(void) { return NULL; }

static int fails;
static const char *pick(enum alt_kind k, int64_t amount, int tier, int months)
{
	static struct alt_look l;
	struct alt_event ev = {0};
	ev.platform = ALT_TWITCH;
	ev.kind = k;
	ev.amount = amount;
	ev.tier = tier;
	ev.months = months;
	if (!alt_config_resolve(&ev, &l))
		return "(oculta)";
	return l.title;
}
#define CHECK(got, want) do { const char *g = (got); if (strcmp(g, want)) { printf("FALLO %s:%d: %s != %s\n", __FILE__, __LINE__, g, want); fails++; } } while (0)

static void var(struct alt_alert_cfg *c, int i, int cond, int64_t v, const char *title)
{
	c->var[i].used = true;
	c->var[i].cond = cond;
	c->var[i].value = v;
	c->var[i].look = c->look;
	snprintf(c->var[i].look.title, sizeof(c->var[i].look.title), "%s", title);
}

int main(void)
{
	srand(1);
	struct alt_alert_cfg c;
	memset(&c, 0, sizeof(c));
	c.enabled = true;
	strcpy(c.look.title, "base");
	var(&c, 0, ALT_VC_MIN_AMOUNT, 100, "min100");
	var(&c, 1, ALT_VC_MIN_AMOUNT, 1000, "min1000");
	var(&c, 2, ALT_VC_EXACT, 500, "exacta500");
	alt_config_set(ALT_TWITCH, ALT_BITS, &c);
	CHECK(pick(ALT_BITS, 50, 0, 0), "base");
	CHECK(pick(ALT_BITS, 100, 0, 0), "min100");
	CHECK(pick(ALT_BITS, 999, 0, 0), "min100");
	CHECK(pick(ALT_BITS, 5000, 0, 0), "min1000");
	CHECK(pick(ALT_BITS, 500, 0, 0), "exacta500");

	/* subs: nivel */
	memset(&c, 0, sizeof(c));
	c.enabled = true;
	strcpy(c.look.title, "base");
	var(&c, 0, ALT_VC_TIER, 3, "nivel3");
	var(&c, 1, ALT_VC_MIN_AMOUNT, 1, "no-aplica"); /* sub no tiene cantidad */
	alt_config_set(ALT_TWITCH, ALT_SUB, &c);
	CHECK(pick(ALT_SUB, 0, 1, 0), "base");
	CHECK(pick(ALT_SUB, 0, 3, 0), "nivel3");
	/* Prime */
	var(&c, 2, ALT_VC_TIER, ALT_TIER_PRIME, "prime");
	alt_config_set(ALT_TWITCH, ALT_SUB, &c);
	CHECK(pick(ALT_SUB, 0, ALT_TIER_PRIME, 0), "prime");
	CHECK(pick(ALT_SUB, 0, 1, 0), "base");

	/* resub: meses y nivel (nivel gana) */
	memset(&c, 0, sizeof(c));
	c.enabled = true;
	strcpy(c.look.title, "base");
	var(&c, 0, ALT_VC_MONTHS, 6, "6meses");
	var(&c, 1, ALT_VC_MONTHS, 24, "24meses");
	var(&c, 2, ALT_VC_TIER, 3, "nivel3");
	alt_config_set(ALT_TWITCH, ALT_RESUB, &c);
	CHECK(pick(ALT_RESUB, 0, 1, 3), "base");
	CHECK(pick(ALT_RESUB, 0, 1, 12), "6meses");
	CHECK(pick(ALT_RESUB, 0, 1, 30), "24meses");
	CHECK(pick(ALT_RESUB, 0, 3, 30), "nivel3");

	/* follow: al azar 25 % */
	memset(&c, 0, sizeof(c));
	c.enabled = true;
	strcpy(c.look.title, "base");
	var(&c, 0, ALT_VC_RANDOM, 25, "azar");
	alt_config_set(ALT_TWITCH, ALT_FOLLOW, &c);
	int hits = 0;
	for (int i = 0; i < 10000; i++)
		hits += !strcmp(pick(ALT_FOLLOW, 0, 0, 0), "azar");
	printf("al azar 25%%: %d de 10000\n", hits);
	if (hits < 2200 || hits > 2800)
		fails++;
	/* el azar no gana a una condicion que se cumple */
	memset(&c, 0, sizeof(c));
	c.enabled = true;
	strcpy(c.look.title, "base");
	var(&c, 0, ALT_VC_RANDOM, 100, "azar");
	var(&c, 1, ALT_VC_MIN_AMOUNT, 10, "min10");
	alt_config_set(ALT_TWITCH, ALT_RAID, &c);
	CHECK(pick(ALT_RAID, 20, 0, 0), "min10");
	CHECK(pick(ALT_RAID, 5, 0, 0), "azar");

	printf(fails ? "%d FALLOS\n" : "variaciones: todo OK\n", fails);
	return fails != 0;
}
