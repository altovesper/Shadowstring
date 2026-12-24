# Shadowstring: logo dan identitas

Shadowstring adalah metroidvania dark fantasy: Sang Dalang menggerakkan monster dengan benang bayang, dan Pahlawan memutus benang itu satu per satu. Logo harus bisa berdiri di halaman toko game di samping judul indie lain tanpa terlihat seperti clip art, dan tetap terbaca di tab browser.

## Gagasan: pedang bertali

**Palang kendali boneka dan pelindung tangan pedang adalah bentuk yang sama.** Sang Dalang memegang palang itu untuk menggerakkan monster; Pahlawan memegangnya sebagai pedang. Tanda ini adalah pedang yang digantung tiga tali seperti boneka: satu di kait kepala (cincin di pangkal gagang) dan dua di mata tali di ujung palang. **Tali kanan sudah putus.** Potongan atasnya menggantung, sisanya masih terikat di mata tali dan berayun ke luar.

Satu gambar memuat seluruh cerita: senjata Pahlawan dulunya alat Sang Dalang, dan permainan ini tentang memutus tali.

Bentuk lain dari tanda yang sama:

| Bentuk | Berkas | Kapan |
|---|---|---|
| **Tanda** | `shadowstring-mark.svg` (tulang di atas gelap), `-ink.svg` (tinta di atas terang), `-mono.svg` (`currentColor`) | Header situs, layar judul, dokumen |
| **Wordmark** | `shadowstring-wordmark.svg`, `-ink.svg` | Judul tanpa tanda, kredit, sampul |
| **Lockup horizontal** | `shadowstring-lockup.svg`, `-ink.svg` (+ PNG) | Header landing, README, gambar sosial |
| **Lencana** | `shadowstring-emblem.svg` (+ PNG) | Penutup landing, poster, sampul rilis. Jendela lancip yang disinari dari belakang: kelir pertunjukan bayangan dan jendela katedral dalam satu bentuk, dengan pedang sebagai siluet |
| **Ikon aplikasi** | `shadowstring-app-icon.svg`, `.png` (512), `icon-192.png`, `apple-touch-icon.png` (180) | PWA, rilis desktop, itch.io |
| **Favicon** | `favicon.svg`, `favicon-32.png` | Tab browser |

## Wordmark

Cinzel Bold (SIL OFL 1.1), sudah diubah jadi kurva, spasi huruf 64/1000, kerning manual (`OW` −26, `ST` −14, `AD` −10, `TR` −10). **Huruf T pada STRING digambar ulang sebagai pedang tanda**: batang T menjadi bilah dua sisi yang meruncing tepat di bawah garis dasar, dan palangnya menjadi palang kendali dengan dua mata tali. Di jarak baca biasa kata itu tetap "SHADOWSTRING"; dari dekat, satu huruf adalah senjatanya.

Cinzel dipilih karena huruf kapital pahatan cocok dengan makam dan katedral di game, dan tetap tegas di ukuran kecil. Supaya tidak menjadi "judul fantasi bawaan", wordmark ini punya dua hal yang tidak bisa dipindah ke game lain: T-pedang bermata tali, dan sisi bayangan pada bilah T yang sama dengan tanda.

## Konstruksi

Lihat `construction.png`. Grid 240 × 240, modul **m = 14** (tebal palang kendali di tengah).

| Bagian | Ukuran |
|---|---|
| Sumbu | Simetris terhadap x 120, kecuali tali kanan yang putus |
| Kait kepala | Cincin R 10,5 / r 4,2 di (120; 26) |
| Gagang | Tiga lilitan dengan celah 2,5; melebar dari 10,8 ke 14,2 ke arah palang |
| Palang kendali | Tebal 14 di tengah, 7,6 di ujung, turun 6,2 ke arah mata tali |
| Mata tali | Cincin R 10 / r 4 di x 49 dan x 191, pusat y 89,5 |
| Bilah | Lebar 26 (1,86 m), bahu lurus 10, meruncing ke (120; 235). Sisi kiri terang, sisi kanan bayangan |
| Tali | Tebal 3,2. Tali kanan dipotong satu tebasan: potongan atas berakhir di y 44,5 dengan ujung miring, sisa di mata tali berayun 24° ke luar. Celah 14 |

Koreksi optis yang sengaja:
- Bilah dibuat lebih tebal dari palang (1,86 m), karena sisi bayangan membuat bilah terlihat lebih tipis dari ukurannya.
- Mata tali sedikit lebih kecil dari kait kepala, supaya mata jatuh ke tengah tanda lebih dulu.
- Sisi terang di kiri, sama dengan aturan cahaya di game (cahaya dari kiri atas, `docs/ART_DIRECTION.md` bagian 6).

**Lockup.** Tanda pada skala 0,9 (tinggi 216), jarak 30, wordmark dengan tinggi kapital 0,32 × tinggi tanda. Titik tengah kapital sejajar garis palang kendali.

**Lencana.** Lengkung lancip (dua busur dengan pusat tetap, jari-jari 0,78 × lebar), garis tepi `bone` 3,5. Bidang kelir di dalamnya diinset 9 dengan pusat busur yang sama, sehingga garis tepi dan bidang selalu sejajar. Tanda pada skala 0,7875 sebagai siluet `ink`, talinya diteruskan sampai lengkung.

**Ikon aplikasi.** Bidang kelir penuh (gradien tunggal), tanda siluet pada skala 0,775, tali diteruskan ke tepi atas. Isi utama tetap di dalam lingkaran aman 80% supaya topeng bundar Android tidak memotong mata tali.

**Favicon.** Digambar ulang di grid 32 dalam piksel utuh, bukan diperkecil: cincin dan lilitan dibuang, palang jadi batang 3 piksel, sisa tali kanan tetap ada sebagai potongan 2 piksel karena itu gagasannya.

## Ruang kosong dan ukuran minimum

- **Ruang kosong**: minimal 1 m (14 satuan grid, sekitar 6% tinggi tanda) di semua sisi tanda; untuk lockup, minimal setinggi kapital wordmark di kiri dan kanan.
- **Tanda**: minimal 32 px. Di bawah 32 px pakai `favicon.svg`.
- **Lockup**: minimal tinggi 28 px (kapital wordmark 9 px). Di bawah itu pakai tanda saja.
- **Wordmark**: minimal lebar 160 px.
- **Lencana**: minimal tinggi 96 px; di bawahnya gradien kelir tidak terbaca.

## Warna

| Nama | Hex | Peran di logo |
|---|---|---|
| Tinta Malam | `#0B0E1A` | Latar, tanda dan wordmark di atas terang, siluet di lencana dan ikon |
| Tulang | `#E6DCC6` | Tanda dan wordmark di atas gelap, garis tepi lencana |
| Tulang Bayang | `#A89D88` | Sisi bayangan bilah (di atas gelap) |
| Tinta Bayang | `#3A3F52` | Sisi bayangan bilah (di atas terang) |
| Benang Dalang | `#B8332E` | Tali. Satu-satunya warna jenuh di tanda |
| Kelir → Bara → Bara Redup | `#FFD9A0` → `#F0A04B` → `#7A321A` → `#26110C` | Gradien radial lencana dan ikon; satu-satunya gradien di seluruh identitas |

Palet lengkap game dan landing ada di `docs/ART_DIRECTION.md` bagian 2.

## Jangan

- Memutar, memiringkan, atau memberi bayangan jatuh pada tanda.
- Menyambung kembali tali kanan, atau memutus tali yang lain.
- Mengganti crimson tali dengan warna lain selain versi mono.
- Memakai lencana di atas latar terang tanpa ruang gelap di sekitarnya (garis tepi tulang hilang).
- Menulis ulang wordmark dengan huruf Cinzel biasa: T-pedang adalah bagian dari logo.

## Arah yang dijajaki

Semua putaran ada di `explore/`.

| Arah | Penilaian jujur |
|---|---|
| **A · Pedang bertali** (`concept-a-hung-blade.svg`) | Putaran pertama terbaca seperti salib makam dengan dua garis merah: palang terlalu tipis dan lebar, tali yang putus tidak terlihat. Gagasannya paling kuat karena menceritakan game dalam satu bentuk, jadi diteruskan. **Dipilih.** |
| **B · Bulan terbelah** (`concept-b-cleaved-moon.svg`) | Bulan sabit yang ditebas dan tali yang ikut putus. Belahannya tidak terbaca (dua potongan terlalu dekat), dan bulan sabit adalah tanda yang dimiliki ratusan game gelap. Tidak bisa diakui sebagai milik Shadowstring. |
| **C · Bulan berduri** (`concept-c-thorn-moon.svg`) | Bulan, sulur duri, dan palang boneka. Terlalu banyak benda; duri terbaca sebagai sinar matahari, dan di 64 px semuanya jadi noda. Paling dekat ke clip art. |

Putaran penyempurnaan A:
1. `round-1.png`: tiga konsep pertama berdampingan.
2. `round-2-first-pass.png`: pedang ditebalkan, sisi bayangan pada bilah, lencana jendela lancip dan ikon kelir pertama. Masalah: palang seperti papan, tali kanan pecah tiga, lantai gelap di lencana terlihat seperti kotak kosong. Wordmark memakai benang di atas huruf I, yang terbaca seperti huruf İ bertitik.
3. `round-3-strings-and-arch.png`: tiga tali seperti palang boneka sungguhan, ujung palang turun ke mata tali, lengkung lencana dihitung ulang supaya garis tepi sejajar. Benang di atas I masih terbaca sebagai titik.
4. `round-4-t-sword.png`: benang di atas I dibuang; huruf T diganti pedang tanda. Mata tali T dibesarkan dan palangnya ditebalkan di putaran berikutnya supaya beratnya setara huruf Cinzel lain. Ikon: tali diteruskan ke tepi atas, pedang diturunkan ke tengah.

Kenapa A menang: satu-satunya arah yang (1) menceritakan kait game tanpa teks, (2) tidak bisa dipindah ke game lain, dan (3) bertahan sampai 16 px sebagai pedang dengan dua titik merah di bahunya.

## Membangun ulang

Semua berkas dibangun dari `src/`:

```
python src/build.py <path ke Cinzel-Bold.ttf>      # SVG
node src/render.js <path ke paket playwright>       # PNG, construction.png, contact-sheet.png
```

Cinzel diunduh dari Google Fonts (SIL OFL 1.1) dan hanya dibaca saat build; berkas huruf tidak disimpan di repo.
