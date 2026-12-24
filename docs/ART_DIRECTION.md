# Arah Visual Shadowstring

Disusun 23 Des 2026, setelah pemilik proyek memilih **opsi A** di papan aset (karakter LuizMelo, hutan Val_DeMar 5 lapis) dengan sebagian area dari **opsi B** (Gothicvania ansimuz, salinan CC0 di OpenGameArt, diwarnai ulang). Pahlawan: **Hero Knight** LuizMelo (CC0), dengan **Hero Knight 2** untuk animasi Lesat.

Dokumen ini berlaku untuk tiga permukaan sekaligus: **game** (HUD, menu, bingkai cerita), **landing** (`site/`), dan **identitas** (`docs/brand/`). Ketiganya harus terlihat seperti satu benda. Bila sebuah keputusan hanya cocok di salah satunya, keputusan itu salah.

---

## 1. Satu gagasan: benang di depan layar yang disinari

Shadowstring punya satu gambar yang diulang dengan disiplin: **sesuatu yang digantung benang dari atas, di depan cahaya hangat.**

- Di game, setiap bos tergantung benang bayang crimson dari luar layar. Satu benang per fase, putus satu per satu.
- Di bingkai cerita, tokoh menjadi siluet hitam di depan **kelir** (layar yang disinari lampu dari belakang).
- Di logo, pedang Pahlawan digantung tiga tali seperti boneka, dan tali kanannya sudah putus.
- Di landing, bagian-bagian halaman dipisahkan oleh **palang kendali** (garis tipis dengan dua mata tali), dan tempat game akan dipasang adalah sebuah kelir.

Semua hal lain di dunia ini dingin, biru-kelabu, dan berkabut (warna asli paket Val_DeMar). Hangat hanya muncul di tiga tempat: api (Perapian, Bara), kelir, dan Pahlawan saat menebas. Merah crimson hanya untuk benang dan bahaya. Aturan ini yang membuat paket berbeda pembuat terlihat seperti satu game.

Kenapa bukan wayang lagi: tema berganti ke dark fantasy (keputusan 23 Des di `AGENTS.md`), tetapi kelir dan siluet tetap dipakai karena keduanya memberi Shadowstring sesuatu yang tidak dimiliki metroidvania gelap lain. Pelat wayang KITLV hanya muncul di bingkai cerita, tidak di UI.

## 2. Palet

### 2.1 Palet UI global

Dipakai sama persis di HUD, menu, landing, dan logo. Nama di kiri adalah nama token (`--ink`, `--bone`, dan seterusnya di `site/css/site.css`; konstanta `Palette::Ink` dan seterusnya di game).

| Token | Nama | Hex | Peran |
|---|---|---|---|
| `ink` | Tinta Malam | `#0B0E1A` | Latar halaman, latar menu, isi siluet. Lebih gelap dari langit Val_DeMar supaya hutan terlihat berkabut di atasnya |
| `night` | Malam Dalam | `#10142A` | Permukaan panel, blok kode, latar diagram |
| `night-2` | Kabut Malam | `#1A2038` | Panel yang diangkat, baris tabel bergantian, tombol sekunder |
| `rule` | Garis Malam | `#2A3150` | Garis panel 1 px, pemisah baris, kotak HUD |
| `mist` | Batu Kabut | `#626981` | Teks yang dinonaktifkan, garis bantu. Diambil dari langit Val_DeMar |
| `ash` | Abu Tulang | `#A8A296` | Teks keterangan (7,6:1 di atas `ink`) |
| `bone` | Tulang | `#E6DCC6` | Teks utama, tanda logo, HP penuh (14,1:1 di atas `ink`) |
| `bone-shade` | Tulang Bayang | `#A89D88` | Sisi bayangan bilah logo, ikon nonaktif |
| `ember` | Bara | `#F0A04B` | Satu-satunya warna aksi: tombol utama, fokus papan ketik, tautan, Bara di HUD (9,0:1) |
| `lamp` | Kelir | `#FFD9A0` | Pusat cahaya kelir dan Perapian. Hanya sebagai cahaya, tidak sebagai teks di atas terang |
| `ember-deep` | Bara Redup | `#7A321A` | Tepi gradien kelir, bara yang padam |
| `crimson` | Benang Dalang | `#B8332E` | Benang bayang, bahaya, kerusakan. **Tidak untuk teks** (3,25:1) |
| `crimson-hi` | Benang Terang | `#E0574F` | Teks peringatan dan galat di atas `ink` (5,2:1) |
| `coin` | Keping | `#D9B45A` | Angka Keping di HUD dan toko |

Gradien hanya ada satu: **kelir**, radial dari `lamp` ke `ember` ke `ember-deep` ke `#26110C`, pusatnya sedikit di atas tengah (cahaya dari lampu di belakang layar). Dipakai di ikon aplikasi, lencana, bingkai cerita, dan tempat game di landing. Tidak ada gradien lain di UI.

### 2.2 Palet per area

Shader palet bekerja dalam dua langkah: (1) setiap sprite dan tile dari paket mana pun diturunkan ke **8 tingkat terang** (luminans dikuantisasi), (2) setiap tingkat dipetakan ke warna area lewat LUT 8 × 1 piksel yang dibaca dari `areas.palette_lut`. Dengan begitu Gothicvania (aslinya ungu-hijau dengan garis tepi) dan Val_DeMar (biru kelabu tanpa garis tepi) jatuh ke tangga warna yang sama. Warna aksen (api, mata merah, Keping) dikecualikan lewat masker saluran alfa supaya tidak ikut redup.

Tingkat 0 = paling gelap, 7 = paling terang. Tingkat 0 sampai 5 diambil dari warna asli Val_DeMar untuk Hutan Kelam; area lain digeser dari situ, jadi semua area masih satu keluarga.

| Tingkat | Perkemahan Bara | Hutan Kelam | Rawa Busuk | Makam & Katedral | Menara Dalang |
|---|---|---|---|---|---|
| 0 | `#0A0C12` | `#0A0E14` | `#090F0E` | `#0A0B14` | `#0D090D` |
| 1 | `#120F1A` | `#0E142F` | `#0F1B1A` | `#12152A` | `#170E14` |
| 2 | `#241A22` | `#1F2845` | `#18292A` | `#1E2440` | `#24121A` |
| 3 | `#3C2622` | `#363B53` | `#26393A` | `#2E3654` | `#3A1A20` |
| 4 | `#5C3A2A` | `#3F4557` | `#36493F` | `#454D68` | `#4E2328` |
| 5 | `#8A5A36` | `#525C70` | `#4E5E4A` | `#636C86` | `#6B3434` |
| 6 | `#C98A4A` | `#626981` | `#6B7558` | `#8A93AB` | `#8E5048` |
| 7 | `#FFD9A0` | `#8C93A6` | `#949A73` | `#C9D3E8` | `#C9A08A` |
| **Aksen** | Api `#F0A04B` | Bunga `#E0703A` | Racun `#A3B84A` | Cahaya bulan `#C9D3E8`, kaca patri `#8E2A2A` | Benang `#B8332E` di mana-mana |
| **Kabut** | `#3C2622` 20% | `#626981` 35% | `#4E5E4A` 45% | `#2E3654` 30% | `#24121A` 40% |
| **Suasana** | Hangat, satu-satunya area yang hangat; tempat aman | Biru kelabu berkabut, warna asli paket | Hijau lumut, kabut tebal dan rendah | Batu dingin, cahaya bulan putih kebiruan | Gelap kemerahan, benang terlihat di setiap ruang |

Aturan palet:
- **Pahlawan tidak ikut dipetakan.** Hero Knight tetap memakai warna aslinya (perak, kain merah tua) supaya selalu terbaca di area mana pun. Musuh dan latar dipetakan.
- **Kontras pemain:** lapis main (tile) tidak boleh lebih terang dari tingkat 5 area itu, sehingga Pahlawan dan musuh selalu lebih terang dari lantai.
- **Bos per fase** boleh menggeser LUT (misalnya fase 3 Penjaga Makam memakai tingkat 0 sampai 3 saja, "katedral gelap"), tetapi aksen benang tetap `#B8332E`.

## 3. Tipografi

Semua huruf berlisensi SIL Open Font License 1.1 (dicek di berkas `OFL.txt` repo google/fonts). Di game, huruf diubah jadi atlas bitmap saat build, jadi tidak ada berkas huruf yang dimuat saat main.

| Peran | Huruf | Dipakai untuk | Kenapa |
|---|---|---|---|
| **Tampilan** | **Cinzel** 600 dan 700 | Wordmark (sudah jadi kurva), judul area saat masuk ("HUTAN KELAM"), nama bos, judul bagian di landing | Huruf kapital pahatan seperti tulisan di nisan dan gerbang katedral; tetap terbaca di 24 px internal. Huruf yang sama dengan wordmark, jadi judul di game terasa satu keluarga dengan logo |
| **Isi** | **IM Fell English** (tegak dan miring) | Dialog, teks lore, deskripsi Jimat, paragraf di landing | Huruf cetak abad 17 dengan tepi tinta yang tidak rata; terasa seperti naskah pertunjukan lama dan cocok dengan butir pixel art. Lebih hangat daripada sans yang netral |
| **HUD** | **Silkscreen** 400 | Angka HP, Bara, Keping, prompt tombol, label kecil, navigasi, dan tombol di landing | Huruf piksel kapital yang tetap tajam di 12 sampai 16 px; dipakai di landing untuk label dan tombol supaya halaman dan game memakai suara yang sama. Pixelify Sans sempat dicoba dan ditolak: C dan G-nya terbaca seperti O dan B di ukuran label |
| **Mono** | **IBM Plex Mono** 400 dan 500 | Nama kelas, nama tabel, kode, angka teknis, dan keterangan gambar di landing | Huruf mono keluarga SCRIPTA. Tidak dipakai di dalam game |

Aturan tipografi:
- Cinzel hanya untuk huruf kapital, spasi huruf 0,06 sampai 0,12 em. Tidak untuk kalimat.
- IM Fell English minimal 18 px di web dan 8 px internal di game; tinggi baris 1,55.
- Silkscreen selalu kapital dan di kelipatan ukuran pikselnya (8, 16, 24 px internal di game; 11 sampai 14 px di landing) supaya tidak kabur. Kalimat panjang tidak pernah ditulis dengan huruf piksel.
- Angka memakai format Indonesia (`1.204`, `07.42`); Keping di HUD rata kanan.
- Pengecualian dari standar SCRIPTA (`../AGENTS.md` 4.4 memakai Hanken Grotesk untuk isi): Shadowstring adalah game, dan isi landing dibaca sebagai bagian dari dunianya. Hanken tidak dipakai.

## 4. Bahasa UI dan HUD

### 4.1 Bentuk
- **Sudut tajam.** Panel, tombol, dan kotak HUD bersudut 0 sampai 2 px. Satu-satunya lengkung adalah cincin (mata tali, kait) dan lengkung jendela lancip.
- **Garis, bukan bayangan.** Panel = isi `night` + garis 1 px `rule`. Tidak ada bayangan lembut. Kedalaman datang dari paralaks dan kabut, bukan dari kartu yang melayang.
- **Palang kendali** adalah pemisah: garis 1 px selebar kolom dengan cincin kecil (r 3 px) di kedua ujung. Dipakai di bawah judul menu, di antara bagian landing, dan di atas dialog.
- **Fokus dan pilihan** ditandai satu benang: garis 1 px `ember` yang turun dari atas ke kiri item terpilih, dengan cincin kecil di ujungnya. Item terpilih tidak diberi kotak terisi.
- Tidak ada kapsul, tidak ada lencana bulat, tidak ada titik berwarna sebagai status.

### 4.2 HUD

```
┌──────────────────────────────────────────────────────────────┐
│ ◆◆◆◆◇   ▮▮▮▮▮▯▯▯▯                               ⊙ 1.204    │  ← 8 px dari tepi, resolusi 480 × 270
│ HP      Bara                                    Keping     │
│                                                              │
│                         (lapis main)                         │
│                                                              │
│                    SANG PENENUNG                             │  ← nama bos, Cinzel, muncul 2 detik
│  ─────────────────────────────────────────────────────────  │  ← bar HP bos, 1 px garis + isi
│              │            │                                │  ← takik ambang fase = tempat benang putus
└──────────────────────────────────────────────────────────────┘
```

- HP = belah ketupat `bone` (penuh) dan garis `mist` (kosong). Bara = batang 3 × 6 px `ember`. Keping = angka `coin` dengan ikon koin 7 px.
- Bar HP bos di bawah layar, setipis 3 px, dengan **takik** di setiap ambang fase. Saat fase berganti, takik itu menjadi benang yang putus (animasi 18 tick).
- HUD tidak punya panel latar. Terbaca karena teks `bone` dengan tepi 1 px `ink` (outline piksel), bukan karena kotak.
- HUD memudar ke 40% saat pemain diam 4 detik di ruang tanpa musuh, kembali penuh saat ada musuh atau kerusakan.

### 4.3 Menu dan bingkai cerita
- Menu jeda dan Perapian: kolom kiri, judul Cinzel, item IM Fell English, dipisah palang kendali. Latar = dunia yang dikaburkan 2 px dan digelapkan 70% `ink`.
- **Bingkai cerita**: layar penuh kelir (gradien tunggal di 2.1), tokoh sebagai siluet `ink` lewat shader siluet, benang digambar crimson. Teks di bawah kelir, di atas `ink`, IM Fell English miring. Satu kalimat per layar.
- Layar judul: hutan Hutan Kelam 6 lapis yang bergulir pelan, wordmark di tengah atas, "KLIK UNTUK BERMAIN" dalam Silkscreen `ember`.

## 5. Motif benang

| Di mana | Bentuk | Warna | Gerak |
|---|---|---|---|
| Bos | Kurva Bezier dari luar layar ke titik kait di sprite, 1 px di resolusi internal | `crimson`, tepi terang `#E0574F` 1 px di sisi yang kena cahaya | Mengikuti titik kait dengan pegas (bukan kaku), bergoyang 0,5 Hz |
| Benang putus | Dua potongan, ujung miring, potongan bawah jatuh dengan gravitasi dan memudar 40 tick | `crimson` → `ember` di ujung potongan selama 6 tick | Hit-stop 18 tick saat putus |
| Telegraf Sang Dalang | Benang menegang lurus 12 tick sebelum menyapu | Kecerahan naik ke `crimson-hi` | Getar 2 px |
| UI | Garis 1 px turun ke item terpilih, palang kendali sebagai pemisah | `ember` (pilihan), `rule` (pemisah) | 160 ms, turun dari atas |
| Logo | Tiga tali, kanan putus | `crimson` | Tidak bergerak |
| Landing | Benang dari atas hero ke Penenung yang tergantung; palang kendali di antara bagian | `crimson`, `rule` | Ikut paralaks; diam di mode tanpa gerak |

Benang tidak pernah dipakai sebagai hiasan acak. Setiap benang menggantung sesuatu.

## 6. Aturan cahaya

1. **Satu sumber utama per ruang**, dicatat di data ruang (`rooms.key_light`): posisi, warna, radius. Di Hutan Kelam bulan di kiri atas; di Perkemahan Bara api unggun; di Makam jendela kaca patri; di Menara lampu di belakang kelir raksasa.
2. **Cahaya dari kiri atas** sebagai bawaan (sama dengan sisi terang bilah di logo), kecuali ruang punya sumber lain.
3. **Kabut kedalaman**: setiap lapis paralaks dicampur dengan warna kabut area sebesar `fog = (1 − depth)^1,4 × kabut_area`. Lapis jauh hampir hilang dalam kabut, lapis main tidak berkabut.
4. **Cahaya titik** (Perapian, bola api, mata bos) dirender aditif dengan radius kecil dan kedip ±6% pada 7 sampai 11 Hz, fase acak berseed. Tidak ada cahaya titik yang lebih terang dari `lamp`.
5. **Gelap adalah mekanik, bukan suasana.** Ruang gelap (`rooms.is_dark`) hanya terang di radius 64 px sekitar Pahlawan dan cahaya titik; tile tetap terbaca di tingkat 2.
6. **Kilat kena**: sprite menjadi `bone` penuh selama 4 tick (bukan putih murni, supaya tidak menyilaukan). Mode tanpa gerak: 2 tick dan 60% kekuatan.
7. **Fase bos mengganti cahaya**, bukan hanya palet: fase 2 menurunkan kunci cahaya 25%, fase 3 mengganti sumbernya (misalnya kelir raksasa di belakang Sang Dalang).

## 7. Paralaks per area

Setiap ruang punya **6 lapis latar** (5 di belakang lapis main, 1 di depan) ditambah lapis main (tile, faktor 1,0). Faktor kedalaman disimpan di `parallax_layers.depth`: 0 = diam terhadap kamera (langit jauh), 1 = bergerak bersama dunia. Lapis depan > 1 lewat lebih cepat dan dikaburkan 1 px.

Lapis vertikal memakai faktor yang sama dikali 0,5, supaya lompatan tidak membuat langit bergoyang keras.

| Lapis | Faktor | Perkemahan Bara | Hutan Kelam | Rawa Busuk | Makam & Katedral | Menara Dalang |
|---|---|---|---|---|---|---|
| L1 Langit | 0,02 | Langit Val_DeMar + cahaya api dari bawah | Val_DeMar lapis 1 (langit dan batang jauh) | Langit Swamp, digelapkan | Langit Cemetery + bulan (turunan) | Langit merah gelap, gradien datar |
| L2 Siluet jauh | 0,12 | Val_DeMar lapis 2 | Val_DeMar lapis 2 | Swamp lapis jauh | Siluet katedral (turunan dari Church) | Siluet kota Town |
| L3 Siluet tengah | 0,28 | Val_DeMar lapis 3 | Val_DeMar lapis 3 | Pohon mati Swamp | Nisan dan pagar Cemetery | Menara kastel |
| L4 Dinding belakang | 0,48 | Tenda dan api (turunan) | Val_DeMar lapis 4 | Akar dan kabut rendah | Dinding katedral, jendela patri | Dinding bata kastel dan kelir raksasa |
| L5 Dekat | 0,72 | Val_DeMar lapis 5 | Val_DeMar lapis 5 (pohon besar, semak) | Batang dan tanaman rawa | Pilar | Rantai dan katrol (tempat benang menggantung) |
| L6 Depan | 1,35 | Ranting dan asap api | Semak lapis 5 diperbesar 1,5×, gelap 80%, kabur 1 px | Ilalang | Rantai gantung | Benang bayang yang lewat di depan kamera |

Aturan paralaks:
- **Piksel utuh**: offset setiap lapis dibulatkan ke piksel internal saat render.
- **Lapis depan menutupi paling banyak 12%** tinggi layar dan tidak pernah menutupi Pahlawan lebih dari 8 tick berturut-turut.
- **Tile berulang** pada lebar asli lapis (Val_DeMar 512 px); ruang yang lebih lebar memakai pengulangan, bukan peregangan.
- Lapis tambahan untuk Gothicvania (yang aslinya 2 sampai 3 lapis) dibuat dengan memecah gambar asli dan menggambar ulang di Krita; hasilnya di `assets/derived/` dengan catatan di `assets/CREDITS.md`.

## 8. Aturan efek (VFX)

- **Fungsi dulu.** Setiap efek menjawab satu pertanyaan: kena atau tidak, dari mana, apa yang berubah. Efek yang tidak menjawab apa pun dibuang.
- **Percikan kena**: 6 partikel `bone` dan `ember`, umur 10 sampai 16 tick, menyebar dalam kerucut 50° menjauhi arah tebasan.
- **Tebasan**: busur dari paket efek (cs5475, CC0) diwarnai `bone`, 3 bingkai, tidak lebih besar dari hitbox (36 × 20 px).
- **Kematian musuh**: sprite memudar ke siluet `ink`, pecah jadi 8 sampai 12 piksel yang jatuh, Keping memancar `coin`.
- **Benang putus**: lihat bagian 5. Satu-satunya efek yang boleh disertai kilat layar (2 tick, 30% `lamp`), dan kilat itu mati di mode tanpa gerak.
- **Debu cahaya**: maksimal 24 partikel per layar, hanya di sekitar sumber cahaya utama, bergerak naik pelan.
- **Kolam partikel** tetap (`ObjectPool`, 512 partikel), tanpa alokasi di loop main.
- **Warna efek** hanya dari palet global: `bone`, `ember`, `lamp`, `crimson`, `coin`. Tidak ada efek biru neon, ungu, atau pelangi.

## 9. Landing: rencana desain dan kritiknya

### 9.1 Rencana

Landing adalah **malam di Hutan Kelam yang dilihat dari luar panggung.**

1. **Hero** (diperbarui 24 Des 2026): satu adegan pertunjukan bayang di tengah Hutan Kelam. Lapis Val_DeMar menjadi set; sebuah kelir berdiri di tengah hutan sebagai satu-satunya bidang hangat. Api unggun di depannya melempar bayang Pahlawan dan Sang Penenung ke kain, lebih besar dari aslinya. Lengan Sang Dalang yang berlengan baju gelap turun dari atas bingkai dan jari-jarinya yang kurus menggenggam palang kendali, disinari dari bawah; api unggun menjadi pusat adegan dan menghangatkan Pahlawan serta rumput di dekatnya; dan tiga benang adalah tali verlet sehingga boneka berayun saat tangan bergerak (tangan ikut condong ke arah penunjuk). Wordmark di kiri mula-mula redup lalu tertangkap cahaya api, berkedip bersama api. Satu pembukaan (api menyala, palang turun, teks muncul), selebihnya gerak ambien: kabut, bara, kedip lampu, napas kamera. "Main sekarang" membuka game di tempat yang sama; bingkainya tumbuh dari kelir, dan daftar kontrol muncul di bawah bingkai selama bermain.
2. **Yang bisa dilakukan**: tiga fitur unggulan, masing-masing dengan potongan animasi asli dari paket (bukan ikon): memutus benang bos, enam lapis paralaks (diagram lapis yang bisa dilihat terurai), dan rasa gerak (tabel coyote time, jump buffer, hit-stop dari `FONDASI.md`).
3. **Prolog** (diperbarui 24 Des 2026): kelir selebar layar yang dimainkan oleh gulir, satu adegan per baris prolog: penonton di depan kelir, tangan Sang Dalang dan boneka, benang yang putus, lampu padam dan benang turun, makhluk yang menari pada benang, api di Perkemahan Bara, Pahlawan memungut pedang. Semua tokoh adalah siluet dari lembar sprite game. Teks besar IM Fell miring di bawah kelir.
4. **Cara dibuat**: diagram kelas dari sumber Mermaid, ringkasan ERD (konten vs simpanan, baris menjadi objek), dan spesifikasi rasa main. Bagian ini dibuka seperti sisi belakang kelir: palang kayu dan cahaya lampu yang tembus kain, lalu latar malam yang sedikit lebih terang dari bagian lain.
5. **Aset dan kredit**: setiap paket dengan pembuat, lisensi, dan perannya.
6. **Penutup SCRIPTA** dan kaki halaman: layar kelir terakhir dengan bayang Sang Penenung tergantung tiga benang, teks bertinta di atas kain yang disinari.

Bahasa visual setelah prolog (24 Des 2026): semua gambar tampil di **bingkai kelir** (tiang dan palang kayu, garis bara di sisi dalam); Dunia disusun sebagai daftar babak di samping satu layar, dengan benang crimson di babak yang dipilih; tiga bos rancangan tergantung dari satu palang; akhir kisah tampil sebagai satu layar yang menyala dengan bayang Pahlawan dan benang di punggungnya. Crimson tetap hanya untuk benang.

### 9.2 Kritik: apakah ini akan dikira templat?

| Risiko | Yang biasanya terjadi di templat | Keputusan |
|---|---|---|
| Hero dengan gambar latar penuh + judul tengah + dua tombol | Gambar statis, teks di tengah, tombol kapsul | Hero adalah adegan yang benar-benar berlapis dari aset game, judul rata kiri seperti layar judul game, satu tombol bersudut tajam |
| Tiga kartu fitur berderet | Tiga kartu sama tinggi, ikon bulat, tiga baris teks | Tiga fitur disusun sebagai **baris lebar bergantian**, masing-masing dengan gambar asli dan data asli (angka tick, faktor lapis), tinggi berbeda sesuai isi |
| Kotak abu-abu "Coming soon" untuk game | Kotak kosong dengan ikon play | Kelir yang disinari dengan siluet dan benang, dan status ditulis jujur sebagai teks |
| Diagram teknis dari gambar tangkapan | Gambar PNG yang buram | Diagram dirender dari sumber Mermaid dengan palet game; sumbernya bisa dibuka di halaman |
| Efek gulir untuk setiap elemen | Semua muncul memudar dari bawah | Hanya hero yang bergerak (paralaks). Isi lain diam |
| Gradien ungu, kaca buram, glow | | Satu gradien saja: kelir. Tanpa blur kaca, tanpa glow neon |

Yang masih berisiko dan diawasi: bagian fitur bisa terasa seperti "tiga fitur" klasik bila gambarnya kecil. Gambar dibuat besar (minimal setengah lebar kolom) dan setiap baris punya angka yang tidak dimiliki templat mana pun.

## 10. Yang tidak boleh terjadi

**Di game**
- Garis tepi hitam pada sprite yang aslinya tanpa garis tepi (Val_DeMar, LuizMelo), atau sebaliknya membiarkan garis tepi Gothicvania tanpa diwarnai ulang. Gaya akhir: **tanpa garis tepi**.
- Paket dicampur tanpa shader palet. Dua paket tidak boleh tampil dengan warna asli masing-masing dalam satu layar.
- Pixel art diperbesar dengan angka pecahan, disaring linear, atau diputar dengan sudut bebas (kecuali potongan benang yang jatuh).
- Sumber cahaya lebih dari satu yang sama kuat dalam satu ruang.
- Guncangan layar atau kilat yang tidak bisa dimatikan.
- Teks penting yang hanya dibedakan warna (misalnya kerusakan merah tanpa angka atau bunyi).

**Di UI, landing, dan dokumen (pola templat generik)**
- Gradien ungu atau biru-ke-ungu, *glassmorphism*, latar *blob* buram, glow neon.
- Chip status kapsul dengan titik berwarna ("● Live", "● Coming soon"), lencana bulat untuk status, `rounded-full` di luar cincin logo.
- Tiga kartu fitur berderet dengan ikon bulat dan teks tiga baris yang sama panjang.
- Bayangan lembut besar di setiap panel, sudut membulat besar.
- Emoji sebagai ikon atau dekorasi.
- Animasi muncul-saat-digulir untuk setiap elemen.
- Kalimat kosong: "epic", "immersive", "next-level", "revolusioner", "pengalaman tak terlupakan".
- Angka palsu ("10.000 pemain"). Angka di landing hanya dari dokumen desain dan diberi label "rencana" sampai game jalan.
- Testimoni karangan, rating bintang, logo "seperti dilihat di".
- Logo atau UI yang meniru game tertentu (judul gaya Trajan yang dibuat mirip satu game terkenal, HUD topeng, dan sejenisnya). Shadowstring memakai pedang bertali dan kelir miliknya sendiri.
- Aset tanpa lisensi jelas, aset NC/ND, atau aset yang gambarnya dibuat generator gambar.

## 11. Berkas terkait

| Berkas | Isi |
|---|---|
| `docs/brand/README.md` | Logo: gagasan, konstruksi, ruang kosong, ukuran minimum, warna, berkas |
| `docs/brand/contact-sheet.png` | Semua bentuk logo di latar gelap dan terang |
| `site/` | Landing statis (HTML, CSS, JS) |
| `site/css/site.css` | Token warna dan huruf yang sama dengan tabel di bagian 2.1 dan 3 |
| `docs/showcase/landing-*.png` | Tangkapan layar landing di 390, 1024, dan 1440 px |
