# Showcase: landing

Tangkapan layar landing (`site/`), diambil 24 Des 2026 dengan Chromium headless berprofil baru lewat Playwright, dari `python -m http.server 8798 --directory site` dengan build web game di `site/play/`.

## Hero

| Berkas | Isi |
|---|---|
| `landing-1440-hero.png`, `landing-1280-hero.png`, `landing-1024-hero.png` | Layar pertama di desktop setelah pembukaan selesai: kelir di tengah Hutan Kelam, bayang Pahlawan dan Sang Penenung di kain, lengan Sang Dalang turun dari atas dan jari-jarinya menggenggam palang, api unggun di tengah menerangi Pahlawan dan tanah |
| `landing-390-hero.png` | Ponsel tegak: adegan di separuh atas, judul dan tombol di bawahnya |
| `landing-844-hero.png` | Ponsel miring: semua isi hero di atas lipatan |
| `landing-*-reduced-hero.png` | Mode tanpa gerak: satu gambar diam yang sudah tersusun, teks langsung tampil |
| `landing-1440-focus.png` | Fokus papan ketik pada tombol "Main sekarang" |

## Bermain di hero

| Berkas | Isi |
|---|---|
| `landing-1440-playing.png`, `landing-1280-playing.png`, `landing-1024-playing.png` | Setelah "Main sekarang": game di bingkai 16:9 di tempat hero, kontrol di bawah bingkai |
| `landing-844-touch.png` | Ponsel miring dengan layar sentuh: game memenuhi layar dan menggambar tombol sentuhnya sendiri |

Build web yang dipakai saat pengambilan belum membaca `autostart=1`, jadi layar "Klik untuk bermain" milik game masih terlihat di dalam bingkai.

## Prolog

| Berkas | Isi |
|---|---|
| `landing-1440-story-1.png` sampai `landing-1440-story-7.png` | Ketujuh adegan pertunjukan bayang, satu per baris prolog, diambil di tengah tiap adegan |
| `landing-1280-story-{2,5,7}.png`, `landing-1024-story-{2,5,7}.png`, `landing-390-story-{2,5,7}.png` | Adegan 2, 5, dan 7 di lebar lain |
| `landing-1440-reduced-story.png` | Mode tanpa gerak: adegan akhir sebagai gambar diam, semua baris sebagai teks |

## Setelah prolog

| Berkas | Isi |
|---|---|
| `landing-1440-world.png` | Dunia: lima tempat sebagai daftar babak di samping satu layar berbingkai kelir |
| `landing-1440-world-rawa.png` | Tab Rawa Busuk dipilih dengan papan ketik (dua kali panah bawah dari tab pertama) |
| `landing-1440-bosses.png` | Bos: Sang Penenung dengan empat tangkapan, tiga bos rancangan tergantung dari satu palang, dan layar penutup kisah |
| `landing-1440-build.png` | Cara dibuat: dibuka seperti bagian belakang kelir, angka, diagram kelas, ERD, aturan berpaginasi 5 baris |
| `landing-1440-credits.png` | Kredit aset, 5 baris per halaman |
| `landing-1440-closing.png` | Penutup SCRIPTA di layar kelir terakhir, bayang Sang Penenung, logo SCRIPTA di petak gelap |

## Halaman penuh

| Berkas | Isi |
|---|---|
| `landing-1440-full.png`, `landing-390-full.png` | Seluruh halaman dalam mode tanpa gerak (supaya prolog tidak memanjang 540 vh) |

## Hasil cek saat pengambilan

- Konsol bersih pada muat pertama di semua ukuran, dengan dan tanpa gerak. Tidak ada permintaan ke luar `127.0.0.1`.
- Tidak ada geser horizontal di 1440, 1280, 1024, 390, dan 844 px.
- Setelah game dibuka, Chromium headless mencatat peringatan driver WebGL ("GPU stall due to ReadPixels") dari dalam iframe game; peringatan ini berasal dari renderer perangkat lunak headless, bukan dari halaman.
