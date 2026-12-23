// Export PNG files and the construction and contact sheets from the SVGs.
// Usage: node render.js <path to playwright package>
const path = require('path');
const fs = require('fs');
const { chromium } = require(process.argv[2] || 'playwright');

const BRAND = path.resolve(__dirname, '..');
const url = (f) => 'file:///' + path.join(BRAND, f).replace(/\\/g, '/');
const read = (f) => fs.readFileSync(path.join(BRAND, f), 'utf8');

const INK = '#0B0E1A', BONE = '#E6DCC6', CRIMSON = '#B8332E', EMBER = '#F0A04B';

const os = require('os');
async function load(page, html) {
  // file:// images only load from a file:// page, so write the sheet out first.
  const f = path.join(os.tmpdir(), 'shadowstring-sheet.html');
  fs.writeFileSync(f, html);
  await page.goto('file:///' + f.replace(/\\/g, '/'), { waitUntil: 'load' });
}

async function snap(page, html, out, w, h, transparent = false) {
  await page.setViewportSize({ width: w, height: h });
  await load(page, html);
  await page.waitForTimeout(150);
  await page.screenshot({ path: path.join(BRAND, out), omitBackground: transparent });
}

const bare = (svg, w, h) =>
  `<html><body style="margin:0;background:transparent"><img src="${url(svg)}" width="${w}" height="${h}" style="display:block"></body></html>`;

// Inline the mark at 720 px with the grid and the numbers that build it.
function construction() {
  const mark = read('shadowstring-mark.svg').replace(/<svg[^>]*>/, '').replace('</svg>', '');
  const word = read('shadowstring-wordmark.svg');
  let grid = '';
  for (let i = 0; i <= 240; i += 10) {
    const o = i % 40 === 0 ? 0.22 : 0.09;
    grid += `<path d="M${i} 0V240M0 ${i}H240" stroke="${BONE}" stroke-opacity="${o}" stroke-width=".25"/>`;
  }
  const guide = (d, c = EMBER) => `<path d="${d}" stroke="${c}" stroke-width=".45" fill="none" stroke-dasharray="2 1.4"/>`;
  const label = (x, y, t, a = 'start') =>
    `<text x="${x}" y="${y}" fill="${EMBER}" font-family="IBM Plex Mono, Consolas, monospace" font-size="4.2" text-anchor="${a}">${t}</text>`;
  const annot = [
    guide('M120 0V240'), label(122, 6, 'sumbu tengah x 120'),
    guide('M0 89.5H240'), label(2, 100, 'garis kendali y 89,5'),
    guide('M0 26H240'), label(2, 24, 'kait kepala y 26'),
    guide('M0 235H240'), label(2, 233, 'ujung bilah y 235'),
    guide('M49 0V240'), guide('M191 0V240'),
    label(51, 112, 'mata tali x 49'), label(189, 112, 'mata tali x 191', 'end'),
    guide('M107 98V235M133 98V235', CRIMSON), label(136, 160, 'bilah 26 = 1,86m'),
    guide('M110 80H130M110 98H130', CRIMSON), label(136, 112, 'm = 14 (palang di tengah)'),
    `<path d="M191 80L198.3 63.6" stroke="${CRIMSON}" stroke-width=".6"/>`, label(200, 70, '24°'),
    label(186, 54, 'satu tebasan, 2 potong', 'end'),
  ].join('');
  return `<html><head><style>
    body{margin:0;background:${INK};color:${BONE};font-family:'IBM Plex Mono',Consolas,monospace;padding:56px 64px;width:1472px}
    h1{font:600 15px/1 inherit;letter-spacing:.14em;margin:0 0 6px;color:${EMBER}}
    p{font-size:13px;line-height:1.6;margin:0 0 28px;color:#B9B2A3;max-width:880px}
    .row{display:flex;gap:56px;align-items:flex-start}
    .note{font-size:12.5px;line-height:1.75;color:#B9B2A3;width:560px}
    .note b{color:${BONE};font-weight:600}
    .word{margin-top:40px;border-top:1px solid #262b3d;padding-top:28px}
  </style></head><body>
    <h1>SHADOWSTRING · KONSTRUKSI TANDA</h1>
    <p>Grid 240 × 240. Modul m = 14, tebal palang kendali di tengah. Semua bentuk lurus kecuali tiga cincin; satu tebasan memotong tali kanan.</p>
    <div class="row">
      <svg viewBox="0 0 240 240" width="760" height="760" style="background:#10142A">${grid}${mark}${annot}</svg>
      <div class="note">
        <p><b>Gagasan.</b> Palang kendali boneka dan pelindung tangan pedang adalah bentuk yang sama. Sang Dalang memegang palang itu untuk menggerakkan monster; Pahlawan memegangnya sebagai pedang. Tiga tali menggantung pedang seperti boneka, dan tali kanan sudah putus.</p>
        <p><b>Kait kepala</b> cincin R 10,5 / r 4,2 di (120; 26). <b>Gagang</b> tiga lilitan dengan celah 2,5, melebar 12 → 14,2 ke arah palang.</p>
        <p><b>Palang kendali</b> 14 di tengah, 7,6 di ujung, turun 6,2 ke arah mata tali. <b>Mata tali</b> cincin R 10 / r 4 di x 49 dan 191, simetris terhadap sumbu.</p>
        <p><b>Bilah</b> 26 lebar, bahu lurus 10, lalu meruncing ke (120; 235). Sisi kiri terang, sisi kanan bayangan: punggung bilah membagi cahaya, sama dengan aturan cahaya di game (cahaya dari kiri atas).</p>
        <p><b>Tali</b> 3,2 tebal, crimson. Potongan atas berhenti di y 44,5 dengan ujung miring; sisa di mata tali berayun 24° ke luar. Celah antara keduanya 14, cukup terbaca di 64 px.</p>
        <p><b>Koreksi optis.</b> Bilah 1,86m, lebih tebal dari palang, supaya sisi bayangan tidak membuat bilah terlihat kurus. Cincin mata tali sedikit lebih kecil dari kait kepala supaya mata jatuh ke tengah dulu.</p>
      </div>
    </div>
    <div class="word">
      <h1>WORDMARK</h1>
      <p>Cinzel Bold (SIL OFL 1.1) diubah jadi kurva, spasi huruf 64/1000, kerning manual (OW −26, ST −14). Huruf T pada STRING digambar ulang sebagai pedang tanda: palang dengan dua mata tali, batang menjadi bilah dua sisi yang meruncing sampai garis dasar.</p>
      ${word.replace('<svg ', '<svg style="width:1340px;height:auto" ')}
    </div>
  </body></html>`;
}

function contact() {
  const tile = (bg, fg, items) =>
    `<section style="background:${bg};color:${fg}">${items}</section>`;
  const im = (f, h, label, w) =>
    `<figure><img src="${url(f)}" ${w ? `width="${w}"` : `height="${h}"`}><figcaption>${label}</figcaption></figure>`;
  const homescreen = `<figure><div class="phone">${['#3d4a5c', '#5b3f37', 'APP', '#2f4b44', '#47405b', '#56503a', '#2c3d58', '#4e3b31'].map((c) =>
    c === 'APP' ? `<div class="ic"><img src="${url('shadowstring-app-icon.svg')}"><span>Shadowstring</span></div>`
      : `<div class="ic"><i style="background:${c}"></i><span>Aplikasi</span></div>`).join('')}</div><figcaption>ikon di layar beranda</figcaption></figure>`;
  const header = (bg, fg, f) => `<figure><div class="hdr" style="background:${bg};color:${fg}"><img src="${url(f)}" height="28"><nav>Tentang · Main · Cara dibuat</nav></div><figcaption>lockup di header situs, 28 px</figcaption></figure>`;
  return `<html><head><style>
    body{margin:0;font-family:Consolas,monospace;width:1600px}
    section{padding:48px 56px;display:flex;flex-wrap:wrap;gap:40px 48px;align-items:flex-end}
    figure{margin:0;display:flex;flex-direction:column;gap:10px;align-items:flex-start}
    figcaption{font-size:12px;opacity:.6;letter-spacing:.04em}
    .phone{width:300px;padding:22px 18px;border-radius:26px;background:linear-gradient(#1c2236,#121626);display:grid;grid-template-columns:repeat(4,1fr);gap:18px 10px}
    .ic{display:flex;flex-direction:column;align-items:center;gap:6px}
    .ic img,.ic i{width:52px;height:52px;border-radius:12px;display:block}
    .ic span{font:10px sans-serif;color:#cfd3dc}
    .hdr{width:640px;height:64px;display:flex;align-items:center;justify-content:space-between;padding:0 24px;box-sizing:border-box;font:13px sans-serif}
    .tab{display:flex;align-items:center;gap:8px;background:#dee1e6;color:#222;padding:8px 14px 8px 10px;border-radius:8px 8px 0 0;font:12px sans-serif;width:200px}
  </style></head><body>
  ${tile(INK, BONE, [
    im('shadowstring-emblem.svg', 340, 'lencana · jendela lancip yang disinari'),
    im('shadowstring-mark.svg', 340, 'tanda 340'),
    im('shadowstring-mark.svg', 128, '128'), im('shadowstring-mark.svg', 64, '64'), im('shadowstring-mark.svg', 32, '32'),
    im('favicon.svg', 32, 'favicon 32'), im('favicon.svg', 16, '16'),
    im('shadowstring-app-icon.svg', 180, 'ikon aplikasi 180'),
    homescreen,
    im('shadowstring-lockup.svg', 96, 'lockup horizontal'),
    im('shadowstring-wordmark.svg', 0, 'wordmark', 760),
    header('#0B0E1A', BONE, 'shadowstring-lockup.svg'),
    `<figure><div class="tab"><img src="${url('favicon.svg')}" width="16">Shadowstring</div><figcaption>tab browser</figcaption></figure>`,
  ].join(''))}
  ${tile(BONE, INK, [
    im('shadowstring-mark-ink.svg', 340, 'tanda di atas tulang'),
    im('shadowstring-mark-ink.svg', 128, '128'), im('shadowstring-mark-ink.svg', 64, '64'), im('shadowstring-mark-ink.svg', 32, '32'),
    im('shadowstring-emblem.svg', 240, 'lencana di latar terang'),
    im('shadowstring-app-icon.svg', 120, 'ikon 120'),
    im('shadowstring-lockup-ink.svg', 96, 'lockup tinta'),
    im('shadowstring-wordmark-ink.svg', 0, 'wordmark tinta', 760),
    header(BONE, INK, 'shadowstring-lockup-ink.svg'),
  ].join(''))}
  </body></html>`;
}

(async () => {
  const b = await chromium.launch();
  const p = await b.newPage();
  await snap(p, bare('shadowstring-app-icon.svg', 512, 512), 'shadowstring-app-icon.png', 512, 512);
  await snap(p, bare('shadowstring-app-icon.svg', 192, 192), 'icon-192.png', 192, 192);
  await snap(p, bare('shadowstring-app-icon.svg', 180, 180), 'apple-touch-icon.png', 180, 180);
  await snap(p, bare('favicon.svg', 32, 32), 'favicon-32.png', 32, 32, true);
  await snap(p, bare('shadowstring-mark.svg', 1024, 1024), 'shadowstring-mark.png', 1024, 1024, true);
  await snap(p, bare('shadowstring-emblem.svg', 960, 1280), 'shadowstring-emblem.png', 960, 1280, true);
  const lw = 2400, lsvg = read('shadowstring-lockup.svg').match(/viewBox="0 0 ([\d.]+) ([\d.]+)"/);
  const lh = Math.round(lw * lsvg[2] / lsvg[1]);
  await snap(p, bare('shadowstring-lockup.svg', lw, lh), 'shadowstring-lockup.png', lw, lh, true);
  await snap(p, bare('shadowstring-lockup-ink.svg', lw, lh), 'shadowstring-lockup-ink.png', lw, lh, true);

  await p.setViewportSize({ width: 1600, height: 900 });
  await load(p, construction());
  await p.screenshot({ path: path.join(BRAND, 'construction.png'), fullPage: true });
  await load(p, contact());
  await p.waitForTimeout(200);
  await p.screenshot({ path: path.join(BRAND, 'contact-sheet.png'), fullPage: true });
  await b.close();
  console.log('ok');
})();
