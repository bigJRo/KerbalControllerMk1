// node render_jobs.js jobs.json  -- render each {svg, out, w, h, bg} to a PNG of exactly w x h:
// the SVG is scaled to fit (aspect kept, centred) on a page filled with bg.
const { chromium } = require('playwright'); const fs = require('fs');
(async () => {
  const jobs = JSON.parse(fs.readFileSync(process.argv[2], 'utf8'));
  const b = await chromium.launch(); const p = await b.newPage({ viewport: { width: 64, height: 64 } });
  for (const j of jobs) {
    await p.setViewportSize({ width: j.w, height: j.h });
    const svg = fs.readFileSync(j.svg, 'utf8').replace(/<svg([^>]*?) width="[\d.]+(?:mm)?" height="[\d.]+(?:mm)?"/, `<svg$1 width="${j.w}" height="${j.h}"`);
    await p.setContent(`<html><body style="margin:0;background:${j.bg};overflow:hidden">${svg}</body></html>`);
    await p.screenshot({ path: j.out, clip: { x: 0, y: 0, width: j.w, height: j.h } });
  }
  await b.close();
})();
