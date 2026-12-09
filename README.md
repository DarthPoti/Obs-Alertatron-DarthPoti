<p align="center"><img src="assets/alertatron-social-1280x640.png" alt="Alertatron by DarthPoti" width="720"></p>

# Alertatron by DarthPoti

Alertas de Twitch **nativas** dentro de OBS: sin fuentes de navegador, sin webs externas y sin
packs de pago. Gratis y de código abierto (GPL-3.0-or-later), para Windows, macOS y Linux.

Autor: DarthPoti · [codepoti.com](https://codepoti.com)

> Estado: **beta** (1.0.0-beta.1). Funciona entero; quedan detalles por pulir antes de la 1.0.0.

## Qué hace

- Los 19 eventos de Twitch (seguidores, subs, resubs, subs regaladas, bits, raids, puntos del canal,
  Hype Train, donaciones benéficas, shoutouts, power-ups, encuestas, predicciones, metas, anuncios…),
  cada uno con su casilla para elegir cuáles se ven.
- Panel de alertas en una ventana propia (Herramientas › CodePoti › Alertatron), con diseñador,
  vista previa y botón **Probar en OBS** (funciona sin estar en directo).
- **Variaciones** como en StreamElements: hasta 8 por alerta, cada una con su diseño, según cantidad
  mínima o exacta, al azar, nivel de sub (también Prime) o meses de resub.
- Panel acoplable opcional (Paneles › Alertatron): cola, pausar, saltar e historial con **Repetir**.
- **Alertas prefabricadas**: 6 paneles gama Tron y 4 personajes animados, para usarlas tal cual o
  como base de las tuyas.
- Tus propias imágenes, GIF, vídeos con transparencia y sonidos.
- La fuente «Alertatron · Alertas» se crea sola en tu escena la primera vez.
- Guía con imágenes al instalar y al actualizar, y aviso de versiones nuevas.

Próximamente: TikTok a través de TikFinity (1.1), Kick (2.0) y YouTube en beta (2.1).

## Requisitos

- OBS Studio 30 o posterior (probado en OBS 33).
- Una cuenta de Twitch. Se conecta desde el panel con el botón **Conectar**: Alertatron muestra un
  código, lo escribes en twitch.tv/activate y listo. No pide tu contraseña ni usa servidores propios.

## Instalación

1. Descarga la última versión en [Releases](https://github.com/DarthPoti/Obs-Alertatron-DarthPoti/releases).
2. **Windows**: ejecuta el instalador `.exe` con OBS cerrado.
   **macOS**: descomprime el zip de Mac y abre `instalar.command`.
   **Linux**: descomprime el `.tar.gz` y copia la carpeta `alertatron` a `~/.config/obs-studio/plugins/`.
3. Abre OBS: se abre la guía y el panel de alertas. Pulsa **Conectar** en la pestaña Twitch.

## Compilar

`scripts/build-linux.sh`, `scripts/build-macos.sh` y `scripts/build-windows.sh` (más
`scripts/build-ui-windows.cmd` para el panel Qt con MSVC). El flujo de GitHub Actions
(`.github/workflows/release.yml`) compila los tres sistemas y publica la release al crear una etiqueta `v*`.

## Uso de IA

Alertatron se desarrolla con ayuda de inteligencia artificial (Claude, de Anthropic), bajo la
dirección, revisión y pruebas de DarthPoti. Los personajes, paneles y sonidos son originales,
creados para este proyecto.

## Licencia

GPL-3.0-or-later. Los recursos gráficos y sonidos, también GPL-3.0-or-later, con crédito «by DarthPoti».
