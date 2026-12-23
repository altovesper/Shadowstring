# Showcase: hub, Hutan Kelam, simpanan, dan bos Sang Penenung

Tangkapan dari build WebAssembly (`build-web/`) di Chromium tanpa kepala dengan profil baru, 1440 × 900, skala bilangan bulat 3× dari kanvas internal 480 × 270. Diambil ulang dengan `tools/web_check.cjs`; bagian bos memuat `index.html?room=room.wood_arena&dev`, dan F6 (hanya dengan `dev`) menutup fase lewat jalur kerusakan biasa.

| Berkas | Isi |
|---|---|
| `engine-title.png` | Layar judul: lapis Hutan Kelam bergeser pelan, nama digantung dua benang crimson |
| `engine-world.png` | Ruang gerbang `room.wood_05` saat masuk: perapian, nama area, enam lapis paralaks, kabut, rumput |
| `engine-combat.png` | Tebasan kena Goblin: busur tipis meruncing, kilat putih, percikan, hit-stop |
| `engine-jump.png` | Lompat di atas tangga batu, Jamur Racun di kanan |
| `engine-debug.png` | Lapisan debug F1: badan (putih), hurtbox (hijau), hitbox aktif (merah), jangkauan aggro (biru), angka bingkai dan buffer input |
| `boss-intro.png` | Kartu kelir Sang Penenung setelah ia diturunkan dari benangnya; pintu arena tertutup benang |
| `boss-string-cut.png` | Benang pertama putus: hit-stop 18 tik, percikan di titik putus, ujung atas terpental |
| `boss-phase2.png` | Fase 2: lampu kunci lebih redup, tiga bola bayang ditembakkan ke arah pahlawan |
| `boss-defeat.png` | Benang terakhir putus dalam gerak lambat, cahaya crimson fase 3, bilah nyawa terkuras |
| `boss-reward.png` | Kartu kemampuan baru: Lesat |
| `engine-dash.png` | Lesat (didapat dari Sang Penenung) dengan bayangan sisa |

## Hub, hutan, dan simpanan

Diambil dengan `tools/web_save_check.cjs` (profil baru, satu konteks peramban agar IndexedDB bertahan saat halaman dimuat ulang) dan, untuk ruang hutan, `index.html?dev&room=<ruang>` di 1440 × 810 (tepat 3×).

| Berkas | Isi |
|---|---|
| `slot-select.png` | Pilih Catatan pada profil baru: tiga slot kosong, perapian dan pahlawan beristirahat di kanan |
| `hub.png` | Istirahat di perapian Perkemahan Bara: pose duduk, cahaya hangat, baris "Disimpan" |
| `camp-gate.png` | `room.camp_02`: gerbang Menara berkisi benang crimson dan sumur berjaring; petunjuk menyebut syaratnya, bukan pintu rusak |
| `forest-wood01.png` | Ruang pertama hutan: batang roboh, Goblin, papan arah |
| `forest-wood02.png` | Tebing bertingkat; Jimat ada di birai kiri atas, Mata Terbang berjaga |
| `forest-wood03.png` | Pilar di atas parit duri (ujung crimson) |
| `forest-wood04.png` | Dataran dan celah duri dengan kantong Keping di ujung terowongan |
| `map.png` | Peta setelah berjalan ke ruang gerbang: ruang yang didatangi, pintu, perapian, posisi pahlawan |
| `slot-select-saved.png` | Setelah memuat ulang halaman: Catatan 1 berisi tempat, persen, Keping, lama main, dan tanggal simpan |
| `embed-play.png` | `?embed=1` di 960 × 540: layar kelir "Klik untuk bermain" sebelum apa pun sampai ke game |
| `embed-play-touch.png` | Sama, di ponsel (844 × 390, sentuh): "Ketuk untuk bermain" |
| `touch-controls.png` | Kontrol sentuh di 844 × 390, hanya muncul di perangkat sentuh; tombol Kanan sedang ditekan |

Hasil jalan `tools/web_save_check.cjs` (23 Des 2026): slot 1 baru di `room.camp_01`, istirahat dan simpan, lintas `wood_01` sampai `wood_05`, istirahat di perapian gerbang, masuk `room.wood_arena`, muat ulang halaman, lanjutkan slot 1: pahlawan bangun di `room.wood_05`. Konsol bersih di semua halaman (desktop, ponsel, sematan); 10 tombol sentuh di ponsel, 0 di desktop; lapisan sematan hilang saat diklik dan kembali saat jendela kehilangan fokus.

Belum ada: huruf tampilan (Cinzel, Silkscreen) dan suara. Teks memakai huruf bawaan raylib lewat satu titik tukar (`src/ui/Text.cpp`, `kFaces`) sampai berkas huruf OFL ditambahkan.
