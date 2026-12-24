# Shadowstring: A Shadow-Puppet Metroidvania

Metroidvania dark fantasy yang bisa dimainkan langsung di browser.

Sang Dalang menggerakkan monster di negeri itu dengan benang bayang. Pahlawan memutus benang-benang itu satu per satu, dari Hutan Kelam sampai Menara Dalang. Ditulis dalam C++ dengan raylib, dikompilasi ke desktop dan WebAssembly. Aset memakai paket gratis berlisensi terbuka (CC0, CC BY, CC BY-SA, OFL).

Proyek [SCRIPTA Team](https://scripta.web.id).

## Status

Irisan yang bisa dimainkan (desktop dan web):

- **Perkemahan Bara** (2 ruang): perapian untuk istirahat (pulihkan nyawa, isi Bara, simpan, musuh kembali), lapak Peta tanpa NPC, gerbang Menara dan sumur ke Makam yang tertutup jujur dengan syaratnya.
- **Hutan Kelam** (6 ruang, `wood_01` sampai `wood_05` dan arena): mengajarkan lompat, bertarung, lalu Lesat; Goblin, Jamur Racun, Mata Terbang; parit duri, dinding palsu, kantong Keping, dan Jimat di tebing `wood_02`.
- **Sang Penenung**, bos pertama, tiga fase dengan benang yang putus, hadiah Lesat.
- **Simpanan tiga slot**: format biner berversi dengan CRC32, cadangan, dan migrasi; berkas di desktop, IndexedDB (IDBFS) di web. Layar Pilih Catatan setelah judul.
- **Jeda dan Peta**: lanjutkan, peta (ruang yang didatangi, pintu, perapian, bos, posisi), pengaturan (kurangi gerak, guncangan, volume), keluar ke judul.
- **Validator konten** sebagai uji ctest: keterjangkauan bertahap per kemampuan, bebas kunci mati, pintu dua arah, setiap aset punya baris lisensi di `assets/CREDITS.md`.
- **Web**: `?embed=1` untuk sematan (layar "Klik untuk bermain", jeda saat tab ditinggal), kontrol sentuh hanya di perangkat sentuh.

Ukuran build web (MinSizeRel, 23 Des 2026): `index.wasm` 696.319 B, `index.data` 279.235 B, `index.js` 179.466 B, `index.html` 6.002 B; total 1,11 MB (sekitar 550 KB dengan gzip).

Uji: `ctest` menjalankan 55 kasus doctest (285 asersi) dan validator konten. `tools/web_check.cjs` dan `tools/web_save_check.cjs` memeriksa konsol pada profil baru, jalan dari hub ke arena, simpan, muat ulang, dan lanjut. Tangkapan ada di [docs/showcase](docs/showcase/README.md).

Belum ada: area setelah Hutan Kelam (jalan ke sana tertutup dengan keterangan), Lompat Ganda dan Cengkeram, Jimat yang bisa dipasang, suara, dan huruf tampilan.

## Dokumen

| Berkas | Isi |
|---|---|
| [AGENTS.md](AGENTS.md) | Isi produk, aturan, tumpukan, dan urutan kerja |
| [docs/RISET_PASAR.md](docs/RISET_PASAR.md) | Masalah, sumber, pembanding, keputusan |
| [docs/FONDASI.md](docs/FONDASI.md) | Pilar, siklus main dan bos, kontrol, spesifikasi rasa main, aturan web |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | Diagram kelas, pola, kepemilikan objek, urutan update |
| [docs/ERD.md](docs/ERD.md) | Model data, tabel per entitas, aturan integritas |
| [docs/FLOW.md](docs/FLOW.md) | Alur layar, gerbang dunia, siklus bos |

## Lisensi

MIT
