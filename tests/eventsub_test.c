/* Alertatron by DarthPoti - prueba de EventSub contra tests/eventsub_falso.py */
#include <stdio.h>
#include <stdlib.h>
#include <curl/curl.h>
#include <util/platform.h>
#include "../src/eventsub.h"

static int count;
static void on_ev(const struct alt_event *ev, void *d)
{
	count++;
	printf("EVENTO %s %s user='%s' amount=%lld months=%d tier=%d msg='%s' detail='%s'\n",
	       alt_platform_name(ev->platform), alt_kind_name(ev->kind), ev->user, (long long)ev->amount,
	       ev->months, ev->tier, ev->message, ev->detail);
	fflush(stdout);
}

int main(int argc, char **argv)
{
	curl_global_init(CURL_GLOBAL_DEFAULT);
	struct alt_eventsub_config cfg = {0};
	snprintf(cfg.client_id, sizeof(cfg.client_id), "prueba");
	snprintf(cfg.token, sizeof(cfg.token), "token");
	snprintf(cfg.broadcaster_id, sizeof(cfg.broadcaster_id), "123");
	for (int i = 0; i < ALT_KIND_COUNT; i++)
		cfg.enabled[i] = true;
	alt_eventsub_start(&cfg, on_ev, NULL);
	int secs = argc > 1 ? atoi(argv[1]) : 22;
	os_sleep_ms(secs * 1000);
	uint64_t t0 = os_gettime_ns();
	alt_eventsub_stop(-1);
	printf("parar tardo %.1f ms\n", (os_gettime_ns() - t0) / 1e6);
	os_sleep_ms(1500);
	printf("eventos: %d\n", count);
	return 0;
}
