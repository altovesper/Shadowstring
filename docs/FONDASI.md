# Fondasi Shadowstring

## 1. Pilar desain

1. **Bayangan yang hidup.** Semua makhluk adalah siluet berukir; cahaya blencong bergoyang dan bayangan ikut bergoyang.
2. **Gerak yang jujur.** Input dibaca setiap langkah tetap; lompat dan sabet bisa diandalkan. Kematian selalu terasa salah pemain, bukan salah kontrol.
3. **Rasa penasaran.** Setiap area punya jalan yang terlihat tetapi belum bisa dicapai, sampai kemampuan yang tepat didapat.
4. **Sunyi lalu riuh.** Area sepi dengan gamelan pelan, bos dengan kendang yang keras.

## 2. Pemain

| Siapa | Konteks | Yang harus ia dapat |
|---|---|---|
| **Pengunjung portofolio** | Membuka iframe 2 sampai 5 menit dari laptop atau ponsel | Kontrol langsung dipahami, satu pertarungan, satu rahasia, kesan "ini serius" |
| **Penggemar genre** | Main sampai tamat, 30 sampai 45 menit | Pertarungan bos yang adil, peta yang memuaskan, ukiran yang mengubah gaya main |
| **Perekrut teknis** | Membaca README dan kode | Arsitektur rapi, uji, angka kinerja dan ukuran build |

## 3. Siklus main

Jelajah → bertemu musuh → kumpulkan **Pijar** dari pukulan → pakai Pijar untuk memulihkan diri → temukan pelita (simpan dan pulih) → kalahkan bos → dapat kemampuan → buka jalan lama yang tertutup.

Saat mati, **Bayang** tertinggal di tempat mati membawa semua **Keping** (mata uang). Pemain bangkit di pelita terakhir dan harus mengambilnya kembali; mati lagi sebelum sampai berarti Keping hilang.

## 4. Dunia

| Area | Suasana | Kemampuan/kunci |
|---|---|---|
| **Balik Kelir** | Ruang di balik layar, kain putih bercahaya, tali-tali menjuntai | Awal; tutorial tanpa teks panjang |
| **Kotak Wayang** | Peti kayu raksasa, tumpukan wayang tidur | Bos: tidak ada; dapat **Sabet** |
| **Rawa Debog** | Batang pisang tertancap, lumpur bayangan | Bos **Buto Debog**; dapat **Gapit** |
| **Lorong Blencong** | Lorong lampu minyak, sebagian padam (ruang gelap) | Bos **Kelir Robek**; dapat **Rekat** |
| **Puncak Gunungan** | Gunungan raksasa, ukiran pohon hayat | Bos akhir **Bayang Dalang** |

## 5. Kontrol

| Aksi | Papan ketik | Gamepad | Sentuh |
|---|---|---|---|
| Gerak | A/D atau panah | Stik kiri | Pad kiri |
| Lompat | Spasi | A | Tombol kanan bawah |
| Serang (tuding) | J | X | Tombol kanan |
| Sabet | K | RB | Tombol kanan atas |
| Pulihkan (Pijar) | L tahan | Y tahan | Tombol kecil |
| Peta | Tab | Back | Ikon pojok |

## 6. Gaya visual dan audio

- Latar kelir krem-jingga yang memudar ke hitam di tepi; siluet hitam pekat dengan lubang ukiran (tatah) yang tembus cahaya.
- Palet: hitam arang `#121010`, kelir `#E8C99A`, nyala blencong `#FFB347`, merah sogan `#8C2F1C` untuk bahaya, emas prada `#C9A227` untuk benda berharga.
- Pencahayaan: satu shader lampu dengan kedip halus, bayangan memanjang saat dekat lampu.
- UI memakai motif tatah sungging, huruf **Cormorant Garamond** untuk judul dan **Hanken Grotesk** untuk teks kecil.
- Audio: gamelan pentatonik (slendro) disintesis sendiri, efek dari kayu, kulit, dan kain.

## 7. Arsitektur

```
main loop (langkah tetap 1/120 s, render diinterpolasi)
  Input        papan ketik / gamepad / sentuh → aksi abstrak
  World        ruang aktif, tile, pemicu, transisi
  Actors       pemain + musuh sebagai struct data, perilaku sebagai fungsi
  Systems      fisika (swept AABB), pertarungan, kemampuan, ukiran, kamera
  Save         serialisasi biner berversi → berkas (desktop) / IDBFS (web)
  Render       lapisan latar, siluet, cahaya (shader), partikel, UI
```

- Data konten (ruang, musuh, ukiran) dibaca dari berkas yang dibangkitkan dari LDtk, bukan ditulis di kode.
- Tidak ada alokasi memori di dalam loop main setelah ruang dimuat.
- Build web memakai `emscripten_set_main_loop` dan menahan simpan ke IDBFS saat jeda.

## 8. Bahasa

- Teks di game dalam **bahasa Indonesia dan Inggris** (bisa dipilih), karena portofolio juga dibaca perekrut luar. Istilah pedalangan tetap ditulis asli dan dijelaskan sekali.
- Kalimat pendek dan puitis untuk dialog; menu langsung ("Lanjutkan", "Slot 1", "Keluar").
