<p align="center"><img src="assets/alertatron-social-1280x640.png" alt="Alertatron by DarthPoti" width="720"></p>

# Alertatron by DarthPoti

Alertas de **Twitch, Kick, YouTube y TikTok** **nativas** dentro de OBS: sin fuentes de navegador, sin webs externas y sin
packs de pago. Gratis y de código abierto (GPL-3.0-or-later), para Windows, macOS y Linux.

Autor: DarthPoti · [codepoti.com](https://codepoti.com)

> Estado: **1.0.0 estable**. YouTube va marcado como beta (lee el chat público del directo).

## Qué hace

- **Twitch**: los 19 eventos (seguidores, subs, resubs, subs regaladas, bits, raids, puntos del canal,
  Hype Train, donaciones benéficas, shoutouts, power-ups, encuestas, predicciones, metas, anuncios…),
  cada uno con su casilla para elegir cuáles se ven.
- **Kick**: seguidores, subs nuevas y renovadas, subs regaladas, kicks, canjes y aviso de directo.
- **YouTube** (beta): Super Chats, Super Stickers, miembros, hitos, membresías regaladas y regalos.
- **TikTok** a través de TikFinity: regalos, seguidores, compartidos, subs, cofres, «me gusta» y entradas.
- Panel de alertas en una ventana propia (Herramientas › CodePoti › Alertatron), con diseñador,
  vista previa y botón **Probar en OBS** (funciona sin estar en directo).
- **Variaciones** como en StreamElements: hasta 8 por alerta, cada una con su diseño, según cantidad
  mínima o exacta, al azar, nivel de sub (también Prime) o meses de resub.
- Panel acoplable opcional (Paneles › Alertatron): cola, pausar, saltar e historial con **Repetir**.
- **Alertas prefabricadas**: 6 paneles gama Tron, el panel Hex Oro de CodePoti y 4 personajes animados, para usarlas tal cual o
  como base de las tuyas.
- Tus propias imágenes, GIF, vídeos con transparencia y sonidos.
- La fuente «Alertatron · Alertas» se crea sola en tu escena la primera vez.
- Guía con imágenes al instalar y al actualizar, y aviso de versiones nuevas.

### Cómo se conecta cada plataforma

| Plataforma | Qué necesitas | Cómo llega la información |
|---|---|---|
| Twitch | Tu cuenta (botón **Conectar**, código en twitch.tv/activate) | API oficial (EventSub), directa a tu OBS |
| Kick | Solo el nombre de tu canal | API oficial por webhook → servidor de Alertatron (alertatron.codepoti.com) → tu OBS |
| YouTube (beta) | Tu canal (@nombre) | Chat público del directo, como la web de YouTube. Opcional: tu clave de Google (API oficial) |
| TikTok | La app de escritorio de TikFinity abierta | TikFinity (gratis, de otra empresa, no oficial) → tu OBS en local |

**Avisos:** TikFinity no es nuestro ni oficial de TikTok: si se cierra o falla, solo dejan de salir
las alertas de TikTok. En YouTube los suscriptores nuevos no salen porque YouTube no los muestra en
el chat. Kick no tiene raids ni Hype Train. El servidor de Kick solo reenvía los eventos públicos de
tu canal y no guarda nada.

**Varias cuentas:** cada pestaña admite hasta 4 cuentas (desplegable «Cuenta 1…4»). Las alertas de
todas salen en la misma cola y con el mismo diseño; la variable `{cuenta}` pone el canal que la recibe.

**YouTube, clave propia (opcional):** sin clave ya funciona. Si quieres un plan B por si YouTube cambia
su chat público, crea gratis una clave (solo hace falta una cuenta de Google, sin tarjeta):
1. Entra en [console.cloud.google.com](https://console.cloud.google.com/) y crea un proyecto.
2. En «APIs y servicios › Biblioteca», activa **YouTube Data API v3**.
3. En «Credenciales › Crear credenciales › Clave de API», copia la clave.
4. Pégala en la pestaña YouTube de Alertatron, en «Clave propia de Google».

Cada clave tiene 10.000 unidades al día solo para ti (unas 8 h de directo). Si se agota, Alertatron
vuelve solo a la lectura pública. La clave no añade suscriptores nuevos: YouTube no los da con una clave.

## Requisitos

- OBS Studio 30 o posterior (probado en OBS 33).
- Las plataformas que uses (ver la tabla). Alertatron nunca pide tu contraseña.

## Instalación

1. Descarga la última versión en [Releases](https://github.com/DarthPoti/Obs-Alertatron-DarthPoti/releases).
2. **Windows**: ejecuta el instalador `.exe` con OBS cerrado.
   **macOS**: descomprime el zip de Mac y abre `instalar.command`.
   **Linux**: descomprime el `.tar.gz` y copia la carpeta `alertatron` a `~/.config/obs-studio/plugins/`.
3. Abre OBS: se abre la guía y el panel de alertas. Conecta tus plataformas en sus pestañas.

## Compilar

`scripts/build-linux.sh`, `scripts/build-macos.sh` y `scripts/build-windows.sh` (más
`scripts/build-ui-windows.cmd` para el panel Qt con MSVC). El flujo de GitHub Actions
(`.github/workflows/release.yml`) compila los tres sistemas y publica la release al crear una etiqueta `v*`.
El relé de Kick está en `rele/` (Cloudflare Workers + Durable Objects) y se publica con
`.github/workflows/rele.yml`; `rele/test/` lo prueba en local contra un Kick falso.

## Uso de IA

Alertatron se desarrolla con ayuda de inteligencia artificial (Claude, de Anthropic), bajo la
dirección, revisión y pruebas de DarthPoti. Los personajes, paneles y sonidos son originales,
creados para este proyecto.

## Licencia

GPL-3.0-or-later. Los recursos gráficos y sonidos, también GPL-3.0-or-later, con crédito «by DarthPoti».
