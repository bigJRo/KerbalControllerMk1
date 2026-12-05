// node render.js in.svg out.png out.pdf  -- PNG preview and a vector PDF at the SVG's size
const { chromium } = require('playwright');
const fs = require('fs');
(async () => {
  const [svgPath, png, pdf] = process.argv.slice(2);
  const svg = fs.readFileSync(svgPath, 'utf8');
  const vb = svg.match(/viewBox="0 0 ([\d.]+) ([\d.]+)"/);
  const w = +vb[1], h = +vb[2];
  const b = await chromium.launch(); const p = await b.newPage({ viewport: { width: Math.ceil(w), height: Math.ceil(h) } });
  const html = `<html><head><style>@page{size:${w}px ${h}px;margin:0}html,body{margin:0;padding:0;background:transparent}svg{display:block;width:${w}px;height:${h}px}</style></head><body>${svg}</body></html>`;
  await p.setContent(html);
  if (png) await p.screenshot({ path: png, omitBackground: true });
  if (pdf) await p.pdf({ path: pdf, width: `${w}px`, height: `${h}px`, printBackground: true, pageRanges: '1' });
  await b.close();
})();
