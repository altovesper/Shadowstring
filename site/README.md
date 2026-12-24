# Landing page

Halaman statis tanpa pustaka dan tanpa permintaan ke luar: HTML, CSS, dan JavaScript biasa, huruf disimpan sendiri.

## Struktur

| Path | Isi |
|---|---|
| `index.html` | Seluruh halaman. Diagram kelas dan ERD ditanam sebagai SVG di antara penanda `<!-- diagram:class -->` dan `<!-- diagram:erd -->` |
| `css/site.css` | Token warna dan huruf dari `docs/ART_DIRECTION.md` |
| `js/px.js` | Bagian bersama kedua adegan kanvas: pemuat gambar, lembar siluet, garis piksel, tali verlet, api piksel, nyala api unggun, bara, lengan dan tangan Sang Dalang, palang kendali |
| `js/stage.js` | Adegan hero: lapis Hutan Kelam, kelir di tengah hutan, api unggun yang melempar bayang Pahlawan dan Sang Penenung ke kelir, tangan Sang Dalang yang memegang palang, tiga benang verlet. Kanvas 270 px seperti game, nearest-neighbour. Satu pembukaan (api menyala, palang turun), lalu hanya gerak ambien; berhenti saat tidak terlihat, saat game dimainkan, atau saat `prefers-reduced-motion` (satu gambar diam) |
| `js/show.js` | Prolog sebagai pertunjukan bayang: posisi gulir menjadi jam (tujuh adegan, satu per baris), semua tokoh siluet dari lembar sprite game. Gambar baru dimuat saat bagian ini mendekat. Mode tanpa gerak: satu adegan akhir dan semua baris sebagai teks |
| `js/site.js` | Pemutar game di hero (bingkai tumbuh dari kelir di adegan), tab lima area di layar lebar, demo benang, penampil lapis, pratinjau shader palet, paginasi |
| `assets/game/` | Salinan lapis latar dan sprite dari paket aset game (lisensi di tabel Kredit) |
| `assets/shots/` | Tangkapan layar build nyata, WebP 1200 × 675 |
| `assets/fonts/` | Subset woff2 Cinzel, IM Fell English, Silkscreen, IBM Plex Mono, beserta lisensi OFL |
| `tools/diagrams.py` | Pembuat SVG diagram kelas dan ERD |
| `play/` | Build web game. Tidak di-commit (lihat di bawah) |

## Build game di `play/`

Tombol "Main sekarang" membuat iframe `play/index.html?embed=1&autostart=1` di dalam hero. Folder `play/` diisi dari keluaran build Emscripten, bukan dari repo:

```
cmake --build build-web
mkdir -p site/play
cp build-web/index.html build-web/index.js build-web/index.wasm build-web/index.data site/play/
cp -r build-web/stream site/play/
```

Di CI langkah yang sama dijalankan setelah build web, lalu `site/` diunggah utuh. Bila `play/` kosong, halaman tetap jalan dan pemutar menampilkan pesan bahwa build belum ada.

## Diagram

Setelah mengubah kelas atau tabel di `tools/diagrams.py`:

```
python site/tools/diagrams.py
```

Skrip menulis ulang SVG di antara penanda di `index.html`.

## Uji lokal

```
cd site
python -m http.server 8798
```

Buka `http://127.0.0.1:8798/`. Konsol harus bersih pada muat pertama, dan tidak ada permintaan ke luar `127.0.0.1`.
