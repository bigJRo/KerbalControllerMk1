// node render_vector.js jobs.json  -- for each {svg, pdf?, png?, scale?, bg?}: a vector PDF
// at the SVG's own size (width/height in px or mm; Illustrator opens it, so it is also the
// .ai) and a PNG of it, scale x the px size (for mm art, scale = pixels per mm).
// bg fills the PNG (default transparent); the PDF never gets a background.
const { chromium } = require('playwright'); const fs = require('fs');
(async () => {
  const jobs = JSON.parse(fs.readFileSync(process.argv[2], 'utf8'));
  const b = await chromium.launch(); const p = await b.newPage({ viewport: { width: 64, height: 64 } });
  for (const j of jobs) {
    let svg = fs.readFileSync(j.svg, 'utf8');
    const m = svg.match(/<svg[^>]*? width="([\d.]+)(mm)?" height="([\d.]+)(mm)?"/);
    const unit = m[2] || 'px', w = +m[1], h = +m[3];
    if (j.pdf) {
      // mm sizes go to the PDF in inches: Chromium rounds mm to whole CSS px (a Letter page
      // came out 612.96 x 792.96 pt); 8.5 x 11 in is exact.
      const pw = unit === 'mm' ? `${(w / 25.4).toFixed(5)}in` : `${w}${unit}`;
      const ph = unit === 'mm' ? `${(h / 25.4).toFixed(5)}in` : `${h}${unit}`;
      await p.setContent(`<html><head><style>@page{size:${pw} ${ph};margin:0}html,body{margin:0;padding:0}` +
        `svg{display:block}</style></head><body>${svg}</body></html>`);
      await p.pdf({ path: j.pdf, width: pw, height: ph, printBackground: true, pageRanges: '1' });
    }
    if (j.png) {
      const s = j.scale || 1, pw = Math.round(w * s), ph = Math.round(h * s);
      svg = svg.replace(m[0], m[0].replace(/ width="[^"]+" height="[^"]+"/, ` width="${pw}" height="${ph}"`));
      await p.setViewportSize({ width: pw, height: ph });
      await p.setContent(`<html><body style="margin:0;overflow:hidden;background:${j.bg || 'transparent'}">${svg}</body></html>`);
      await p.screenshot({ path: j.png, clip: { x: 0, y: 0, width: pw, height: ph }, omitBackground: !j.bg });
    }
  }
  await b.close();
})();
