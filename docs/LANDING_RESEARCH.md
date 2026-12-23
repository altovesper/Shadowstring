# Riset landing game

Dicek 23 Des 2026. Halaman Hollow Knight (hollowknight.com), Hades (supergiantgames.com/games/hades), Ori and the Will of the Wisps (orithegame.com), dan Dead Cells (dead-cells.com) dibaca langsung. Situs Blasphemous dan Death's Door tidak bisa dibuka hari itu (sertifikat salah, domain tidak ditemukan); untuk keduanya, juga Celeste, Ender Lilies, Hyper Light Drifter, dan halaman toko Steam, catatan di bawah berasal dari ingatan tim tentang halaman itu dan diberi tanda (i).

## Yang membuat halaman terasa seperti game

| Pola | Contoh | Catatan |
|---|---|---|
| Layar pertama adalah dunia game, bukan kartu | Hollow Knight (key art penuh lebar + logo + satu kalimat), Ori (logo sebagai H1 di atas lukisan), Ender Lilies (i) | Teks sedikit, gambar dominan. Kalimat pertama pendek dan muram ("Descend into the Dark") |
| Logo di atas adegan, bukan judul HTML biasa | Hollow Knight, Ori, Hades | Logo adalah gambar dengan nada game, satu subjudul kecil |
| Satu ajakan besar | Tombol toko (Steam, Switch, Xbox) di Hollow Knight, Ori, Hades | Game di toko menjual; Shadowstring tidak menjual apa-apa, jadi ajakan besarnya adalah **main sekarang** |
| Trailer di dekat atas | Ori (dua tombol: trailer biasa dan trailer berdeskripsi audio), Hades (daftar trailer), Steam (i) | Kami tidak punya trailer. Penggantinya lebih kuat: game itu sendiri, di hero |
| Deretan tangkapan layar | Hades (puluhan gambar), Steam (i), Hollow Knight (carousel) | Tangkapan asli, bukan render. Kami memakai tangkapan build WebAssembly |
| Bagian per pilar dengan satu gambar besar | Hollow Knight: gameplay (False Knight), seni (Lake of Unn), musik | Satu judul, satu paragraf, satu gambar per pilar, bukan tiga kartu berikon |
| Bukti | Kutipan ulasan dan skor (Hollow Knight, Hades, Ori) | Kami tidak boleh mengarang ulasan. Buktinya angka uji, ukuran build, dan ERD yang divalidasi |
| Gerak ambien | Ender Lilies dan Hyper Light Drifter memakai partikel, kabut, dan lapis yang bergeser pelan (i); Hades memakai paralaks pada hover | Gerak pelan dan terus-menerus di layar pertama, isi lain diam |
| Suara | Hampir semua situs diam sampai pengguna menekan sesuatu | Peramban memblokir audio otomatis. Kami menulis terang: suara menyala setelah klik |
| Lencana platform | Semua halaman toko | Tidak dipakai: satu-satunya platform yang penting di halaman ini adalah tab yang sedang dibuka |
| Chrome UI tipis | Hollow Knight (bar atas kecil, ikon sosial), Celeste (i) | Navigasi kecil, tidak menutupi adegan |

## Yang kami pinjam

1. **Hero = adegan game penuh layar** dengan logo dan satu kalimat di atasnya. Adegannya digambar dari lapis paralaks yang sama dengan game, di kanvas beresolusi rendah yang diperbesar tanpa penghalusan, jadi pikselnya sama dengan game.
2. **Satu tombol besar.** "Main sekarang" memuat build WebAssembly di dalam hero, di tempat yang sama. Tidak perlu menggulir dan tidak perlu pindah halaman.
3. **Prolog sebagai momen sinematik** (pola layar judul dan prolog di game naratif): baris prolog satu per satu di depan kelir saat digulir, sekali saja di halaman.
4. **Tangkapan asli besar** per area dan per bos, dengan keterangan yang menyebut apa yang terlihat.
5. **Bukti teknis sebagai pengganti ulasan**: ukuran build, jumlah uji, aturan validator.

## Yang kami hindari karena terasa templat

- Lencana toko dan platform, rating bintang, kutipan pers karangan, angka pemain.
- Video latar yang diputar otomatis (berat, dan tidak jujur karena kami tidak punya trailer).
- Tiga kartu fitur berikon bulat; diganti baris lebar bergantian dengan gambar dan angka nyata.
- Animasi muncul-saat-digulir di setiap elemen; hanya prolog yang digerakkan gulir.
- Carousel otomatis.
- Label kecil di atas setiap judul dan baris meta "A · B · C".
