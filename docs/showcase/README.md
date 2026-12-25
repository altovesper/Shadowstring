# Showcase: game dan landing

Tangkapan dari build WebAssembly (`build-web/`) di Chromium tanpa kepala dengan profil baru, 1440 × 900, skala bilangan bulat 3× dari kanvas internal 480 × 270. Diambil ulang 24 Des 2026 dengan `tools/web_check.cjs` (pertarungan dan lompatan kini di `room.wood_04`, karena perapian ruang gerbang berdiri di depan pintu arena); bagian bos memuat `index.html?room=room.wood_arena&dev`, dan F6 (hanya dengan `dev`) menutup fase lewat jalur kerusakan biasa.

| Berkas | Isi |
|---|---|
| `engine-title.png` | Layar judul: lapis Hutan Kelam bergeser pelan, nama dalam Cinzel digantung dua benang crimson, ajakan dalam Silkscreen |
| `engine-world.png` | Ruang gerbang `room.wood_05` di build web: perapian di undakan tanah, sisa tembok batu di bawahnya, Jamur Racun di kiri |
| `engine-combat.png` | Tebasan kena Goblin di `room.wood_04`: busur tipis meruncing, kilat putih, percikan, hit-stop |
| `engine-jump.png` | Lompat penuh ke bukit rumput `room.wood_04`, Goblin kedua menunggu di atas |
| `engine-debug.png` | Lapisan debug F1: badan (putih), hurtbox (hijau), hitbox aktif (merah), jangkauan aggro (biru), angka bingkai dan buffer input |
| `boss-intro.png` | Kartu kelir Sang Penenung: siluet di layar kelir, tiga benang terikat di tangan, tudung, dan punggung (diambil ulang 25 Des 2026, build desktop dengan `--script`) |
| `boss-hoist.png` | Serangan Angkat: benang menarik Sang Penenung ke atas sebelum menjatuhkannya di tempat pahlawan berdiri |
| `boss-phase3.png` | Fase 3: bola bayang beruntun ke arah pahlawan |
| `boss-string-cut.png` | Benang pertama putus: bilah nyawa turun satu ruas, ujung atas terpental |
| `boss-phase2.png` | Fase 2: dua bayang bermata merah menerjang pahlawan, tepi layar memerah saat terkena (diambil ulang 25 Des 2026) |
| `boss-defeat.png` | Benang terakhir putus: wayang jatuh lepas dari tongkatnya dalam cahaya fase 3, bilah nyawa terkuras |
| `boss-reward.png` | Tangkapan lama (24 Des 2026): bola cahaya berisi Lesat. Sejak 25 Des 2026 Lesat dimiliki sejak awal dan bos memberi kartu cerita |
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

## Landing

Tangkapan layar landing (`site/`), diambil 24 Des 2026 dengan Chromium headless berprofil baru lewat Playwright, dari `python -m http.server 8798 --directory site` dengan build web game di `site/play/`.

### Hero

| Berkas | Isi |
|---|---|
| `landing-1440-hero.png`, `landing-1280-hero.png`, `landing-1024-hero.png` | Layar pertama di desktop setelah pembukaan selesai: kelir di tengah Hutan Kelam, bayang Pahlawan dan Sang Penenung di kain, lengan Sang Dalang turun dari atas dan jari-jarinya menggenggam palang, api unggun di tengah menerangi Pahlawan dan tanah |
| `landing-390-hero.png` | Ponsel tegak: adegan di separuh atas, judul dan tombol di bawahnya |
| `landing-844-hero.png` | Ponsel miring: semua isi hero di atas lipatan |
| `landing-*-reduced-hero.png` | Mode tanpa gerak: satu gambar diam yang sudah tersusun, teks langsung tampil |
| `landing-1440-focus.png` | Fokus papan ketik pada tombol "Main sekarang" |

### Bermain di hero

| Berkas | Isi |
|---|---|
| `landing-1440-playing.png`, `landing-1280-playing.png`, `landing-1024-playing.png` | Setelah "Main sekarang": game di bingkai 16:9 di tempat hero, kontrol di bawah bingkai |
| `landing-844-touch.png` | Ponsel miring dengan layar sentuh: game memenuhi layar dan menggambar tombol sentuhnya sendiri |

Build web yang dipakai saat pengambilan belum membaca `autostart=1`, jadi layar "Klik untuk bermain" milik game masih terlihat di dalam bingkai.

### Prolog

| Berkas | Isi |
|---|---|
| `landing-1440-story-1.png` sampai `landing-1440-story-7.png` | Ketujuh adegan pertunjukan bayang, satu per baris prolog, diambil di tengah tiap adegan |
| `landing-1280-story-{2,5,7}.png`, `landing-1024-story-{2,5,7}.png`, `landing-390-story-{2,5,7}.png` | Adegan 2, 5, dan 7 di lebar lain |
| `landing-1440-reduced-story.png` | Mode tanpa gerak: adegan akhir sebagai gambar diam, semua baris sebagai teks |

### Setelah prolog

| Berkas | Isi |
|---|---|
| `landing-1440-world.png` | Dunia: lima tempat sebagai daftar babak di samping satu layar berbingkai kelir |
| `landing-1440-world-rawa.png` | Tab Rawa Busuk dipilih dengan papan ketik (dua kali panah bawah dari tab pertama) |
| `landing-1440-bosses.png` | Bos: Sang Penenung dengan empat tangkapan, tiga bos rancangan tergantung dari satu palang, dan layar penutup kisah |
| `landing-1440-build.png` | Cara dibuat: dibuka seperti bagian belakang kelir, angka, diagram kelas, ERD, aturan berpaginasi 5 baris |
| `landing-1440-credits.png` | Kredit aset, 5 baris per halaman |
| `landing-1440-closing.png` | Penutup SCRIPTA di layar kelir terakhir, bayang Sang Penenung, logo SCRIPTA di petak gelap |

### Halaman penuh

| Berkas | Isi |
|---|---|
| `landing-1440-full.png`, `landing-390-full.png` | Seluruh halaman dalam mode tanpa gerak (supaya prolog tidak memanjang 540 vh) |

### Hasil cek saat pengambilan

- Konsol bersih pada muat pertama di semua ukuran, dengan dan tanpa gerak. Tidak ada permintaan ke luar `127.0.0.1`.
- Tidak ada geser horizontal di 1440, 1280, 1024, 390, dan 844 px.
- Setelah game dibuka, Chromium headless mencatat peringatan driver WebGL ("GPU stall due to ReadPixels") dari dalam iframe game; peringatan ini berasal dari renderer perangkat lunak headless, bukan dari halaman.
