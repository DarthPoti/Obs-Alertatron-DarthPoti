# Alertatron by DarthPoti

Alertas nativas para OBS de **Twitch, Kick, YouTube y TikTok** en un solo panel, con animaciones
de la gama Tron y sin fuente de navegador. Gratis y de código abierto (GPL-3.0).

Autor: DarthPoti

> Estado: **fase 0 (prueba de concepto)**. Todavía no es un plugin para usar en directo.

## Qué hay en la fase 0

- `src/ws.c`: cliente WebSocket propio. En Windows usa WinHTTP; en Mac y Linux, libcurl en modo
  CONNECT_ONLY, porque el libcurl de esos sistemas no trae WebSocket.
- `src/eventsub.c`: eventos de Twitch por EventSub (suscripciones, duplicados, aviso de
  reconexión de Twitch, cortes y keepalive).
- `src/alerts.c` y `src/alert-source.c`: cola común y fuente «Alertatron · Alertas» que dibuja la
  alerta con el motor gráfico de OBS (animación de prueba «Tron Escáner»).

## Pruebas

```
python3 tests/eventsub_falso.py 24 &   # servidor EventSub falso (pip install websockets)
ALERTATRON_EVENTSUB_URL=ws://127.0.0.1:8765/ws ALERTATRON_HELIX_URL=http://127.0.0.1:8766 ./es_test 21
xvfb-run ./render_harness /usr/lib/x86_64-linux-gnu/obs-plugins alertatron.so data salida/
```

## Uso de IA

Alertatron se desarrolla con ayuda de inteligencia artificial (Claude, de Anthropic), bajo la
dirección y revisión de DarthPoti.
