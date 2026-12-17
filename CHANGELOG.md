# Historial de cambios de Alertatron by DarthPoti

## 1.0.0 (2026-12)
Versión estable: las 4 plataformas en un solo panel.

- **Kick**: seguidores, suscripciones nuevas y renovadas, subs regaladas, kicks regalados, canjes de recompensas y aviso de directo. Solo hay que escribir el canal: no hace falta iniciar sesión. Kick entrega sus eventos por webhook, así que pasan por un servidor de Alertatron (alertatron.codepoti.com, Cloudflare) que comprueba la firma de Kick y los reenvía a tu OBS.
- **Varias cuentas**: hasta 4 cuentas por plataforma (Twitch, Kick, YouTube y TikTok), todas en la misma cola. Nueva variable `{cuenta}` con el canal que recibe la alerta; el historial muestra el canal.
- **YouTube (beta)**: Super Chats, Super Stickers, miembros nuevos, hitos de miembro, membresías regaladas y regalos (Joyas). Lee el chat público del directo, sin cupo ni inicio de sesión, y espera solo a que empieces. Opción avanzada: tu propia clave de Google para usar la API oficial. Los suscriptores nuevos no salen (YouTube no los muestra en el chat).
- **TikTok con TikFinity** (gratis, de otra empresa): regalos (al terminar la racha, con su valor en diamantes), seguidores, compartidos, suscripciones, cofres, y de forma opcional «me gusta» por tandas y entradas. Si TikFinity se cierra, solo paran las alertas de TikTok y se reconecta solo.
- Variaciones también en las nuevas alertas (por importe, kicks, diamantes, meses de miembro...).
- Historial, cola y panel acoplable comunes a las 4 plataformas; el panel acoplable muestra el estado de cada una.
- Guía actualizada con el paso «Conecta tus plataformas».
- Nueva plantilla prefabricada **Hex Oro (CodePoti)**: el escudo Hex en dorado con el icono CP de CodePoti; los textos salen en la paleta dorada.

## 1.0.0-beta.1 (2026-12-09)
Primera beta pública: funciona entero, faltan detalles por pulir antes de la 1.0.0.

- Primera versión: alertas nativas de Twitch en OBS, sin fuentes de navegador.
- Los 19 eventos de Twitch (seguidores, subs, resubs, subs regaladas, bits, raids, puntos, Hype Train, donaciones benéficas, shoutouts, power-ups, encuestas, predicciones, metas, anuncios...), cada uno con su casilla.
- Panel de alertas en ventana propia (Herramientas › CodePoti › Alertatron) con diseñador, vista previa y Probar.
- Variaciones como en StreamElements: cantidad mínima o exacta, al azar, nivel de sub (también Prime) y meses, cada una con su diseño.
- Panel compacto acoplable (Paneles › Alertatron, oculto de serie): cola, pausar, saltar e historial con Repetir.
- Alertas prefabricadas: 6 paneles gama Tron (Tron Escáner, Radar, Expediente, Señal, Escudo Hex, Objetivo) y 4 personajes animados (Comandante Poti, Voltio V-01, Rex-9, Chispa), para usarlas tal cual o como base.
- Las subs regaladas ya no lanzan una alerta por cada persona: sale solo la alerta de quien regala.
- Tus propias imágenes, GIF, vídeos con transparencia y sonidos.
- La fuente «Alertatron · Alertas» se crea sola en tu escena la primera vez.
