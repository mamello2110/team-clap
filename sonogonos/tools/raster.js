// SVG를 원하는 크기의 RGBA로 바꿔 표준 출력에 JSON으로 냅니다. (gen_assets.py가 부름)
const { chromium } = require('playwright');
(async () => {
  const jobs = JSON.parse(require('fs').readFileSync(0, 'utf8'));
  const browser = await chromium.launch();
  const page = await browser.newPage();
  const out = [];
  for (const { svg, size } of jobs) {
    out.push(await page.evaluate(async ([svg, size]) => {
      const img = new Image();
      img.src = 'data:image/svg+xml;base64,' + btoa(svg.replace('<svg ', `<svg width="${size}" height="${size}" `));
      await img.decode();
      const c = new OffscreenCanvas(size, size), g = c.getContext('2d');
      g.drawImage(img, 0, 0);
      return Array.from(g.getImageData(0, 0, size, size).data);
    }, [svg, size]));
  }
  console.log(JSON.stringify(out));
  await browser.close();
})();
