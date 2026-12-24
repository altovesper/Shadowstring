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

  // The fight below is laid out for the gate room before the arena
  // (room.wood_05); the title leads to the slot screen and the camp, which
  // tools/web_save_check.cjs covers.
  await page.goto(url + (url.includes('?') ? '&' : '?') + 'room=room.wood_05', { waitUntil: 'load' });
  await page.waitForFunction(() => window.__shadowstats && window.__shadowstats.frames > 60, null, { timeout: 60000 });
  await page.locator('canvas').click();
  await sleep(4200);
  await page.screenshot({ path: path.join(outDir, 'engine-world.png') });

  // The fight and the jump happen in room.wood_04: the gate room's fire
  // stands by the arena door, so walking right there would enter the arena
  // and the jump shot would show the boss card instead.
  await page.goto(url + (url.includes('?') ? '&' : '?') + 'room=room.wood_04', { waitUntil: 'load' });
  await page.waitForFunction(() => window.__shadowstats && window.__shadowstats.frames > 60, null, { timeout: 60000 });
  await page.locator('canvas').click();
  await sleep(2500);
  // Walk off the old stone walk toward the first goblin and fight it.
  await hold(page, ['KeyD'], 2300);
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
  // On toward the grass knoll and a full jump onto it (Lesat is earned
  // from the boss, see below).
  await page.keyboard.down('KeyD');
  await sleep(900);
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
  const audio = await page.evaluate(() => window.__shadowaudio);
  const canvas = await page.evaluate(() => {
    const c = document.querySelector('canvas');
    return { w: c.width, h: c.height };
  });

  // The first boss, Sang Penenung, in its arena. `dev` enables F6, which
  // ends the current phase through the normal damage path, so the run can
  // reach every string cut without depending on the browser's timing.
  const boss = await context.newPage();
  const bossMessages = [];
  boss.on('console', (m) => bossMessages.push(`${m.type()}: ${m.text()}`));
  boss.on('pageerror', (e) => bossMessages.push(`pageerror: ${e.message}`));
  const arenaUrl = url + (url.includes('?') ? '&' : '?') + 'room=room.wood_arena&dev';
  await boss.goto(arenaUrl, { waitUntil: 'load' });
  await boss.waitForFunction(() => window.__shadowstats && window.__shadowstats.frames > 60, null, { timeout: 60000 });
  await boss.locator('canvas').click();
  await sleep(600);
  const shots = async (prefix, count, gap) => {
    for (let i = 0; i < count; i++) {
      await boss.screenshot({ path: path.join(outDir, `${prefix}-${String(i).padStart(2, '0')}.png`) });
      if (gap) await sleep(gap);
    }
  };
  // Step in: the door seals, the puppet is lowered, then its name card.
  await hold(boss, ['KeyD'], 700);
  await sleep(1500);
  await shots('intro', 8, 120);
  await sleep(1200);
  // Close in and trade a few blows.
  await hold(boss, ['KeyD'], 500);
  for (let i = 0; i < 4; i++) {
    await tap(boss, 'KeyJ', 30);
    await shots('fight', 2, 60);
  }
  // First string: cut it and catch the freeze, the snap and the recoil.
  await tap(boss, 'F6', 40);
  await shots('cut', 14, 0);
  await sleep(500);
  // Phase two: back off toward the door so the Hexer casts its volley.
  await hold(boss, ['KeyA'], 600);
  await shots('phase2', 12, 110);
  await tap(boss, 'F6', 40);
  await sleep(900);
  await shots('phase3', 8, 110);
  await tap(boss, 'F6', 40);
  await shots('defeat', 24, 50);
  await sleep(2500);
  // Fetch the reward wherever the boss fell, then try the new Lesat.
  await hold(boss, ['KeyD'], 1600);
  await hold(boss, ['KeyA'], 1600);
  await hold(boss, ['KeyD'], 1600);
  await shots('reward', 6, 200);
  await sleep(1200);
  await tap(boss, 'KeyJ', 40);
  await sleep(500);
  await boss.keyboard.down('KeyD');
  await sleep(150);
  await tap(boss, 'KeyK', 40);
  await sleep(45);
  await shots('dash', 4, 0);
  await boss.keyboard.up('KeyD');
  await sleep(500);
  const bossStats = await boss.evaluate(() => window.__shadowstats);
  const bossAudio = await boss.evaluate(() => window.__shadowaudio);

  console.log(JSON.stringify({ loadMs, consoleAtLoad, stats, audio, canvas, messages, bossStats, bossAudio, bossMessages }, null, 2));
  await browser.close();
})().catch((e) => {
  console.error(e);
  process.exit(1);
});
