# Showcase: hub, Hutan Kelam, simpanan, dan bos Sang Penenung

Tangkapan dari build WebAssembly (`build-web/`) di Chromium tanpa kepala dengan profil baru, 1440 × 900, skala bilangan bulat 3× dari kanvas internal 480 × 270. Diambil ulang 24 Des 2026 dengan `tools/web_check.cjs`; bagian bos memuat `index.html?room=room.wood_arena&dev`, dan F6 (hanya dengan `dev`) menutup fase lewat jalur kerusakan biasa.

| Berkas | Isi |
|---|---|
| `engine-title.png` | Layar judul: lapis Hutan Kelam bergeser pelan, nama dalam Cinzel digantung dua benang crimson, ajakan dalam Silkscreen |
| `engine-world.png` | Ruang gerbang `room.wood_05`: perapian, petunjuk Istirahat, birai batu, pohon mati sebagai penanda ruang, warna latar kemerahan |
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

Diambil dengan `tools/web_save_check.cjs` (profil baru, satu konteks peramban agar IndexedDB bertahan saat halaman dimuat ulang) dan, untuk ruang hutan, `index.html?dev&room=<ruang>` di 1440 × 810 (tepat 3×).

| Berkas | Isi |
|---|---|
| `slot-select.png` | Pilih Catatan pada profil baru: tiga slot kosong, pahlawan berlutut di perapian kayu dengan api partikel |
| `hub.png` | Istirahat di perapian Perkemahan Bara: pose duduk, cahaya hangat, baris "Disimpan" |
| `camp-gate.png` | `room.camp_02`: gerbang Menara berkisi benang crimson dan sumur berjaring; petunjuk menyebut syaratnya, bukan pintu rusak |
| `forest-wood01.png` | Ruang pertama hutan: patung dan nisan di belakang, Goblin, birai batu, cahaya biru dingin |
| `forest-wood02.png` | Tebing bertingkat dengan pohon berlumut dan sangkar tergantung; cahaya kehijauan |
| `forest-wood03.png` | Masuk dari birai kiri atas: petunjuk kamera menurunkan pandangan supaya parit duri di bawah pilar terlihat |
| `forest-wood03-pit.png` | Melompat ke pilar pertama di atas parit duri |
| `forest-wood04.png` | Dataran dan celah duri, cahaya biru keunguan, pilar gereja di kanan |
| `forest-wood05.png` | Ruang gerbang setelah berjalan ke perapian, warna latar kemerahan |
| `map.png` | Peta setelah berjalan ke ruang gerbang: bentuk asli tiap ruang pada ketinggiannya, perkemahan bernada bara, perapian, posisi pahlawan |
| `slot-select-saved.png` | Setelah memuat ulang halaman: Catatan 1 berisi tempat, tanggal simpan dan persen, Keping, lama main |
| `embed-play.png` | `?embed=1` di 960 × 540: layar kelir "Klik untuk bermain" sebelum apa pun sampai ke game |
| `embed-play-touch.png` | Sama, di ponsel (844 × 390, sentuh): "Ketuk untuk bermain" |
| `touch-controls.png` | Kontrol sentuh di 844 × 390, hanya muncul di perangkat sentuh; margin samping sempit, jadi tombol lebih kecil dan tembus pandang di sudut; tombol Kanan sedang ditekan |
| `touch-prompt.png` | Di ponsel petunjuk berbunyi "Ketuk ▲ Istirahat", memakai lambang tombol sentuh yang sama |

Hasil jalan `tools/web_save_check.cjs` (24 Des 2026): slot 1 baru di `room.camp_01`, istirahat dan simpan, lintas `wood_01` sampai `wood_05`, istirahat di perapian gerbang, masuk `room.wood_arena`, muat ulang halaman, lanjutkan slot 1: pahlawan bangun di `room.wood_05`. Konsol bersih di semua halaman (desktop, ponsel, sematan); 10 tombol sentuh di ponsel, 0 di desktop; lapisan sematan hilang saat diklik dan kembali saat jendela kehilangan fokus.

Suara diperiksa lewat `window.__shadowaudio`: setelah klik, `ready` bernilai benar, trek mengikuti area atau bos, dan konsol tetap bersih (tanpa peringatan ScriptProcessorNode, karena web memakai Web Audio sendiri).

Belum ada: sprite perapian dari paket aset (api di Pilih Catatan dan di ruang dibuat dari partikel). `engine-combat.png`, `engine-jump.png`, dan `engine-dash.png` masih dari 23 Des: skrip `web_check.cjs` kini berjalan sampai arena, jadi bidikan Goblin tidak diambil ulang.
