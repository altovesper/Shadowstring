# Riset Shadowstring

Dicari 22 Des 2026 lewat pencarian web.

## 1. Kenapa metroidvania

- Genre yang dicintai pemain PC dan konsol, dan cocok untuk demo pendek: dalam 2 menit pemain sudah merasakan gerak, pertarungan, dan rasa penasaran pada peta.
- Untuk portofolio, metroidvania memamerkan banyak keahlian sekaligus: fisika platformer, AI musuh, desain level, sistem simpan, UI peta, dan seni.
- Acuan genre untuk *rasa* (bukan untuk ditiru isinya): metroidvania 2D modern dengan kontrol ketat dan suasana kuat.

## 2. Wayang kulit sebagai dunia

- Wayang kulit adalah warisan budaya Indonesia yang langsung dikenali, tetapi jarang dipakai sebagai dunia game aksi.
- Bentuk siluet cocok dengan keterbatasan dan kekuatan render 2D: kontras tinggi, terbaca jelas, murah dirender, dan tidak butuh ribuan frame animasi.
- Istilah pedalangan memberi kosakata orisinal untuk sistem game: **kelir** (layar), **blencong** (lampu), **gapit** dan **tuding** (tongkat penggerak), **gunungan** (kayon), **debog** (batang pisang tempat wayang ditancapkan).
- Game lain yang pernah memakai teater bayangan atau boneka: *Shadow Puppeteer* (puzzle bayangan), *Puppeteer* (platformer PS3), *Strung Along*. Tidak satu pun memakai wayang kulit Jawa sebagai dunia metroidvania.

## 3. Pilihan teknologi

| Pilihan | Untung | Rugi | Keputusan |
|---|---|---|---|
| **C++ + raylib** | Ringan; build web lewat Emscripten didokumentasikan resmi ([wiki raylib](https://github-wiki-see.page/m/raysan5/raylib/wiki/Working-for-Web-(HTML5))); repo murni C++ | Banyak sistem ditulis sendiri | **Dipilih**: memamerkan kemampuan rekayasa |
| C# + Godot | Editor lengkap | Ekspor web untuk proyek C# terbatas; repo bercampur GDScript/berkas engine | Tidak |
| C# + Unity | Ekosistem besar | Repo penuh berkas engine, build web berat | Tidak |
| Java + libGDX | Matang | Build web lebih rumit, kurang menonjol untuk portofolio | Tidak |

Catatan build web raylib: memakai `-s USE_GLFW=3 -s ASYNCIFY` dan `--preload-file` untuk aset ([Wavedash docs](https://docs.wavedash.com/engines/raylib)). Contoh metroidvania C++ yang bisa dikompilasi ke WebAssembly: [Ace17/deeep](https://www.github.com/Ace17/deeep). Banyak game raylib berjalan di web di [itch.io](https://itch.io/games/new-and-popular/made-with-raylib/platform-web).

## 4. Cek nama

| Nama | Hasil cek | Status |
|---|---|---|
| Shadowstring | Ada game **Shadow Strings** (dua kata; RPG 2.5D, dark fantasy, eksplorasi metroidvania, hybrisgames) ([vgdb](https://www.vgdb.co/games/shadow-strings)) | **Dipilih** pemilik proyek 22 Des 2026. Pembeda awal: satu kata, subjudul tetap, dunia wayang kulit. Sejak 23 Des 2026 temanya juga dark fantasy, jadi pembeda tinggal penulisan satu kata, subjudul, kait Sang Dalang dan benang bayang, serta bingkai cerita siluet (lihat bagian 6) |
| Unstrung | Tidak ditemukan game dengan judul ini | Tidak dipakai |
| Wickless | Ada *Wickless: the void* di Steam | Ditolak |

Logo dan judul selalu menulis **Shadowstring** sebagai satu kata, diikuti subjudul "A Shadow-Puppet Metroidvania".

## 5. Yang dipamerkan di portofolio

- Iframe demo yang bisa langsung dimainkan.
- Klip 20 detik: lompat, sabet, kena pukul, menyalakan pelita.
- Bagian teknis di README: loop waktu tetap, tabrakan swept AABB, data LDtk → biner, ukuran build web, hasil uji.

## 6. Perubahan tema (23 Des 2026)

Validasi aset 23 Des 2026 menemukan bahwa tidak ada aset wayang kulit beranimasi berlisensi terbuka: yang ada hanya pindaian referensi (pelat KITLV/Soelardi 1919, CC BY 4.0) tanpa animasi jalan, lompat, atau jatuh. Sebaliknya, paket dark fantasy gratis tersedia lengkap: karakter LuizMelo (CC0), hutan 5 lapis Val_DeMar (CC0), dan Gothicvania ansimuz (salinan CC0 di OpenGameArt). Skor perbandingan: wayang 10 sampai 12 dari 25, dark fantasy 19 sampai 20 dari 25. Pemilik proyek memilih dark fantasy; keputusannya dicatat di `AGENTS.md`.

Yang dipertahankan dari wayang: nama, Sang Dalang, benang bayang, dan bingkai cerita berupa siluet di layar bercahaya dengan pelat KITLV sebagai dekor (dengan atribusi).

**Risiko yang perlu diingat.** Paket LuizMelo dan Gothicvania sering dipakai di game jam, dan game *Shadow Strings* (hybrisgames) juga dark fantasy. Pembedanya harus datang dari rasa main (hit-stop, kamera, partikel), shader palet yang menyatukan semua paket, motif benang yang konsisten, dan penulisan nama yang selalu satu kata dengan subjudul. UI dan nama tidak boleh meniru Castlevania, dan tata letak demo Gothicvania tidak dipakai.
