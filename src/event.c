/* Alertatron by DarthPoti - nombres de eventos
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include "event.h"

const char *alt_kind_name(enum alt_kind k)
{
	static const char *n[ALT_KIND_COUNT] = {"follow", "sub", "resub", "subgift", "bits",
						"raid", "redemption", "hypetrain", "charity", "shoutout",
						"powerup", "autoreward", "hypetrainend", "pollbegin",
						"pollend", "predictionbegin", "predictionend", "goalend",
						"adbreak", "kicks", "superchat", "supersticker", "member",
						"membermilestone", "membergift", "gift", "share", "like",
						"join", "treasure", "streamon"};
	return k < ALT_KIND_COUNT ? n[k] : "?";
}

const char *alt_platform_name(enum alt_platform p)
{
	static const char *n[] = {"Twitch", "Kick", "YouTube", "TikTok"};
	return n[p];
}
