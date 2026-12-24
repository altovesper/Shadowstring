# Fondasi Shadowstring

Diperbarui 23 Des 2026 setelah tema berganti ke dark fantasy (keputusan di `AGENTS.md`). Angka di dokumen ini adalah nilai awal untuk disetel saat uji main; nilai yang dipakai game disimpan sebagai data (`docs/ERD.md`) atau konstanta bernama di `src/` (`docs/ARCHITECTURE.md`), bukan angka lepas di kode.

**Satuan.** Logika berjalan 120 tick per detik, jadi **1 tick = 8,33 ms**. Resolusi internal **480 × 270 piksel**, diperbesar bilangan bulat (3× di 1440 px, 4× di 1920 px). Tile 16 × 16 piksel. Kecepatan dalam piksel internal per detik.

## 1. Posisi dan pilar desain

Shadowstring adalah metroidvania pendek (25 sampai 35 menit) yang bisa dimainkan di iframe portofolio. Kekuatannya bukan jumlah isi, tetapi **rasa main yang ketat dan satu gagasan visual yang diulang dengan disiplin**: monster yang digantung benang bayang.

1. **Benang yang terlihat.** Setiap bos tergantung pada benang bayang dari atas layar, satu benang per fase. Memutus fase berarti memutus benang: terdengar, terlihat, dan terasa (hit-stop terpanjang di game). Bingkai cerita memakai siluet di layar bercahaya.
2. **Gerak yang jujur.** Input dibaca tiap tick dengan buffer; coyote time dan jump buffer membuat lompatan bisa diandalkan. Hurtbox lebih kecil dari sprite. Kematian selalu terasa salah pemain, bukan salah kontrol.
3. **Bos yang bisa dibaca.** Setiap serangan bos punya telegraf yang jelas (bayangan membesar di latar, bunyi, kilat) dan jendela hukuman yang cukup untuk satu tebasan. Keduanya diperiksa otomatis saat build.
4. **Rasa penasaran.** Setiap area menampakkan jalan yang belum bisa dicapai sampai kemampuan yang tepat didapat; kembali ke sana selalu memberi hadiah.
5. **Sunyi lalu riuh.** Area tenang dengan musik pelan dan kabut, arena bos dengan cahaya yang berubah tiap fase.

## 2. Pemain

| Siapa | Konteks | Yang harus ia dapat |
|---|---|---|
| **Pengunjung portofolio** | Membuka iframe 2 sampai 5 menit dari laptop atau ponsel | Kontrol langsung dipahami, satu pertarungan, satu rahasia, kesan "ini serius". Lakon Ulang bisa langsung dicoba dari landing |
| **Penggemar genre** | Main sampai tamat, 25 sampai 35 menit, papan ketik atau gamepad | Bos yang adil, peta yang memuaskan, jimat yang mengubah gaya main, waktu terbaik di Lakon Ulang |
| **Perekrut teknis** | Membaca README, `docs/`, dan kode | Diagram kelas yang cocok dengan kode, ERD yang divalidasi, uji, angka kinerja dan ukuran build |

## 3. Siklus main

```
jelajah → temui musuh → tebas → dapat Bara dan Keping
      → pakai Bara untuk pulih → temukan Perapian (simpan, pulih, pasang Jimat)
      → kalahkan bos → dapat kemampuan → buka jalan lama yang tertutup
```

- **Bara** (sumber daya pulih): +1 per tebasan yang kena, maksimum 9 (+3 per Wadah Bara, ada 2). Tahan tombol pulih 0,75 detik (90 tick), habis 3 Bara, +1 HP. Pulih batal bila terkena pukulan.
- **Keping** (mata uang): jatuh dari musuh dan peti. Dipakai di Perapian hub untuk membeli Jimat dan Pecahan Hati.
- **HP**: awal 5, +1 per dua Pecahan Hati (ada 4, jadi maksimum 7).
- **Mati**: **Bayang** tertinggal di tempat mati membawa semua Keping. Pemain bangkit di Perapian terakhir dengan HP penuh dan Bara 0. Satu tebasan ke Bayang mengembalikan Keping. Mati lagi sebelum itu berarti Bayang lama hilang bersama Kepingnya; hanya ada satu Bayang per slot.
- **Perapian**: simpan, pulih penuh, isi ulang Bara, pasang Jimat, musuh biasa muncul kembali.

## 4. Siklus bos

Diagram lengkap ada di `docs/FLOW.md` bagian 3.

1. **Perapian dekat.** Setiap arena punya Perapian dengan jalan kaki kurang dari 10 detik ke pintu arena (aturan integritas di ERD). Mencoba lagi tidak boleh terasa sebagai hukuman.
2. **Masuk arena.** Pintu menutup, kamera terkunci ke batas arena. Benang bayang turun dari atas, jumlahnya sama dengan jumlah fase. Intro siluet di layar latar 2,5 detik; bisa dilewati setelah pertemuan pertama.
3. **Pilih serangan.** Dari daftar serangan fase aktif, dengan bobot, syarat jarak, dan larangan memakai serangan yang sama lebih dari dua kali berturut-turut.
4. **Telegraf.** Bayangan bos membesar di lapis latar, bunyi khas per serangan, kilat 2 tick pada sprite. Minimal 36 tick (300 ms) di fase 1 dan 24 tick (200 ms) di fase berikutnya, setelah skala kecepatan fase diterapkan.
5. **Aktif.** Hitbox menyala sesuai jendela di `attack_hitboxes`.
6. **Jendela hukuman.** Pemulihan + tambahan `punish_ticks`, minimal 30 tick (250 ms): cukup untuk satu tebasan (startup 6 + aktif 8 tick) ditambah waktu reaksi.
7. **Ganti fase.** Saat HP bos melewati ambang fase, satu benang putus: hit-stop 18 tick (150 ms), guncangan kuat, bos limbung 60 tick (0,5 detik) dan bisa dipukul bebas, lalu latar dan cahaya berganti ke backdrop fase baru dan serangan baru dibuka.
8. **Menang.** Benang terakhir putus, bos jatuh lunglai, gerak lambat 0,4× selama 90 tick, kemampuan diberikan dengan satu layar singkat, game disimpan, pintu terbuka.
9. **Kalah.** Bayang muncul tepat di dalam pintu arena (bukan di tengah), sehingga Keping bisa diambil kembali tanpa harus menang dulu.

| Bos | Area | Fase | Ciri per fase | Hadiah |
|---|---|---|---|---|
| **Sang Penenung** | Hutan Kelam | 3 | 1: tombak bayang dan lingkar duri. 2: menghilang lalu menebas dari belakang. 3: memanggil Mata Terbang yang ikut tergantung benang | Lesat |
| **Cacing Bara** (mini) | Rawa Busuk | 2 | 1: bola api melengkung dan terjangan. 2: genangan bara di lantai, bola api lebih cepat | Lompat Ganda |
| **Penjaga Makam** | Makam & Katedral | 3 | 1: sabetan sabit dan hujan tulang. 2: membangkitkan Kerangka. 3: katedral gelap, hanya cahaya di sekitar pemain | Cengkeram |
| **Sang Dalang** | Menara Dalang | 3 | 1: benang menyapu arena. 2: menggerakkan siluet bos-bos sebelumnya. 3: pindah ke layar latar sebagai siluet raksasa; tangannya menyerang ke lapis main, benangnya diputus langsung | Akhir cerita |

Sprite Pahlawan: Hero Knight (LuizMelo, CC0); animasi Lesat dari Hero Knight 2 (CC0). Sprite bos: Sang Penenung dari Evil Wizard 2, Cacing Bara dari Fire Worm yang diperbesar 2×, Penjaga Makam dari Evil Wizard 3 (ketiganya LuizMelo, CC0, diwarnai lewat shader palet). Sprite Sang Dalang dipilih kemudian; benang selalu digambar di kode.

## 5. Alur dunia

Graf ruang dan gerbang lengkap ada di `docs/FLOW.md` bagian 2.

| # | Area (`id`) | Sumber aset | Ruang | Musuh | Bos | Hadiah | Masuk lewat |
|---|---|---|---|---|---|---|---|
| 0 | **Perkemahan Bara** (`area.ember_camp`) | Tepi hutan Val_DeMar | 2 | - | - | Perapian, peta, pasang Jimat, toko Keping | Awal game |
| 1 | **Hutan Kelam** (`area.gloomwood`) | Val_DeMar Dark Forest, 5 lapis + lapis depan | 6 | Goblin, Jamur Racun, Mata Terbang | Sang Penenung | **Lesat** | Terbuka dari hub |
| 2 | **Rawa Busuk** (`area.rotmire`) | Tile rawa + Gotthicvania Swamp, diwarnai ulang, dipecah jadi 5 lapis | 5 | Lendir, Cacing Api, Tikus Rawa | Cacing Bara (mini) | **Lompat Ganda** | Jurang duri di Hutan, butuh Lesat |
| 3 | **Makam & Katedral** (`area.crypt`) | Gothicvania Cemetery, diwarnai ulang, +2 lapis | 6 | Kerangka, Arwah, Kelelawar, Peti Penipu | Penjaga Makam | **Cengkeram** | Tebing tinggi di Rawa, butuh Lompat Ganda |
| 4 | **Menara Dalang** (`area.spire`) | Gothicvania Town/kastel, diwarnai ulang | 5 | Varian elit (Kerangka, Goblin) | Sang Dalang | Akhir | Gerbang Menara di hub: tiga bos kalah + Cengkeram |

Jalan pintas: dari Makam, poros vertikal (butuh Cengkeram) naik ke Gerbang Menara di hub, sehingga dunia terasa melingkar. Rahasia yang menuntut kembali: batu gantung di tebing Hutan (Lesat) dan dinding di Rawa (Cengkeram) masing-masing menyimpan Jimat.

**Lakon Ulang** (pascatamat): keempat bos berurutan, HP penuh di awal, Bara diisi penuh di antara bos, pengatur waktu per bos. Terbuka setelah tamat di slot mana pun, dan selalu tersedia dari landing lewat `?mode=lakon-ulang` dengan semua kemampuan dan Jimat bawaan. Hasil disimpan di `boss_rush_runs`.

## 6. Kontrol

| Aksi | Papan ketik | Papan ketik alternatif | Gamepad | Sentuh |
|---|---|---|---|---|
| Gerak | A / D | ← / → | Stik kiri atau D-pad | Pad kiri |
| Lihat atas / bawah, arah tebasan | W / S | ↑ / ↓ | Stik kiri atas / bawah | Pad kiri atas / bawah |
| Lompat (tahan = lebih tinggi) | Spasi | Z | A (Cross) | Tombol besar kanan bawah |
| Tebas | J | X | X (Square) | Tombol kanan |
| Lesat | K atau Shift | C | RB atau RT | Tombol kanan atas |
| Pulih (tahan) | L | V | B (Circle), tahan | Tombol kecil di atas Tebas |
| Peta | Tab | M | Back / Select | Ikon pojok kanan atas |
| Jeda | Esc | P | Start | Ikon pojok kiri atas |

- Semua tombol bisa diatur ulang di Pengaturan. Tombol sentuh minimal 44 pt, tata letak kiri atau kanan, transparansi bisa diatur; tombol sentuh hanya muncul bila ada sentuhan pertama.
- Prompt di layar mengikuti perangkat terakhir yang dipakai (papan ketik, gamepad, atau sentuh).
- Gamepad lewat Gamepad API (web) dan GLFW (desktop) dengan pemetaan standar.

## 7. Spesifikasi rasa main

### 7.1 Gerak

| Parameter | Nilai | Catatan |
|---|---|---|
| Kecepatan lari | 150 px/s | Akselerasi penuh dalam 6 tick, berhenti dalam 4 tick |
| Kontrol di udara | 80% akselerasi darat | Arah bisa dibalik di udara |
| Kecepatan awal lompat | 330 px/s | Tinggi ± 49 px (3 tile) |
| Gravitasi naik / turun | 1.100 / 1.760 px/s² | Turun 1,6× lebih berat supaya lompatan tidak melayang |
| Puncak lompat | gravitasi 0,5× saat \|vy\| < 40 px/s dan tombol ditahan | Memberi waktu membidik di puncak |
| Potong lompatan | lepas tombol: vy × 0,45 | Tinggi lompatan bisa diatur |
| Kecepatan jatuh maks | 420 px/s | |
| **Coyote time** | **12 tick (100 ms)** | Masih bisa lompat setelah lewat tepi |
| **Jump buffer** | **16 tick (133 ms)** | Tekan lompat sebelum mendarat tetap dihitung |
| Buffer tebas / Lesat | 10 / 8 tick | |
| Koreksi sudut | 4 px | Kepala yang menyentuh tepi langit-langit digeser, bukan dihentikan |
| Lompat Ganda | 290 px/s, sekali per lompatan | Disegarkan saat mendarat atau menempel dinding |
| Lesat | 360 px/s selama 14 tick (± 42 px), gravitasi mati | Jeda 48 tick, sekali per di udara |
| Cengkeram | luncur 60 px/s; lompat dinding 220 px/s keluar + 300 px/s naik | Input ke arah dinding dikunci 10 tick; coyote dinding 8 tick |

### 7.2 Data bingkai serangan

Serangan terdiri dari **startup** (belum berbahaya), **aktif** (hitbox menyala), dan **pemulihan** (rentan). "Batal" adalah tick sejak awal serangan ketika pemulihan boleh dipotong dengan lompat atau Lesat. Semua nilai disimpan di tabel `attacks` dan `attack_hitboxes`.

**Pemain** (kerusakan 1, hit-stop 6 tick, dorongan 220 px/s kecuali disebut lain):

| Serangan (`id`) | Startup | Aktif | Pemulihan | Total | Batal | Catatan |
|---|---|---|---|---|---|---|
| Tebas (`attack.player.slash`) | 6 (50 ms) | 8 (67 ms) | 14 (117 ms) | 28 (233 ms) | 18 | Tebasan kedua dalam 12 tick menjadi Tebas lanjutan |
| Tebas lanjutan (`attack.player.slash_combo`) | 4 (33 ms) | 8 (67 ms) | 18 (150 ms) | 30 (250 ms) | 20 | |
| Tebas atas (`attack.player.slash_up`) | 6 | 8 | 16 | 30 | 18 | |
| Tebas udara (`attack.player.slash_air`) | 5 (42 ms) | 8 | 12 | 25 | 15 | Mendarat membatalkan pemulihan |
| Tebas bawah (`attack.player.slash_down`) | 5 | 10 (83 ms) | 10 | 25 | 15 | Kena: pantul ke atas 330 px/s |

**Musuh** (contoh):

| Serangan | Startup | Aktif | Pemulihan | Telegraf |
|---|---|---|---|---|
| `attack.goblin.slash` | 30 (250 ms) | 8 | 30 | kilat |
| `attack.skeleton.cleave` | 42 (350 ms) | 10 | 36 | kilat |
| `attack.mushroom.spore` | 36 (300 ms) | 6 | 40 | kilat, proyektil |
| `attack.flying_eye.dive` | 30 | 18 | 36 | bunyi |

**Bos** (Sang Penenung, contoh; total jendela hukuman = pemulihan + tambahan):

| Fase | Serangan | Startup | Aktif | Pemulihan + tambahan | Telegraf |
|---|---|---|---|---|---|
| 1 (100%) | `attack.hexer.shadow_spear` | 48 (400 ms) | 12 | 42 + 12 = 54 (450 ms) | bayangan membesar |
| 1 | `attack.hexer.thorn_ring` | 54 (450 ms) | 24 | 36 + 0 = 36 (300 ms) | cahaya di lantai |
| 2 (≤ 66%) | `attack.hexer.blink_strike` | 36 (300 ms) | 8 | 40 + 8 = 48 (400 ms) | bunyi + kilat |
| 3 (≤ 33%) | `attack.hexer.eye_swarm` | 60 (500 ms) | 6 | 48 + 0 = 48 | bayangan membesar |

Skala kecepatan fase (`boss_phases.speed_scale`) memperpendek startup; validator memeriksa hasilnya tetap di atas batas minimum telegraf (bagian 4).

### 7.3 Hitbox dan hurtbox

- **Terpisah dari sprite dan dari badan fisik.** Setiap aktor punya tiga kotak: `PhysicsBody` (tabrakan dengan tile), `Hurtbox` (bisa dipukul), dan nol atau lebih `Hitbox` (memukul) yang hanya menyala di jendela aktif.
- **Pemain dimaafkan.** Hurtbox pemain 10 × 22 px, lebih kecil dari figur Hero Knight yang tergambar (ukuran pasti diukur saat impor). Hitbox Tebas 36 × 20 px di depan badan, lebih lebar dari bilah yang tergambar.
- **Sekali kena per serangan.** Setiap serangan menyimpan daftar target yang sudah kena (`HitRegistry`), dikosongkan saat serangan baru dimulai, sehingga satu tebasan tidak memukul dua kali.
- **Tim.** Hitbox hanya mengenai hurtbox tim lain (pemain, musuh). Proyektil tertentu bisa ditangkis tebasan (`attacks.deflectable`).
- **Bertukar pukulan.** Bila hitbox pemain dan musuh mengenai di tick yang sama, keduanya berlaku. Pukulan pemain diproses lebih dulu, sehingga musuh yang mati di tick itu tidak memberi kerusakan.
- Mode debug (`F3`, hanya build pengembang) menggambar badan (putih), hurtbox (hijau), hitbox (merah), dan sensor (biru).

### 7.4 Hit-stop, dorongan, dan i-frame

| Kejadian | Hit-stop | Guncangan (trauma) | Lainnya |
|---|---|---|---|
| Pemain memukul musuh | 6 tick (50 ms) | 0,10 | Percikan 6 partikel, musuh berkilat terang 4 tick, pemain terdorong mundur 90 px/s di darat |
| Pukulan yang membunuh | 10 tick (83 ms) | 0,20 | Partikel kematian, Keping memancar |
| Pemain memukul bos | 4 tick (33 ms) | 0,08 | Bos tidak terdorong (tahan dorongan 1,0) |
| Pemain terkena | 10 tick (83 ms) | 0,35 | Dorongan 260 px/s menjauh + 200 px/s naik, kontrol terkunci 18 tick, tepi layar memerah |
| Benang putus (ganti fase) | 18 tick (150 ms) | 0,70 | Bos limbung 60 tick, latar berganti |
| Bos kalah | 30 tick (250 ms) | 0,80 | Gerak lambat 0,4× selama 90 tick |

- **Hit-stop** membekukan simulasi dunia (aktor, fisika, proyektil), tetapi kamera, guncangan, partikel, dan UI tetap berjalan. Hit-stop yang tumpang tindih memakai nilai terbesar, tidak dijumlah.
- **Dorongan musuh**: 220 px/s × (1 − `knockback_resist`), meluruh linear dalam 10 tick.
- **I-frame**: 120 tick (1,0 detik) setelah terkena, sprite berkedip 10 Hz (mode tanpa gerak: transparan 60% tanpa kedip). 60 tick setelah bangkit. Lesat tidak memberi i-frame kecuali dengan Jimat Langkah Kabut (12 tick).

### 7.5 Kamera

- **Zona mati** 24 × 40 px di sekitar pemain; kamera hanya bergerak bila pemain keluar dari zona itu.
- **Lookahead** 40 px ke arah hadap, dihaluskan eksponensial dengan waktu paruh 120 ms, sehingga berbalik arah tidak menyentak.
- **Lihat ke bawah** 48 px otomatis saat jatuh lebih cepat dari 300 px/s selama 12 tick; tahan atas atau bawah 0,4 detik saat diam untuk mengintip 64 px.
- **Batas**: dikunci ke batas ruang; di arena dikunci ke kotak arena.
- **Piksel utuh**: posisi kamera dibulatkan ke piksel internal saat render, termasuk setiap lapis paralaks, supaya pixel art tidak bergetar.
- **Guncangan** model trauma: geser = 6 px × trauma², derau 25 Hz dengan seed tetap, trauma meluruh 1,8 per detik, tanpa rotasi. Dikalikan `settings.shake_scale`; nol di mode tanpa gerak.
- **Transisi ruang**: layar menggeser 18 tick ke ruang baru; simulasi berhenti selama transisi.

### 7.6 Aksesibilitas gerak

- Mode tanpa gerak (`prefers-reduced-motion` di web, atau Pengaturan): tanpa guncangan, tanpa kilat layar penuh, kedip i-frame diganti transparan, gerak lambat diganti jeda singkat.
- Skala guncangan 0 sampai 100%. Teks UI minimal 8 px internal (24 px di 3×).

## 8. Visual dan audio

Arah visual, palet, dan tipografi ada di `docs/ART_DIRECTION.md` (dikerjakan terpisah). Yang ditetapkan di sini adalah aturan teknisnya:
- **Paralaks**: setiap backdrop minimal 5 lapis di belakang (faktor kedalaman < 1) dan 1 lapis depan (> 1) yang lewat di depan kamera; data di `parallax_layers`.
- **Shader** (GLSL ES 1.00): palet (LUT per area) yang menyatukan paket LuizMelo dan Gothicvania; cahaya dan kabut dengan kedip halus; kilat saat kena; siluet untuk bingkai cerita (sprite dan pelat wayang digambar hitam di depan layar bercahaya).
- **Benang bayang** digambar di kode sebagai kurva yang bergoyang dengan gerak bos, satu per fase, dan putus dengan partikel.
- **Audio**: efek Kenney dan Freesound CC0, musik Alexandr Zhelanov (CC BY 4.0) dengan lapis musik per fase bos. Audio baru mulai setelah klik pertama (aturan browser).

## 9. Aturan web

- **Ukuran**: unduhan awal ≤ 15 MB (wasm + data terkompresi); layar judul muncul < 3 detik di 4G. Musik area dimuat bertahap setelah layar judul.
- **Mulai**: layar "Klik untuk bermain" karena browser memblokir audio sebelum ada interaksi; klik juga meminta fokus papan ketik.
- **Mode sematan** `?embed=1`: tanpa margin, menyesuaikan ukuran iframe dengan skala bilangan bulat dan garis hitam, berhenti otomatis saat tab atau iframe kehilangan fokus (`visibilitychange`, `blur`), tombol layar penuh.
- **Mode landing** `?mode=lakon-ulang`: langsung ke Lakon Ulang tanpa slot simpanan. Bisa digabung dengan `?embed=1`.
- **Kontrol**: papan ketik, gamepad (Gamepad API), dan tombol sentuh untuk ponsel. Halaman mencegah gulir dan zoom saat game punya fokus.
- **Simpanan**: tiga slot di IndexedDB lewat IDBFS, ditulis saat beristirahat di Perapian, saat jeda, dan saat `visibilitychange`; tahan muat ulang halaman.
- **Kinerja**: 60 fps di laptop biasa; logika 120 Hz, gambar diinterpolasi; tidak ada alokasi memori di loop main setelah ruang dimuat.
- **Konsol bersih** pada muat pertama di profil baru (diuji dengan Chrome headless berprofil kosong).
- Setiap halaman publik menyebut bahwa ini proyek contoh SCRIPTA Team.

## 10. Bahasa dan glosarium

- Teks game dalam **bahasa Indonesia dan Inggris** (bisa dipilih), karena portofolio juga dibaca perekrut luar. Sapaan "kamu".
- Kalimat pendek dan muram untuk cerita; menu langsung ("Lanjutkan", "Slot 1", "Keluar ke judul").
- Nama di kode, data, dan commit dalam bahasa Inggris. Satu konsep satu kata:

| Konsep | UI (ID) | UI (EN) | Kode |
|---|---|---|---|
| Tokoh pemain | Pahlawan | Hero | `Player` |
| Musuh utama | Sang Dalang | the Puppeteer | `boss.puppeteer` |
| Benang pengendali bos | benang bayang | shadow string | `ShadowStrings` |
| Sumber daya pulih | Bara | Embers | `ember` |
| Mata uang | Keping | Shards | `shards` |
| Titik istirahat | Perapian | Campfire | `Campfire`, `campfire` |
| Yang tertinggal saat mati | Bayang | Shade | `Shade` |
| Peningkat yang dipasang | Jimat | Charm | `Charm`, `charms` |
| Peningkat HP | Pecahan Hati | Heart Shard | `heart_shard` |
| Peningkat Bara | Wadah Bara | Ember Vessel | `ember_vessel` |
| Serangan dasar | Tebas | Slash | `attack.player.slash` |
| Melesat | Lesat | Dash | `Dash`, `ability.dash` |
| Lompat kedua | Lompat Ganda | Double Jump | `DoubleJump`, `ability.double_jump` |
| Menempel dinding | Cengkeram | Wall Cling | `WallCling`, `ability.wall_cling` |
| Mode bos berurutan | Lakon Ulang | Encore | `BossRushScene`, `boss_rush_runs` |

## 11. Arsitektur

Rancangan OOP lengkap (diagram kelas, pola, kepemilikan, urutan update, diagram urutan satu pukulan, peta berkas) ada di `docs/ARCHITECTURE.md`. Model data dan aturan integritas ada di `docs/ERD.md`.
