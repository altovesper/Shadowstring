// Loads the web build in headless Chromium with a fresh profile, checks the
// console stays clean, plays a short scripted run and saves screenshots.
//
//   python -m http.server 8797 --directory build-web
//   node tools/web_check.cjs [url] [outDir]
//
// Playwright is resolved from PLAYWRIGHT_DIR when set (a node_modules folder),
// otherwise from the normal module path.
const path = require('path');
const pwPath = process.env.PLAYWRIGHT_DIR ? path.join(process.env.PLAYWRIGHT_DIR, 'playwright') : 'playwright';
const { chromium } = require(pwPath);

const url = process.argv[2] || 'http://localhost:8797/index.html';
const outDir = process.argv[3] || path.join(__dirname, '..', 'docs', 'showcase');

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

async function hold(page, keys, ms) {
  for (const k of keys) await page.keyboard.down(k);
  await sleep(ms);
  for (const k of keys) await page.keyboard.up(k);
}

async function tap(page, key, ms = 60) {
  await page.keyboard.down(key);
  await sleep(ms);
  await page.keyboard.up(key);
}

(async () => {
  const browser = await chromium.launch({
    headless: true,
    // The real GPU through ANGLE: SwiftShader logs a ReadPixels note for any
    // WebGL page in headless mode, which would hide real console output.
    args: ['--use-angle=d3d11', '--enable-gpu', '--ignore-gpu-blocklist'],
  });
  const context = await browser.newContext({ viewport: { width: 1440, height: 900 } });
  const page = await context.newPage();
  const messages = [];
  page.on('console', (m) => messages.push(`${m.type()}: ${m.text()}`));
  page.on('pageerror', (e) => messages.push(`pageerror: ${e.message}`));

  const t0 = Date.now();
  await page.goto(url, { waitUntil: 'load' });
  await page.waitForFunction(() => window.__shadowstats && window.__shadowstats.frames > 60, null, { timeout: 60000 });
  const loadMs = Date.now() - t0;
  await sleep(3000);
  const consoleAtLoad = messages.slice();
  await page.screenshot({ path: path.join(outDir, 'engine-title.png') });

  await page.locator('canvas').click();
  await tap(page, 'Enter');
  await sleep(4200);
  await page.screenshot({ path: path.join(outDir, 'engine-world.png') });

  // Walk toward the first goblin and fight it.
  await hold(page, ['KeyD'], 1500);
  await sleep(200);
  // Swing at the goblin while taking a burst of frames; the frame with the
  // hit spark is kept as the combat shot.
  for (let i = 0; i < 8; i++) {
    await tap(page, 'KeyJ', 30);
    for (let b = 0; b < 4; b++) await page.screenshot({ path: path.join(outDir, `burst-${i}-${b}.png`) });
    await page.keyboard.down('KeyD');
    await sleep(60);
    await page.keyboard.up('KeyD');
  }
  await sleep(300);
  // Lesat (dash) with its afterimages.
  await page.keyboard.down('KeyD');
  await sleep(150);
  await tap(page, 'KeyK', 40);
  await sleep(45);
  await page.screenshot({ path: path.join(outDir, 'engine-dash.png') });
  await sleep(250);
  await tap(page, 'Space', 260);
  await sleep(120);
  await page.screenshot({ path: path.join(outDir, 'engine-jump.png') });
  await page.keyboard.up('KeyD');
  await sleep(600);

  await tap(page, 'F1');
  await page.keyboard.down('KeyD');
  await sleep(500);
  await page.keyboard.up('KeyD');
  // Burst again so one frame shows the swing's hitbox lit.
  await tap(page, 'KeyJ', 30);
  for (let b = 0; b < 6; b++) await page.screenshot({ path: path.join(outDir, `debug-${b}.png`) });
  await tap(page, 'F1');

  await sleep(2000);
  const stats = await page.evaluate(() => window.__shadowstats);
  const canvas = await page.evaluate(() => {
    const c = document.querySelector('canvas');
    return { w: c.width, h: c.height };
  });
  console.log(JSON.stringify({ loadMs, consoleAtLoad, stats, canvas, messages }, null, 2));
  await browser.close();
})().catch((e) => {
  console.error(e);
  process.exit(1);
});
