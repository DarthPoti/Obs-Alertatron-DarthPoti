# Alertatron · Informe de la fase 0
Autor: DarthPoti · 2026-12-09

| Prueba | Resultado |
| --- | --- |
| WebSocket contra el EventSub real de Twitch (wss) | OK: saludo y keepalive recibidos (Linux, libcurl 8.5.0 sin WebSocket) |
| Suscripción a 10 tipos de evento tras el saludo | OK (servidor falso) |
| Eventos follow, bits, resub, raid, subs regaladas anónimas | OK, con datos correctos |
| Mensaje repetido tras reconexión | Se ignora |
| Aviso de reconexión de Twitch | Cambia de servidor sin volver a suscribirse |
| Corte brusco | Reconecta y vuelve a suscribirse |
| Sin keepalive | Reconecta a los keepalive + 5 s |
| Parar el plugin | 0,0 ms (el hilo no hace esperar a OBS) |
| Fuente «Alertatron · Alertas» en OBS 30 (Linux, Mesa por software) | Dibuja la animación; 0,33 ms de CPU por fotograma con alerta |

Pendiente para la fase 1: probar WinHTTP en Windows y libcurl en Mac (CI), sonido de la alerta,
inicio de sesión con device code, panel completo y medir frente a una fuente de navegador en
un OBS real con obs-browser (el OBS de Ubuntu no lo trae).
