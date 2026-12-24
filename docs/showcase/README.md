# Showcase: hub, Hutan Kelam, simpanan, dan bos Sang Penenung

Tangkapan dari build WebAssembly (`build-web/`) di Chromium tanpa kepala dengan profil baru, 1440 × 900, skala bilangan bulat 3× dari kanvas internal 480 × 270. Diambil ulang 24 Des 2026 dengan `tools/web_check.cjs`; bagian bos memuat `index.html?room=room.wood_arena&dev`, dan F6 (hanya dengan `dev`) menutup fase lewat jalur kerusakan biasa.

| Berkas | Isi |
|---|---|
| `engine-title.png` | Layar judul: lapis Hutan Kelam bergeser pelan, nama dalam Cinzel digantung dua benang crimson, ajakan dalam Silkscreen |
| `engine-world.png` | Ruang gerbang `room.wood_05` di build web: perapian di undakan tanah, tangga batu runtuh menuju ke sana, Jamur Racun di bawah |
| `engine-combat.png` | Tebasan kena Goblin: busur tipis meruncing, kilat putih, percikan, hit-stop |
| `engine-jump.png` | Lompat di atas tangga batu, Jamur Racun di kanan |
| `engine-debug.png` | Lapisan debug F1: badan (putih), hurtbox (hijau), hitbox aktif (merah), jangkauan aggro (biru), angka bingkai dan buffer input |
| `boss-intro.png` | Kartu kelir Sang Penenung: siluet di layar kelir, nama dalam Cinzel, julukan dalam IM Fell |
| `boss-string-cut.png` | Benang pertama putus: bilah nyawa turun satu ruas, ujung atas terpental |
| `boss-phase2.png` | Fase 2: lampu kunci lebih redup, tiga bola bayang ditembakkan ke arah pahlawan |
| `boss-defeat.png` | Benang terakhir putus: wayang jatuh lepas dari tongkatnya dalam cahaya fase 3, bilah nyawa terkuras |
| `boss-reward.png` | Setelah bos jatuh: bola cahaya berisi Lesat di lantai arena |
| `engine-dash.png` | Lesat (didapat dari Sang Penenung) dengan bayangan sisa (tangkapan 23 Des) |

## Hub, hutan, dan simpanan

Diambil dengan `tools/web_save_check.cjs` (profil baru, satu konteks peramban agar IndexedDB bertahan saat halaman dimuat ulang). Ruang perkemahan dan hutan diambil ulang 24 Des 2026 dari build desktop yang memutar rute rekaman `tests/routes/forward.txt` (input papan ketik saja, sama dengan yang diputar `tests/test_traversal.cpp`), `--dev`, 1440 × 810 (tepat 3×), dengan perender yang sama dengan web.

| Berkas | Isi |
|---|---|
| `slot-select.png` | Pilih Catatan pada profil baru: tiga slot kosong, pahlawan berlutut di perapian kayu dengan api partikel |
| `hub.png` | Perkemahan Bara: tenda, bangku dari batang kayu, lingkar batu perapian, tumpukan kayu dan panji bara; petunjuk Istirahat di atas api |
| `camp-gate.png` | `room.camp_02`: gerbang Menara berkisi benang crimson di lantai datar, sumur tua berbibir batu dan berjaring; petunjuk menyebut syaratnya, bukan pintu rusak |
| `forest-wood01.png` | Ruang pertama hutan: bukit kecil berisi nisan dan patung, Goblin menjaga di atasnya, parit semak duri di belakang |
| `forest-wood01-hollow.png` | Dari lempeng batu bergantung rantai ke bibir tebing, lalu menembus dinding palsu ke ceruk berisi Kantong Keping |
| `forest-wood02.png` | Tebing bertingkat di atas jurang duri: lempeng batu digantung rantai dari kanopi, Mata Terbang menjaga lompatan |
| `forest-wood03-pit.png` | Masuk dari tebing kiri: sisa tiang jembatan batu berdiri di jurang duri |
| `forest-wood03.png` | Batang pohon tumbang melintang di atas dua tiang, jalan paling aman menyeberangi jurang |
| `forest-wood04.png` | Jalan batu yang runtuh keluar dari tebing, ceruk di bawahnya (Kantong Keping kedua, hanya dengan Lesat), balok tembok tua sebagai pijakan kembali |
| `forest-wood05.png` | Ruang gerbang: tangga batu runtuh naik ke undakan perapian sebelum arena |
| `map.png` | Peta setelah berjalan ke ruang gerbang: bentuk asli tiap ruang pada ketinggiannya, perkemahan bernada bara, perapian, posisi pahlawan |
| `slot-select-saved.png` | Setelah memuat ulang halaman: Catatan 1 berisi tempat, tanggal simpan dan persen, Keping, lama main |
| `embed-play.png` | `?embed=1` di 960 × 540: layar kelir "Klik untuk bermain" sebelum apa pun sampai ke game. Dengan `?embed=1&autostart=1` (halaman induk sudah meminta klik sendiri sebelum membuat iframe) lapisan ini dilewati; suara langsung menyala bila peramban mengizinkan, kalau tidak setelah tombol atau ketukan pertama di dalam bingkai |
| `embed-play-touch.png` | Sama, di ponsel (844 × 390, sentuh): "Ketuk untuk bermain" |
| `touch-controls.png` | Kontrol sentuh di 844 × 390, hanya muncul di perangkat sentuh; margin samping sempit, jadi tombol lebih kecil dan tembus pandang di sudut; tombol Kanan sedang ditekan |
| `touch-prompt.png` | Di ponsel petunjuk berbunyi "Ketuk ▲ Istirahat", memakai lambang tombol sentuh yang sama |

Hasil jalan `tools/web_save_check.cjs` (24 Des 2026): slot 1 baru di `room.camp_01`, istirahat dan simpan, lintas `wood_01` sampai `wood_05`, istirahat di perapian gerbang, masuk `room.wood_arena`, muat ulang halaman, lanjutkan slot 1: pahlawan bangun di `room.wood_05`. Konsol bersih di semua halaman (desktop, ponsel, sematan); 10 tombol sentuh di ponsel, 0 di desktop; lapisan sematan hilang saat diklik dan kembali saat jendela kehilangan fokus.

Suara diperiksa lewat `window.__shadowaudio`: setelah klik, `ready` bernilai benar, trek mengikuti area atau bos, dan konsol tetap bersih (tanpa peringatan ScriptProcessorNode, karena web memakai Web Audio sendiri).

Belum ada: sprite perapian dari paket aset (api di Pilih Catatan dan di ruang dibuat dari partikel). `engine-combat.png`, `engine-jump.png`, dan `engine-dash.png` masih dari 23 Des: skrip `web_check.cjs` kini berjalan sampai arena, jadi bidikan Goblin tidak diambil ulang.
