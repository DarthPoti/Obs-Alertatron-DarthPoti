// Alertatron by DarthPoti - fondos de las plantillas prefabricadas
// Dibuja los paneles de Patricia (alertas.js) SIN los textos variables
// (titulo, nombre, mensaje): esos los pone el plugin con el nombre real.
// Uso: node render.mjs <salida> [id]  -> <salida>/<id>/0000.png ... (900x260, 30 fps)
import { createRequire } from 'module';
import fs from 'fs'; import path from 'path'; import url from 'url';
const { chromium } = createRequire(import.meta.url)('playwright');
const here = path.dirname(url.fileURLToPath(import.meta.url));
const OUT = process.argv[2] || '/tmp/plantillas'; const FPS = 30;
const b = await chromium.launch(); const p = await b.newPage();
p.on('pageerror', e => console.log('ERR', e.message));
await p.setContent('<!DOCTYPE html><meta charset="utf-8"><body></body>');
await p.addScriptTag({ content: fs.readFileSync(path.join(here, 'alertas.js'), 'utf8') });
// icono CP de CodePoti (Hex Oro) para la plantilla hex-oro
const icono = 'data:image/svg+xml;base64,' + fs.readFileSync(path.join(here, 'codepoti-icono.svg')).toString('base64');
await p.evaluate(async (src) => { const i = new Image(); i.src = src; await i.decode(); window.ALERTATRON_ICONO = i; }, icono);
const solo = process.argv[3];
const ids = await p.evaluate(() => Object.keys(ALERTATRON.PANELS).filter(i => i !== 'escaner'))
  .then(l => solo ? l.filter(i => i === solo) : l);
for (const id of ids) {
  const dir = `${OUT}/${id}`; fs.mkdirSync(dir, { recursive: true });
  const n = Math.round(ALERTATRON_DUR() / 1000 * FPS);
  function ALERTATRON_DUR() { return 6000; }
  for (let f0 = 0; f0 < n; f0 += 15) {
    const urls = await p.evaluate(({ id, f0, n, FPS }) => {
      const A = ALERTATRON, out = [];
      const c = document.createElement('canvas'); c.width = A.PANEL.W; c.height = A.PANEL.H;
      const ctx = c.getContext('2d');
      // los textos variables los dibuja el plugin: aqui se omiten
      const fill = ctx.fillText.bind(ctx);
      ctx.fillText = (s, x, y) => { if (s.startsWith('▲') || s.startsWith('>')) return; fill(s, x, y); };
      const blank = { titulo: '', nombre: '', mensaje: '' };
      for (let f = f0; f < Math.min(n, f0 + 15); f++) {
        ctx.clearRect(0, 0, c.width, c.height); ctx.save();
        A.PANELS[id].fn(ctx, f * 1000 / FPS, blank);
        ctx.restore(); out.push(c.toDataURL('image/png'));
      }
      return out;
    }, { id, f0, n, FPS });
    urls.forEach((u, i) => fs.writeFileSync(`${dir}/${String(f0 + i).padStart(4, '0')}.png`, Buffer.from(u.split(',')[1], 'base64')));
  }
  console.log(id, n);
}
await b.close();
