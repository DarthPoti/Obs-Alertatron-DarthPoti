/* Alertatron by DarthPoti - prueba del cliente WebSocket
 * Uso: ws_test [url] [segundos]  (por defecto el EventSub real de Twitch) */
#include <stdio.h>
#include <stdlib.h>
#include <curl/curl.h>
#include <util/bmem.h>
#include "../src/ws.h"

int main(int argc, char **argv)
{
	const char *url = argc > 1 ? argv[1] : "wss://eventsub.wss.twitch.tv/ws?keepalive_timeout_seconds=10";
	int secs = argc > 2 ? atoi(argv[2]) : 25;
	curl_global_init(CURL_GLOBAL_DEFAULT);
	char err[256] = "";
	alt_ws_t *ws = alt_ws_connect(url, err, sizeof(err));
	if (!ws) {
		printf("FALLO conectar: %s\n", err);
		return 1;
	}
	printf("conectado a %s\n", url);
	int n = 0;
	for (int t = 0; t < secs; t++) {
		char *m = NULL;
		int r = alt_ws_recv(ws, &m, 1000);
		if (r < 0) {
			printf("cerrado\n");
			break;
		}
		if (r == 1) {
			printf("MSG %d: %.300s\n", ++n, m);
			bfree(m);
		}
	}
	alt_ws_close(ws);
	printf("mensajes: %d\n", n);
	return n > 0 ? 0 : 2;
}
