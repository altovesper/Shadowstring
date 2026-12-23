// Save and continue, in the browser: a fresh profile starts a new journey
// in slot 1, rests at the camp fire, crosses the forest to the arena (dev
// warps), rests at the gate fire in wood_05, then reloads the page and
// continues the slot. Passes when the hero wakes at that fire and the
// console stayed clean. Also takes the showcase shots of the web build.
//
//   python -m http.server 8797 --directory build-web
//   node tools/web_save_check.cjs [baseUrl] [outDir]
const path = require('path');
const pwPath = process.env.PLAYWRIGHT_DIR ? path.join(process.env.PLAYWRIGHT_DIR, 'playwright') : 'playwright';
const { chromium } = require(pwPath);

const base = process.argv[2] || 'http://localhost:8797/index.html';
const outDir = process.argv[3] || path.join(__dirname, '..', 'docs', 'showcase');
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

async function tap(page, key, ms = 80) {
  await page.keyboard.down(key);
  await sleep(ms);
  await page.keyboard.up(key);
}

async function waitFrames(page, more) {
  const start = await page.evaluate(() => (window.__shadowstats ? window.__shadowstats.frames : 0));
  await page.waitForFunction((n) => window.__shadowstats && window.__shadowstats.frames > n, start + more, { timeout: 30000 });
}

const room = (page) => page.evaluate(() => window.__shadowroom || '');

async function waitRoom(page, id) {
  await page.waitForFunction((r) => window.__shadowroom === r, id, { timeout: 20000 });
}

async function boot(page, url) {
  await page.goto(url, { waitUntil: 'load' });
  await page.waitForFunction(() => window.__shadowstats && window.__shadowstats.frames > 60, null, { timeout: 60000 });
  await page.locator('canvas').click();
}

(async () => {
  const browser = await chromium.launch({
    headless: true,
    args: ['--use-angle=d3d11', '--enable-gpu', '--ignore-gpu-blocklist'],
  });
  // One context for both visits, so IndexedDB survives the reload.
  const context = await browser.newContext({ viewport: { width: 1440, height: 900 } });
  const page = await context.newPage();
  const messages = [];
  page.on('console', (m) => messages.push(`${m.type()}: ${m.text()}`));
  page.on('pageerror', (e) => messages.push(`pageerror: ${e.message}`));
  const log = [];
  const step = (s) => { log.push(s); console.log(s); };

  await boot(page, base + '?dev');
  await tap(page, 'Enter');                   // title -> slots
  await waitFrames(page, 60);
  await page.screenshot({ path: path.join(outDir, 'slot-select.png') });
  await tap(page, 'Enter');                   // slot 1, new journey
  await waitRoom(page, 'room.camp_01');
  step('new journey: ' + (await room(page)));
  await waitFrames(page, 200);

  // Rest at the camp fire.
  await tap(page, 'F8');
  await waitFrames(page, 20);
  await tap(page, 'ArrowUp');
  await waitFrames(page, 70);
  await page.screenshot({ path: path.join(outDir, 'hub.png') });
  await waitFrames(page, 60);
  await tap(page, 'ArrowRight', 200);

  // Through the forest to the arena door.
  for (const id of ['room.wood_01', 'room.wood_02', 'room.wood_03', 'room.wood_04', 'room.wood_05']) {
    await waitFrames(page, 50);
    await tap(page, 'F7');
    await waitRoom(page, id);
    step('warp: ' + id);
  }
  await waitFrames(page, 80);
  await tap(page, 'F8');
  await waitFrames(page, 20);
  await tap(page, 'ArrowUp');                 // rest and save at the gate fire
  await waitFrames(page, 140);
  await tap(page, 'ArrowLeft', 200);
  await waitFrames(page, 40);

  await tap(page, 'Tab');                     // the map, after the walk
  await waitFrames(page, 40);
  await page.screenshot({ path: path.join(outDir, 'map.png') });
  await tap(page, 'Tab');
  await waitFrames(page, 30);

  await tap(page, 'F7');
  await waitRoom(page, 'room.wood_arena');
  step('arena: ' + (await room(page)));
  await waitFrames(page, 60);

  // Reload: the saved fire, not the arena, is where the hero wakes.
  await sleep(500);
  await boot(page, base + '?dev');
  await tap(page, 'Enter');
  await waitFrames(page, 60);
  await page.screenshot({ path: path.join(outDir, 'slot-select-saved.png') });
  await tap(page, 'Enter');
  await page.waitForFunction(() => !!window.__shadowroom, null, { timeout: 20000 });
  const after = await room(page);
  step('after reload: ' + after);
  const slot = await page.evaluate(() => window.__shadowslot);

  // A phone in landscape, embedded: the click-to-play kelir first, then
  // the touch buttons over a new journey.
  const phone = await browser.newContext({ viewport: { width: 844, height: 390 }, hasTouch: true, isMobile: true, deviceScaleFactor: 1 });
  const mp = await phone.newPage();
  mp.on('console', (m) => messages.push(`${m.type()}: ${m.text()}`));
  mp.on('pageerror', (e) => messages.push(`pageerror: ${e.message}`));
  await mp.goto(base + '?embed=1', { waitUntil: 'load' });
  await mp.waitForFunction(() => window.__shadowstats && window.__shadowstats.frames > 60, null, { timeout: 60000 });
  await mp.waitForSelector('#play:not([hidden])');
  await mp.screenshot({ path: path.join(outDir, 'embed-play-touch.png') });
  await mp.locator('#play').tap();
  const press = async (label, ms = 120) => {
    const el = mp.locator(`#touch button[aria-label="${label}"]`);
    await el.dispatchEvent('pointerdown', { pointerId: 7, isPrimary: true });
    await sleep(ms);
    await el.dispatchEvent('pointerup', { pointerId: 7, isPrimary: true });
  };
  await waitFrames(mp, 30);
  await press('Lompat');                      // title -> slots
  await waitFrames(mp, 40);
  await press('Lompat');                      // slot 1, new journey
  await mp.waitForFunction(() => window.__shadowroom === 'room.camp_01', null, { timeout: 20000 });
  await waitFrames(mp, 240);
  const right = mp.locator('#touch button[aria-label="Kanan"]');
  await right.dispatchEvent('pointerdown', { pointerId: 8, isPrimary: true });
  await waitFrames(mp, 70);
  await mp.screenshot({ path: path.join(outDir, 'touch-controls.png') });
  await right.dispatchEvent('pointerup', { pointerId: 8, isPrimary: true });
  const touchCount = await mp.locator('#touch button').count();
  step('touch buttons: ' + touchCount);

  // Embedded on a desktop page (the portfolio iframe size): the kelir, and
  // leaving the tab pauses the game and brings the kelir back.
  const frame = await browser.newContext({ viewport: { width: 960, height: 540 } });
  const fp = await frame.newPage();
  fp.on('console', (m) => messages.push(`${m.type()}: ${m.text()}`));
  fp.on('pageerror', (e) => messages.push(`pageerror: ${e.message}`));
  await fp.goto(base + '?embed=1', { waitUntil: 'load' });
  await fp.waitForFunction(() => window.__shadowstats && window.__shadowstats.frames > 60, null, { timeout: 60000 });
  await fp.waitForSelector('#play:not([hidden])');
  await fp.screenshot({ path: path.join(outDir, 'embed-play.png') });
  await fp.locator('#play').click();
  const hiddenAfterClick = await fp.locator('#play').isHidden();
  await fp.evaluate(() => window.dispatchEvent(new Event('blur')));
  const backOnBlur = await fp.locator('#play').isVisible();
  step(`embed: overlay hides on click ${hiddenAfterClick}, returns on blur ${backOnBlur}`);

  // A desktop pointer gets no touch buttons.
  const desk = await page.locator('#touch button').count();
  step('desktop touch buttons: ' + desk);

  const bad = messages.filter((m) => !m.startsWith('log:') && !m.startsWith('info:') && !m.startsWith('debug:'));
  console.log(JSON.stringify({ continuedRoom: after, slot, ok: after === 'room.wood_05', console: bad }, null, 2));
  await browser.close();
  process.exit(after === 'room.wood_05' && bad.length === 0 ? 0 : 1);
})().catch((e) => {
  console.error(e);
  process.exit(2);
});
