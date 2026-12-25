# Shadowstring: A Shadow-Puppet Metroidvania

Game aksi-eksplorasi 2D (metroidvania) berlatar dark fantasy. **Sang Dalang** (the Puppeteer) memutus diri dari panggung tua dan kini menggerakkan monster di negeri itu dengan **benang bayang**. Pahlawan turun dari Perkemahan Bara untuk memutus benang-benang itu satu per satu, sampai ke menara tempat Sang Dalang memegang semuanya. Bingkai cerita (prolog, intro bos, akhir) ditampilkan sebagai siluet di depan layar bercahaya, seperti pertunjukan bayangan.

Deskripsi GitHub: *Shadowstring: A Shadow-Puppet Metroidvania. Cut the Puppeteer's shadow strings in a dark-fantasy realm. C++ and raylib, playable in the browser.*

Proyek SCRIPTA Team. Bahasa utama repo: **C++**. Standar bersama ada di `../AGENTS.md`.

> **Nama dikunci 22 Des 2026: Shadowstring** (satu kata), selalu dengan subjudul "A Shadow-Puppet Metroidvania". Tema berganti 23 Des 2026 (lihat keputusan di bawah); nama dan kaitnya tetap. Risiko kemiripan dengan game *Shadow Strings* dibahas di `docs/RISET_PASAR.md` bagian 4.

| Berkas | Isi |
|---|---|
| `docs/RISET_PASAR.md` | Acuan genre, pilihan teknologi, cek nama, perubahan tema |
| `docs/FONDASI.md` | Pilar desain, siklus main, siklus bos, alur dunia, kontrol, spesifikasi rasa main, aturan web, glosarium |
| `docs/ARCHITECTURE.md` | Rancangan OOP: diagram kelas, pola, kepemilikan objek, urutan update, diagram urutan satu pukulan, peta berkas `src/` |
| `docs/ERD.md` | Model data konten dan simpanan, tabel per entitas, aturan integritas saat build, baris menjadi objek |
| `docs/FLOW.md` | Alur layar, graf gerbang dunia dan kemampuan, siklus pertarungan bos |
| `docs/ART_DIRECTION.md` | Arah visual, palet, tipografi (dikerjakan terpisah) |
| `docs/brand/` | Logo dan identitas (dikerjakan terpisah) |

---

## 1. Tujuan

1. **Bisa dimainkan di browser** tanpa instal, termasuk disematkan di website portofolio (`scripta.web.id`). Ini syarat utama, bukan bonus.
2. **Terasa enak dalam 2 menit pertama**: kontrol responsif, pukulan bertenaga (hit-stop, percikan, guncangan kamera), satu rahasia kecil ditemukan.
3. **Satu gagasan visual yang kuat**: monster yang digantung benang bayang. Benang terlihat di setiap bos dan putus satu per fase; bingkai cerita berupa siluet di layar bercahaya.
4. **Bukti rekayasa**: arsitektur OOP yang terdokumentasi, ERD yang divalidasi saat build, loop waktu tetap, uji untuk logika inti.

## 2. Orisinalitas

Genrenya metroidvania (peta tersambung, kemampuan membuka area, pertarungan jarak dekat, titik istirahat, mengambil kembali yang tertinggal saat mati). **Cerita, nama tokoh, nama tempat, istilah, peta, kode, dan desain sistem buatan sendiri.** Sprite, latar, efek, suara, dan musik memakai paket gratis berlisensi terbuka (aturan aset di bagian 5) lalu disatukan dengan shader palet dan pencahayaan sendiri. Tidak meniru nama, UI, atau tata letak game tertentu; paket Gothicvania diwarnai ulang dan tata letak demonya tidak dipakai.

## 3. Isi irisan demo (vertical slice)

| Unsur | Jumlah | Rincian |
|---|---|---|
| Hub | 1 | **Perkemahan Bara** (2 ruang): perapian, peta, pasang jimat, Gerbang Menara |
| Area | 4 | **Hutan Kelam**, **Rawa Busuk**, **Makam & Katedral**, **Menara Dalang** |
| Ruang | 24 | Hub 2, Hutan 6, Rawa 5, Makam 6, Menara 5 (daftar di `docs/FLOW.md`) |
| Kemampuan | 3 | **Lesat** (`Dash`), **Lompat Ganda** (`DoubleJump`), **Cengkeram** (`WallCling`) |
| Musuh biasa | 10 jenis + 2 varian elit | Goblin, Jamur Racun, Mata Terbang, Lendir, Cacing Api, Tikus Rawa, Kerangka, Kelelawar, Peti Penipu, Arwah; elit di Menara |
| Bos | 3 + akhir | **Sang Penenung** (3 fase), **Cacing Bara** (mini, 2 fase), **Penjaga Makam** (3 fase), **Sang Dalang** (akhir, 3 fase) |
| Jimat | 6, slot 3 | Peningkat yang dipasang di perapian |
| Perapian | 6 | Satu di hub, satu di setiap area, dan setiap arena bos punya perapian dalam jarak kurang dari 10 detik |
| Mode pascatamat | 1 | **Lakon Ulang**: keempat bos berurutan dengan pengatur waktu, bisa dibuka langsung dari landing |
| Lama main | 25 sampai 35 menit | Lakon Ulang 6 sampai 10 menit |

Pemain: **Pahlawan**, sprite **Hero Knight** dari LuizMelo (CC0, itch.io), dengan animasi Lesat diambil dari **Hero Knight 2** (CC0). Dipilih pemilik proyek 23 Des 2026.

## 4. Tumpukan

| Bagian | Teknologi | Versi | Kenapa |
|---|---|---|---|
| Bahasa | C++20 | GCC 16.2 (MinGW-w64 UCRT), Clang lewat Emscripten 7.0.5 | `std::span`, `std::variant`, concepts, designated initializers; didukung Emscripten dan MinGW |
| Grafik, input, audio | raylib + raymath | 5.5 (dikunci; rilis terbaru 6.2, perpindahan ke 6.x ditunda sampai API-nya dicek) | Ringan, build web resmi lewat Emscripten, tanpa engine besar |
| Build | CMake + FetchContent + Ninja | CMake 4.4.4, Ninja 1.13.2 | Satu skrip untuk desktop (Windows, Linux) dan Web |
| Web | Emscripten → WebAssembly + WebGL | Emscripten 7.0.5 | Bisa dimainkan di iframe portofolio |
| Level | LDtk (MIT), ekspor JSON | dicek di tahap 0 | Editor ruang, entitas, dan tautan; dibaca `tools/content_build` |
| Data | nlohmann/json (MIT) | 3.12.0 | Membaca LDtk dan tabel konten saat build; game membaca biner ringkas |
| Shader | GLSL ES 1.00 | - | Jalan di WebGL1 dan WebGL2: palet, cahaya dan kabut, kilat kena, siluet |
| Uji | doctest (MIT) | 2.5.3 | Fisika, tabrakan, data bingkai, simpan-muat, uji putar ulang input |
| CI/CD | GitHub Actions | - | Build desktop + web, uji, deploy ke GitHub Pages; salinan ke `scripta.web.id/play/shadowstring` |

Versi dicek 23 Des 2026: tag rilis di repo resmi (`git ls-remote --tags` untuk raylib, nlohmann/json, doctest) dan versi alat yang terpasang (`cmake --version`, `ninja --version`, `gcc --version`, `emcc --version`). LDtk belum dipakai: irisan pertama membaca ruang dari JSON yang ditulis tangan dengan bentuk tabel `rooms` dan `entity_spawns`.

### 4.1 Fitur kompleks yang dipamerkan

1. **Pertarungan berbasis data bingkai**: startup, aktif, pemulihan, dan jendela hitbox per serangan disimpan sebagai data (`attacks`, `attack_hitboxes`), dipakai sama oleh pemain, musuh, dan bos.
2. **Bos tiga fase yang adil**: telegraf minimal dan jendela hukuman minimal diperiksa otomatis saat build, bukan hanya dirasakan saat uji main.
3. **Validator konten**: integritas referensi, pintu dua arah, keterjangkauan, dan bebas kunci mati diperiksa dengan penelusuran graf per urutan kemampuan; aset tanpa baris lisensi di `assets/CREDITS.md` menggagalkan build.
4. **Paralaks enam lapis atau lebih** dengan faktor kedalaman dari data, kabut, dan cahaya per fase bos.
5. **Loop waktu tetap 120 Hz** dengan render terinterpolasi, hit-stop yang membekukan simulasi tanpa membekukan kamera dan partikel.
6. **Uji putar ulang**: rekaman input deterministik diputar ulang di doctest untuk memastikan gerak dan pertarungan tidak berubah tanpa sengaja.
7. **Simpanan berversi** dengan CRC, migrasi berurutan, dan cadangan; di web lewat IDBFS.

## 5. Aturan aset (wajib)

- **Hanya aset gratis.** Paket berbayar tidak dipakai, termasuk yang berlisensi CC0 (Dark Knight 3, Fantasy Troll, 16x16 Dungeon Platformer).
- **Lisensi yang boleh: CC0, CC BY, CC BY-SA, OFL.** Aset NC, ND, "no redistribution", "free for commercial projects" tanpa nama lisensi, atau tanpa lisensi jelas tidak dipakai.
- **Tidak memakai aset yang dibuat dengan generator gambar atau yang halaman tokonya memberi label bantuan generatif** (contoh yang dikeluarkan: PVFX Foundry Thirteen).
- Setiap aset dicatat di `assets/CREDITS.md`: judul, pembuat, tautan halaman, baris lisensi yang dikutip persis, tanggal cek, dan perubahan yang kami buat (misalnya diwarnai ulang). Lisensi halaman OpenGameArt dicek ulang manual sebelum impor.
- Paket disimpan utuh di `assets/<paket>/`; turunan (warna ulang, lapis paralaks tambahan) di `assets/derived/`. Turunan dari aset CC BY-SA dirilis dengan CC BY-SA; kode tetap MIT.
- Sumber utama: karakter LuizMelo (CC0; Pahlawan dari Hero Knight dan Hero Knight 2), latar Val_DeMar Dark Forest 5 lapis (CC0), Gothicvania ansimuz salinan CC0 di OpenGameArt (diwarnai ulang), efek pimen Battle Effects dan Cutting and Healing (CC BY 4.0), Smoke Puff dan Kenney (CC0), suara Kenney dan Freesound CC0, musik Alexandr Zhelanov (CC BY 4.0), huruf OFL. Pelat wayang KITLV/Soelardi 1919 (CC BY 4.0) hanya untuk bingkai cerita, dengan atribusi.
- Rincian hasil validasi aset ada di catatan riset 23 Des 2026; ringkasannya dipindah ke `assets/CREDITS.md` saat impor.

## 6. Aturan web (wajib)

Ringkas; rinciannya di `docs/FONDASI.md` bagian 9.
- Unduhan awal ≤ 15 MB, layar judul < 3 detik di 4G, layar "Klik untuk bermain" sebelum audio.
- Mode sematan `?embed=1` dan mode `?mode=lakon-ulang` untuk landing.
- Papan ketik, gamepad, dan sentuh. Simpanan tiga slot di IndexedDB (IDBFS).
- 60 fps di laptop biasa; logika 120 Hz; konsol browser bersih pada muat pertama di profil baru.

## 7. Struktur repo

```
Shadowstring/
  src/
    core/        Game, FixedClock, SceneStack, EventBus, AssetCache, input dan perintah
    scenes/      Title, SlotSelect, World, Pause, Map, BossRush, Credits
    world/       WorldSim, Room, Tilemap, Backdrop, ParallaxLayer, CameraRig
    entities/    Entity, Actor, Player, Enemy, Boss, Projectile, Pickup, Campfire, Shade
    components/  PhysicsBody, Animator, Hitbox, Hurtbox, Health
    abilities/   Ability, Dash, DoubleJump, WallCling, AbilitySet
    fsm/         State, StateMachine, PlayerStates, EnemyStates, BossPhase
    combat/      CombatSystem, FrameData, HitStop
    factories/   RoomFactory, EntityFactory, BossFactory, AbilityFactory, AttackLibrary
    data/        ContentDb, SaveSystem, SaveCodec, migrasi
    fx/          ObjectPool, partikel, ScreenShake
    ui/          HUD, peta, menu
    platform/    desktop dan web (IDBFS, sematan)
  content/       proyek LDtk dan tabel JSON (sumber data konten)
  assets/        paket utuh, turunan, CREDITS.md
  shaders/       GLSL ES 1.00
  tools/         content_build: validasi + konversi ke biner
  web/           shell HTML, kontrol sentuh
  tests/
  docs/
```

Pemetaan kelas ke berkas ada di `docs/ARCHITECTURE.md` bagian 7.

## 8. Urutan kerja

| Tahap | Isi | Selesai bila |
|---|---|---|
| 0 | Pemilik menyetujui alur dunia; unduhan disetujui (Emscripten SDK, CMake, raylib, paket aset); impor aset + `assets/CREDITS.md`; cek versi | Aset terimpor dengan baris lisensi lengkap |
| 1 | Toolchain: jendela kosong di desktop **dan** web, CI build keduanya | Halaman Pages menampilkan layar "Klik untuk bermain" |
| 2 | Rasa gerak: lari, lompat dengan coyote time dan jump buffer, kamera dengan lookahead | Gerak terasa enak di satu ruang uji; uji putar ulang lulus |
| 3 | Paralaks 6 lapis + cahaya, kabut, shader palet | Tangkapan layar Hutan Kelam layak dipamerkan |
| 4 | Pertarungan: data bingkai, hitbox dan hurtbox, hit-stop, percikan, musuh pertama | Satu pertarungan terasa adil |
| 5 | Bos pertama (Sang Penenung) dengan benang, tiga fase, dan Bayang | Siklus bos dari `docs/FLOW.md` jalan penuh |
| 6 | Konten: 24 ruang, kemampuan, jimat, perapian, simpan-muat, peta, bos lain, Lakon Ulang | Bisa ditamatkan 25 sampai 35 menit; validator konten lulus |
| 7 | Landing (diagram OOP, ERD, demo paralaks, game tersemat), mode sematan, kontrol sentuh | Tertanam di portofolio, konsol bersih |
| 8 | README studi kasus, klip, showcase, rilis desktop | Lolos daftar periksa `../AGENTS.md` bagian 11 |

## Keputusan pemilik proyek

### 22 Des 2026: open source, paralaks, OOP

**Sepenuhnya open source.** Kode, alat, dan aset terbuka, untuk menunjukkan bahwa game sekelas komersial bisa dibuat dengan alat dan aset terbuka. Pustaka: raylib (zlib), nlohmann/json (MIT), doctest (MIT), LDtk (MIT). Alat: Krita, Inkscape, LibreSprite, Audacity, LMMS, jfxr; tidak memakai alat berbayar.

**Target kualitas visual setara metroidvania komersial**, dengan gaya dan isi sendiri: paralaks minimal 6 lapis per ruang (5 lapis latar + lapis depan), faktor kedalaman per lapis sebagai data level, kabut kedalaman, partikel debu cahaya, dan cahaya yang berkedip lewat shader.

**OOP sebagai yang dipamerkan**: diagram kelas di README dan `docs/ARCHITECTURE.md`, ERD berdampingan dengan penjelasan baris data menjadi objek lewat pabrik, enkapsulasi, pewarisan dangkal, polimorfisme lewat `update` dan `draw` virtual, komposisi untuk kemampuan, RAII untuk sumber daya raylib.

### 23 Des 2026: tema dark fantasy dengan aset gratis

- **Tema berganti dari wayang kulit ke dark fantasy Barat.** Alasan: tidak ada aset wayang beranimasi berlisensi terbuka, dan membuat semuanya sendiri tidak sebanding dengan target kualitas. Paket dark fantasy gratis tersedia lengkap (pemain, musuh, bos, latar 5 lapis, efek).
- **Nama dan kait tetap.** Sang Dalang menggerakkan monster dengan benang bayang; bingkai cerita berupa siluet di layar bercahaya, memakai pelat wayang KITLV (CC BY 4.0) sebagai dekor.
- **Aset**: opsi A (karakter LuizMelo + hutan Val_DeMar) sebagai keluarga utama, sebagian area dari opsi B (Gothicvania, salinan CC0, diwarnai ulang). Hanya aset gratis, lisensi CC0, CC BY, CC BY-SA, atau OFL, dicatat di `assets/CREDITS.md`; tanpa paket berbayar dan tanpa aset hasil generator gambar.
- **Irisan baru**: hub + 4 area, 24 ruang, 3 bos + bos akhir, mode Lakon Ulang. Kemampuan diganti nama (Lesat, Lompat Ganda, Cengkeram); istilah pedalangan lama (Sabet, Gapit, Rekat, Ukiran, Pelita, Pijar) tidak dipakai lagi.
- **Pahlawan memakai Hero Knight** (LuizMelo, CC0), dengan animasi Lesat dari Hero Knight 2 (CC0). Kandidat lain sempat dikumpulkan, tetapi pemilik proyek kembali ke pilihan awal.
- **Lesat sejak awal** (25 Des 2026, permintaan pemilik proyek): Sang Penenung terlalu berat tanpa Lesat. Lesat jadi dua tahap (tembus musuh, lalu satu lagi yang bisa terkena), Sang Penenung memberi Keping dan kartu cerita. Combo arah, AI musuh yang lebih hidup, serangan Angkat, dan kehidupan ruang (`world/Ambience`) ditambahkan di putaran yang sama.
