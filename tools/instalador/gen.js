// Alertatron by DarthPoti - imagenes del instalador (mismo diseno que Censortron)
// Uso: node gen.js  -> ../../installer/{instalador-bienvenida,instalador-cabecera}.bmp + alertatron.ico
const { chromium } = require('playwright');
const fs = require('fs'), path = require('path'), { execFileSync } = require('child_process');
const svg = fs.readFileSync(path.join(__dirname, '../../assets/alertatron-icono.svg'), 'utf8')
  .replace(/<svg([^>]*?)\s(width|height)="[^"]*"/g, '<svg$1').replace(/<svg([^>]*?)\s(width|height)="[^"]*"/g, '<svg$1')
  .replace('<svg', '<svg width="100%" height="100%"');
const font = "'DejaVu Sans Condensed','DejaVu Sans',sans-serif";
const welcome = `<body style="margin:0;width:164px;height:314px;background:#11161d;position:relative;overflow:hidden;font-family:${font}">
<div style="position:absolute;left:30px;top:50px;width:104px;height:104px">${svg}</div>
<div style="position:absolute;top:200px;width:100%;text-align:center;color:#e6ebf0;font-weight:bold;font-size:18px;letter-spacing:1.5px">ALERTATRON</div>
<div style="position:absolute;top:234px;width:100%;text-align:center;color:#7d8896;font-size:8px;letter-spacing:3px">BY DARTHPOTI</div>
<div style="position:absolute;bottom:0;left:0;width:82px;height:8px;background:#c43b3b"></div>
<div style="position:absolute;bottom:0;left:82px;width:82px;height:8px;background:#4f80d1"></div></body>`;
const header = `<body style="margin:0;width:150px;height:57px;background:#fff;position:relative;overflow:hidden;font-family:${font}">
<div style="position:absolute;left:8px;top:13px;width:31px;height:31px">${svg}</div>
<div style="position:absolute;left:45px;top:16px;color:#11161d;font-weight:bold;font-size:12.5px;letter-spacing:0.6px">ALERTATRON</div>
<div style="position:absolute;left:46px;top:35px;color:#7d8896;font-size:5.5px;letter-spacing:0.6px;white-space:nowrap">// OBS PLUGIN · BY DARTHPOTI</div></body>`;
(async () => {
  const b = await chromium.launch();
  const out = path.join(__dirname, '../../installer');
  for (const [name, html, w, h] of [['instalador-bienvenida', welcome, 164, 314], ['instalador-cabecera', header, 150, 57]]) {
    const p = await b.newPage({ viewport: { width: w, height: h }, deviceScaleFactor: 1 });
    await p.setContent('<!DOCTYPE html><meta charset="utf-8">' + html);
    await p.screenshot({ path: `/tmp/${name}.png` });
    await p.close();
  }
  const p = await b.newPage({ viewport: { width: 256, height: 256 }, deviceScaleFactor: 1 });
  await p.setContent(`<body style="margin:0;background:transparent"><div style="width:256px;height:256px">${svg}</div></body>`);
  await p.screenshot({ path: '/tmp/icono-256.png', omitBackground: true });
  await b.close();
  execFileSync('python3', ['-I', '-c', `
from PIL import Image
for n in ('instalador-bienvenida','instalador-cabecera'):
    Image.open('/tmp/'+n+'.png').convert('RGB').save('${out}/'+n+'.bmp')
# el .ico lo hace Patricia (assets/marca/alertatron.ico)
`]);
})();
