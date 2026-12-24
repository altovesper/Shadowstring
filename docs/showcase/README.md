# Showcase: irisan mesin pertama dan bos Sang Penenung

Tangkapan dari build WebAssembly (`build-web/`) di Chromium tanpa kepala dengan profil baru, 1440 × 900, skala bilangan bulat 3× dari kanvas internal 480 × 270. Diambil ulang dengan `tools/web_check.cjs`; bagian bos memuat `index.html?room=room.wood_arena&dev`, dan F6 (hanya dengan `dev`) menutup fase lewat jalur kerusakan biasa.

| Berkas | Isi |
|---|---|
| `engine-title.png` | Layar judul: lapis Hutan Kelam bergeser pelan, nama digantung dua benang crimson |
| `engine-world.png` | Ruang `room.wood_01` saat masuk: perapian, nama area, enam lapis paralaks, kabut, rumput |
| `engine-combat.png` | Tebasan kena Goblin: busur tipis meruncing, kilat putih, percikan, hit-stop |
| `engine-jump.png` | Lompat di atas tangga batu, Jamur Racun di kanan |
| `engine-debug.png` | Lapisan debug F1: badan (putih), hurtbox (hijau), hitbox aktif (merah), jangkauan aggro (biru), angka bingkai dan buffer input |
| `boss-intro.png` | Kartu kelir Sang Penenung setelah ia diturunkan dari benangnya; pintu arena tertutup benang |
| `boss-string-cut.png` | Benang pertama putus: hit-stop 18 tik, percikan di titik putus, ujung atas terpental |
| `boss-phase2.png` | Fase 2: lampu kunci lebih redup, tiga bola bayang ditembakkan ke arah pahlawan |
| `boss-defeat.png` | Benang terakhir putus dalam gerak lambat, cahaya crimson fase 3, bilah nyawa terkuras |
| `boss-reward.png` | Kartu kemampuan baru: Lesat |
| `engine-dash.png` | Lesat (didapat dari Sang Penenung) dengan bayangan sisa |

Belum ada: huruf tampilan (Cinzel, Silkscreen) dan suara. Teks memakai huruf bawaan raylib lewat satu titik tukar (`src/ui/Text.cpp`, `kFaces`) sampai berkas huruf OFL ditambahkan.
