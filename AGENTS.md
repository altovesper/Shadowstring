# Shadowstring: A Shadow-Puppet Metroidvania

Game aksi-eksplorasi 2D (metroidvania) di dunia wayang kulit. Sebuah wayang kecil terputus dari tangan dalangnya ketika lampu blencong mulai padam. Ia turun ke balik kelir, dunia bayangan yang runtuh, untuk menyalakan lampu itu kembali.

Deskripsi GitHub: *Shadowstring: A Shadow-Puppet Metroidvania. A small wayang cut from its strings, in a world of fading lamps. C++ and raylib, playable in the browser.*

Proyek SCRIPTA Team. Bahasa utama repo: **C++**. Standar bersama ada di `../AGENTS.md`.

> **Nama dikunci 22 Des 2026: Shadowstring** (satu kata). Ditulis selalu sebagai satu kata dengan subjudul "A Shadow-Puppet Metroidvania", supaya tidak tertukar dengan game *Shadow Strings* (RPG 2.5D, hybrisgames). Lihat `docs/RISET_PASAR.md` bagian 4.

| Berkas | Isi |
|---|---|
| `docs/RISET_PASAR.md` | Acuan genre, game wayang yang sudah ada, pilihan teknologi, cek nama |
| `docs/FONDASI.md` | Pilar desain, dunia, kontrol, gaya visual, arsitektur, aturan web |
| `docs/ERD.md` | Model data konten dan data simpanan |

---

## 1. Tujuan

1. **Bisa dimainkan di browser** tanpa instal, termasuk disematkan di website portofolio (`scripta.web.id`) sebagai demo. Ini syarat utama, bukan bonus.
2. **Terasa enak dimainkan dalam 2 menit pertama**: kontrol responsif, pukulan bertenaga, satu rahasia kecil ditemukan.
3. **Gaya visual yang langsung dikenali**: siluet wayang kulit di depan kelir bercahaya lampu minyak.
4. **Kode C++ yang rapi** sebagai bukti rekayasa: loop waktu tetap, data terpisah dari kode, uji untuk logika inti.

## 2. Orisinalitas

Genrenya metroidvania (peta tersambung, kemampuan membuka area, pertarungan jarak dekat, titik istirahat, mengambil kembali yang tertinggal saat mati). **Tokoh, dunia, istilah, gambar, dan musik semuanya buatan sendiri.** Tidak meniru nama, tokoh, peta, atau tampilan game tertentu. Istilah di game ini berasal dari dunia pedalangan: *kelir, blencong, gapit, tuding, gunungan, debog*.

## 3. Isi irisan demo (vertical slice)

| Unsur | Jumlah |
|---|---|
| Area | 5 (Balik Kelir, Kotak Wayang, Lorong Blencong, Rawa Debog, Puncak Gunungan) |
| Ruang | sekitar 40 |
| Kemampuan | 3: **Sabet** (melesat), **Gapit** (lompat kedua), **Rekat** (menempel di dinding) |
| Musuh biasa | 6 jenis |
| Bos | 3: Buto Debog, Kelir Robek, Bayang Dalang |
| Ukiran (peningkat yang dipasang) | 8, dengan 3 slot |
| Pelita (titik istirahat) | 6 |
| Lama main | 30 sampai 45 menit |

## 4. Tumpukan

| Lapisan | Pilihan |
|---|---|
| Bahasa | C++20 |
| Pustaka | raylib 5.5 (grafik, input, audio), raymath; tanpa engine besar |
| Build | CMake + vcpkg/FetchContent; target desktop (Windows, Linux) dan **Web (Emscripten → WebAssembly + WebGL)** |
| Level | Editor **LDtk** (MIT), diekspor JSON, dibaca dengan `nlohmann/json` saat build menjadi format biner ringkas |
| Gambar | Siluet digambar sendiri sebagai vektor/PNG, ditambah shader cahaya lampu (GLSL ES 1.0 agar jalan di WebGL1/2) |
| Suara | Efek dibuat sendiri (jfxr/sfxr), musik gamelan sintetis buatan sendiri; tanpa aset berlisensi pihak lain kecuali disetujui |
| Uji | doctest untuk fisika, tabrakan, simpan-muat; uji asap build web di CI |
| CI/CD | GitHub Actions: build desktop + web, deploy web ke GitHub Pages; salinan ke `scripta.web.id/play/shadowstring` |

## 5. Aturan web (wajib)

- Ukuran unduhan awal ≤ 15 MB, layar judul muncul < 3 detik di koneksi 4G.
- Layar mulai "Klik untuk bermain" (browser memblokir audio sebelum ada interaksi).
- Mode sematan `?embed=1`: tanpa margin, otomatis menyesuaikan ukuran iframe, berhenti saat tab/iframe kehilangan fokus, tombol layar penuh.
- Kontrol: papan ketik, gamepad (Gamepad API), dan tombol sentuh di layar untuk ponsel.
- Simpanan di IndexedDB (IDBFS), tiga slot, tahan muat ulang halaman.
- 60 fps di laptop biasa; logika berjalan pada langkah tetap 120 Hz, gambar diinterpolasi.
- Konsol browser bersih saat muat pertama.

## 6. Struktur repo

```
Shadowstring/
  src/
    core/       loop waktu tetap, input, kamera, audio
    world/      ruang, tile, tabrakan, transisi
    actors/     pemain, musuh, bos
    systems/    pertarungan, kemampuan, ukiran, simpan
    ui/         HUD, peta, menu
  assets/       gambar, suara, level LDtk (sumber)
  tools/        pengubah LDtk → biner
  web/          shell HTML, kontrol sentuh, mode sematan
  tests/
  docs/
```

## 7. Urutan kerja

| Tahap | Isi | Selesai bila |
|---|---|---|
| 0 | Pasang CMake, Emscripten, raylib; jendela kosong di desktop **dan** web; CI build keduanya | Halaman Pages menampilkan layar mulai |
| 1 | Gerak inti: lari, lompat dengan *coyote time* dan *jump buffer*, kamera | Gerak terasa enak di satu ruang uji |
| 2 | Tabrakan tile + LDtk + transisi ruang | Bisa berjalan melewati 5 ruang |
| 3 | Pertarungan: tuding (serang), kena-pukul, Pijar untuk memulihkan diri, musuh pertama | Satu pertarungan terasa adil |
| 4 | Gaya visual: siluet, kelir bercahaya, shader blencong, partikel | Tangkapan layar sudah layak dipamerkan |
| 5 | Kemampuan, peta, pelita, simpan-muat, bayangan yang tertinggal saat mati | Siklus mati-ambil kembali jalan |
| 6 | Isi 5 area, 3 bos, ukiran, suara dan musik | Bisa ditamatkan 30 sampai 45 menit |
| 7 | Brand, mode sematan, kontrol sentuh, rilis desktop di Releases | Tertanam di portofolio, konsol bersih |
| 8 | README studi kasus, trailer pendek, showcase | Setara Jajanin |

## Keputusan pemilik proyek (22 Des 2026)

**Sepenuhnya open source.** Kode, alat, dan aset harus terbuka, untuk menunjukkan bahwa game sekelas game komersial bisa dibuat dengan alat dan aset terbuka.
- Pustaka: raylib (zlib), nlohmann/json (MIT), doctest (MIT), LDtk (MIT).
- Alat gambar dan suara: Krita, Inkscape, LibreSprite, Audacity, LMMS, jfxr. Tidak memakai alat berbayar.
- Aset pihak lain hanya berlisensi CC0, CC BY, atau OFL (OpenGameArt, Kenney, itch.io bagian gratis berlisensi jelas). Setiap aset dicatat di `assets/CREDITS.md` (judul, pembuat, tautan, lisensi). Aset NC, "no redistribution", atau tanpa lisensi jelas tidak dipakai.
- Sebelum membangun, kumpulkan dulu papan acuan desain (palet, siluet, tipografi judul) dari sumber terbuka dan catat di `docs/ART_DIRECTION.md`.

**Target kualitas visual setara metroidvania komersial**, dengan gaya dan isi sendiri (tidak meniru game tertentu):
- **Paralaks berlapis banyak**: minimal 6 lapis per ruang (langit/cahaya jauh, siluet jauh, siluet tengah, dinding belakang, lapis main, lapis depan yang lewat di depan kamera). Lapis jauh bergerak lebih lambat, lapis depan lebih cepat; faktor kedalaman per lapis disimpan sebagai data level.
- Kabut kedalaman, partikel debu cahaya, dan cahaya blencong yang berkedip lewat shader, supaya dunia terasa dalam dan hidup.

**OOP sebagai yang dipamerkan.** Arsitektur berorientasi objek ditunjukkan sejak awal README:
- Diagram kelas (Mermaid) di bagian atas README: `Game`, `Scene`, `Room`, `Entity` sebagai kelas dasar, turunan `Player`, `Enemy`, `Boss`, komponen kemampuan (`Ability` → `Sabet`, `Gapit`, `Rekat`), `ParallaxLayer`, `SaveSystem`.
- ERD di `docs/ERD.md` ditampilkan berdampingan, dengan penjelasan bagaimana data level dan data simpanan dimuat menjadi objek (misalnya baris `enemy_spawns` menjadi objek `Enemy` lewat pabrik).
- Prinsip yang ditunjukkan dengan contoh nyata di kode: enkapsulasi, pewarisan yang dangkal, polimorfisme lewat fungsi virtual `update` dan `draw`, komposisi untuk kemampuan, RAII untuk sumber daya raylib.
