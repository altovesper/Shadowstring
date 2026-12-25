# Shadowstring: A Shadow-Puppet Metroidvania

Metroidvania dark fantasy yang bisa dimainkan langsung di browser.

Sang Dalang menggerakkan monster di negeri itu dengan benang bayang. Pahlawan memutus benang-benang itu satu per satu, dari Hutan Kelam sampai Menara Dalang. Ditulis dalam C++ dengan raylib, dikompilasi ke desktop dan WebAssembly. Aset memakai paket gratis berlisensi terbuka (CC0, CC BY, CC BY-SA, OFL).

Proyek [SCRIPTA Team](https://scripta.web.id).

## Status

Irisan yang bisa dimainkan (desktop dan web):

- **Perkemahan Bara** (2 ruang): perapian untuk istirahat (pulihkan nyawa, isi Bara, simpan, musuh kembali), lapak Peta tanpa NPC, gerbang Menara dan sumur ke Makam yang tertutup jujur dengan syaratnya.
- **Hutan Kelam** (6 ruang, `wood_01` sampai `wood_05` dan arena): mengajarkan lompat, combo, lalu Lesat; Goblin, Jamur Racun, Mata Terbang; benang merah sang dalang menggantung dari kanopi dengan potongan boneka gagal yang berayun saat disenggol, gagak yang terbang saat didekati, kunang-kunang, dan daun gugur; parit duri, dinding palsu, kantong Keping, dan Jimat di tebing `wood_02`.
- **Sang Penenung**, bos pertama, tiga fase dengan benang yang putus. Benang terikat ke tudung, bahu, dan tangannya per bingkai animasi (titik ikat diturunkan dari sprite oleh `tools/derive_boss_hooks.py`). Lima serangan: sapuan, kedip, rentetan, duri, dan Angkat: benang menariknya ke atas, lalu menjatuhkannya di tempatmu berdiri.
- **Gerak Pahlawan**: combo tiga tebasan di tanah (tebasan, balik, putaran), tebasan atas, tebasan bawah di udara yang memantul dari musuh, dan Lesat dua tahap sejak awal: Lesat pertama menembus musuh tanpa luka, Lesat kedua selama jedanya bisa terkena.
- **Musuh**: menoleh dulu saat melihatmu, mundur setelah menyerang, mondar-mandir saat menunggu; Mata Terbang mengelak bila kamu menebas ke arahnya.
- **Simpanan tiga slot**: format biner berversi dengan CRC32, cadangan, dan migrasi; berkas di desktop, IndexedDB (IDBFS) di web. Layar Pilih Catatan setelah judul.
- **Jeda dan Peta**: lanjutkan, peta (bentuk asli tiap ruang pada ketinggiannya, pintu, perapian, bos, posisi), pengaturan (kurangi gerak, guncangan, volume utama, musik, dan efek suara), keluar ke judul.
- **Suara**: efek digerakkan peristiwa (langkah pada bingkai kaki menapak, tebasan, kena, benang putus, perapian, gerbang), batas suara per jenis, musik per area dan bos dengan crossfade dan peredaman saat hit-stop. Di web memakai Web Audio sendiri; musik di-stream setelah bingkai pertama dan baru berbunyi setelah klik atau ketukan.
- **Huruf**: Cinzel (judul, nama bos), IM Fell English (teks), Silkscreen (HUD), dirasterisasi sendiri jadi atlas piksel tajam.
- **Dunia**: birai batu dengan tanah menggantung, batu dan akar di permukaan tanah, warna latar, cahaya kunci, dan penanda sendiri per ruang hutan (patung dan nisan, pohon berlumut dan sangkar, batang roboh, pilar gereja), petunjuk kamera dari data untuk parit duri `wood_03`.
- **Validator konten** sebagai uji ctest: keterjangkauan bertahap per kemampuan, bebas kunci mati, pintu dua arah, setiap aset punya baris lisensi di `assets/CREDITS.md`.
- **Web**: `?embed=1` untuk sematan (layar "Klik untuk bermain", jeda saat tab ditinggal), kontrol sentuh hanya di perangkat sentuh, diletakkan di margin samping bila cukup lebar (selain itu lebih kecil dan tembus pandang di sudut, mengikuti safe area); petunjuk di layar berganti jadi "Ketuk" dengan nama tombol sentuh.

Ukuran build web (MinSizeRel, 24 Des 2026): `index.wasm` 843.552 B, `index.data` 1.361.767 B (sprite, huruf, efek suara), `index.js` 188.283 B, `index.html` 7.513 B; muatan awal 2,40 MB (sekitar 1,39 MB dengan gzip). Tiga lagu (4,68 MB, Ogg Vorbis) diambil terpisah setelah bingkai pertama, jadi tidak menahan layar judul.

Uji: `ctest` menjalankan 73 kasus doctest dan validator konten. `tools/web_check.cjs` dan `tools/web_save_check.cjs` memeriksa konsol pada profil baru, jalan dari hub ke arena, simpan, muat ulang, dan lanjut. Tangkapan ada di [docs/showcase](docs/showcase/README.md).

Belum ada: area setelah Hutan Kelam (jalan ke sana tertutup dengan keterangan), Lompat Ganda dan Cengkeram, Jimat yang bisa dipasang, sprite perapian dari paket (api perapian dibuat dari partikel), dan pengaturan ulang tombol.

## Dokumen

| Berkas | Isi |
|---|---|
| [AGENTS.md](AGENTS.md) | Isi produk, aturan, tumpukan, dan urutan kerja |
| [docs/RISET_PASAR.md](docs/RISET_PASAR.md) | Masalah, sumber, pembanding, keputusan |
| [docs/FONDASI.md](docs/FONDASI.md) | Pilar, siklus main dan bos, kontrol, spesifikasi rasa main, aturan web |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | Diagram kelas, pola, kepemilikan objek, urutan update |
| [docs/ERD.md](docs/ERD.md) | Model data, tabel per entitas, aturan integritas |
| [docs/FLOW.md](docs/FLOW.md) | Alur layar, gerbang dunia, siklus bos |
| [docs/LORE.md](docs/LORE.md) | Kisah: prolog, sejarah Panggung, area, bos, akhir |
| [docs/LANDING_RESEARCH.md](docs/LANDING_RESEARCH.md) | Riset landing game dan keputusan desainnya |
| [site/README.md](site/README.md) | Landing page: struktur, build game, uji lokal |

## Lisensi

MIT
