# Showcase: hub, Hutan Kelam, simpanan, dan bos Sang Penenung

Tangkapan dari build WebAssembly (`build-web/`) di Chromium tanpa kepala dengan profil baru, 1440 × 900, skala bilangan bulat 3× dari kanvas internal 480 × 270. Diambil ulang 24 Des 2026 dengan `tools/web_check.cjs` (pertarungan dan lompatan kini di `room.wood_04`, karena perapian ruang gerbang berdiri di depan pintu arena); bagian bos memuat `index.html?room=room.wood_arena&dev`, dan F6 (hanya dengan `dev`) menutup fase lewat jalur kerusakan biasa.

| Berkas | Isi |
|---|---|
| `engine-title.png` | Layar judul: lapis Hutan Kelam bergeser pelan, nama dalam Cinzel digantung dua benang crimson, ajakan dalam Silkscreen |
| `engine-world.png` | Ruang gerbang `room.wood_05` di build web: perapian di undakan tanah, sisa tembok batu di bawahnya, Jamur Racun di kiri |
| `engine-combat.png` | Tebasan kena Goblin di `room.wood_04`: busur tipis meruncing, kilat putih, percikan, hit-stop |
| `engine-jump.png` | Lompat penuh ke bukit rumput `room.wood_04`, Goblin kedua menunggu di atas |
| `engine-debug.png` | Lapisan debug F1: badan (putih), hurtbox (hijau), hitbox aktif (merah), jangkauan aggro (biru), angka bingkai dan buffer input |
| `boss-intro.png` | Kartu kelir Sang Penenung: siluet di layar kelir, nama dalam Cinzel, julukan dalam IM Fell |
| `boss-string-cut.png` | Benang pertama putus: bilah nyawa turun satu ruas, ujung atas terpental |
| `boss-phase2.png` | Fase 2: lampu kunci lebih redup, tiga bola bayang ditembakkan ke arah pahlawan |
| `boss-defeat.png` | Benang terakhir putus: wayang jatuh lepas dari tongkatnya dalam cahaya fase 3, bilah nyawa terkuras |
| `boss-reward.png` | Setelah bos jatuh: bola cahaya berisi Lesat di lantai arena |
| `engine-dash.png` | Lesat di arena setelah Sang Penenung jatuh, dengan bayangan sisa (build desktop, skrip papan ketik, 1440 × 810) |

## Hub, hutan, dan simpanan

Diambil dengan `tools/web_save_check.cjs` (profil baru, satu konteks peramban agar IndexedDB bertahan saat halaman dimuat ulang). Ruang perkemahan dan hutan diambil ulang 24 Des 2026 dari build desktop yang memutar rute rekaman `tests/routes/forward.txt` (input papan ketik saja, sama dengan yang diputar `tests/test_traversal.cpp`), `--dev`, 1440 × 810 (tepat 3×), dengan perender yang sama dengan web.

| Berkas | Isi |
|---|---|
| `slot-select.png` | Pilih Catatan pada profil baru: tiga slot kosong, pahlawan berlutut di perapian kayu dengan api partikel |
| `hub.png` | Perkemahan Bara: bangku dari batang kayu, lingkar batu perapian, peti, gerobak bermuatan karung dan tong, panji bara, tenda besar dengan lampu di dalam; petunjuk Istirahat dalam huruf piksel di atas api |
| `camp-gate.png` | `room.camp_02`: gerbang Menara berkisi benang crimson, lampu bertiang dengan genangan cahaya di tanah, gerobak dan peti; petunjuk menyebut syaratnya, bukan pintu rusak |
| `forest-wood01.png` | Ruang pertama hutan: bukit kecil bertingkat dengan nisan dan patung, Goblin menjaga di atasnya; tanah di bawah lantai tenggelam ke gelap dengan akar, bukan pola berulang |
| `forest-wood01-hollow.png` | Dari lempeng batu bergantung rantai ke bibir tebing, lalu menembus dinding palsu ke ceruk berisi Kantong Keping |
| `forest-wood02.png` | Undakan tanah bersudut aus naik ke tebing di atas jurang duri; sisi tebing makin gelap ke bawah dengan tepi yang tetap terkena cahaya, lempeng batu digantung rantai dari kanopi |
| `forest-wood03-pit.png` | Masuk dari tebing kiri: sisa tiang jembatan berabad-abad di jurang duri, tinggi dan lebarnya berbeda, puncak sebagian runtuh dengan sisa balok, bata hilang, retak, lumut dan sulur |
| `forest-wood03.png` | Batang pohon tumbang melintang di atas dua tiang, jalan paling aman menyeberangi jurang |
| `forest-wood04.png` | Jalan batu tua keluar dari tebing, ditopang tiang batu sehingga ceruk di bawahnya terbaca sebagai lorong; Kantong Keping kedua di lempeng batu bergantung rantai (hanya dengan Lesat) |
| `forest-wood05.png` | Ruang gerbang: tangga batu runtuh naik ke undakan perapian sebelum arena |
| `map.png` | Peta setelah berjalan ke ruang gerbang: bentuk asli tiap ruang pada ketinggiannya, perkemahan bernada bara, perapian, posisi pahlawan |
| `slot-select-saved.png` | Setelah memuat ulang halaman: Catatan 1 berisi tempat, tanggal simpan dan persen, Keping, lama main |
| `embed-play.png` | `?embed=1` di 960 × 540: layar kelir "Klik untuk bermain" sebelum apa pun sampai ke game. Dengan `?embed=1&autostart=1` (halaman induk sudah meminta klik sendiri sebelum membuat iframe) lapisan ini dilewati; suara langsung menyala bila peramban mengizinkan, kalau tidak setelah tombol atau ketukan pertama di dalam bingkai |
| `embed-play-touch.png` | Sama, di ponsel (844 × 390, sentuh): "Ketuk untuk bermain" |
| `touch-controls.png` | Kontrol sentuh di 844 × 390, hanya muncul di perangkat sentuh; margin samping sempit, jadi tombol lebih kecil dan tembus pandang di sudut; tombol Kanan sedang ditekan |
| `touch-prompt.png` | Di ponsel petunjuk berbunyi "Ketuk ▲ Istirahat", memakai lambang tombol sentuh yang sama |

Hasil jalan `tools/web_save_check.cjs` (24 Des 2026): slot 1 baru di `room.camp_01`, istirahat dan simpan, lintas `wood_01` sampai `wood_05`, istirahat di perapian gerbang, masuk `room.wood_arena`, muat ulang halaman, lanjutkan slot 1: pahlawan bangun di `room.wood_05`. Konsol bersih di semua halaman (desktop, ponsel, sematan); 10 tombol sentuh di ponsel, 0 di desktop; lapisan sematan hilang saat diklik dan kembali saat jendela kehilangan fokus.

Suara diperiksa lewat `window.__shadowaudio`: setelah klik, `ready` bernilai benar, trek mengikuti area atau bos, dan konsol tetap bersih (tanpa peringatan ScriptProcessorNode, karena web memakai Web Audio sendiri).

Belum ada: sprite perapian dari paket aset (api di Pilih Catatan dan di ruang dibuat dari partikel). Gambar bos (`boss-*.png`) masih dari putaran sebelumnya: di build web pengaturan waktu F6 tidak selalu menghabisi bos dalam skrip, jadi bidikan Lesat diambil dari build desktop.
