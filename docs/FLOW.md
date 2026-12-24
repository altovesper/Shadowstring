# Alur Shadowstring

Tiga diagram: alur layar, graf gerbang dunia dan kemampuan, dan siklus pertarungan bos. Istilah mengikuti glosarium di `docs/FONDASI.md` bagian 10; id ruang, bos, dan kemampuan sama dengan baris di `docs/ERD.md`; nama adegan sama dengan kelas di `docs/ARCHITECTURE.md`.

## 1. Alur layar

```mermaid
stateDiagram-v2
    state "Boot, muat content.bin dan aset awal" as Boot
    state "Klik untuk bermain" as ClickToPlay
    state "Judul (TitleScene)" as Title
    state "Pengaturan" as Settings
    state "Pilih slot (SlotSelectScene)" as SlotSelect
    state "Prolog siluet di layar" as Prologue
    state "Dunia (WorldScene)" as World
    state "Jeda (PauseScene)" as Pause
    state "Peta (MapScene)" as Map
    state "Mati, Bayang tertinggal" as Death
    state "Arena bos" as BossFight
    state "Hadiah kemampuan" as Reward
    state "Akhir cerita" as Ending
    state "Kredit (CreditsScene)" as Credits
    state "Lakon Ulang (BossRushScene)" as Encore
    state "Hasil dan rekor" as Results

    [*] --> Boot
    Boot --> ClickToPlay : build web
    Boot --> Title : build desktop
    Boot --> Encore : web dengan mode lakon-ulang
    ClickToPlay --> Title : klik atau tombol apa pun
    Title --> SlotSelect : Mulai
    Title --> Encore : Lakon Ulang, terbuka setelah tamat
    Title --> Settings : Pengaturan
    Settings --> Title : Kembali
    SlotSelect --> Prologue : slot kosong
    SlotSelect --> World : slot terisi, muncul di Perapian terakhir
    Prologue --> World : bisa dilewati
    World --> Pause : Esc atau Start
    Pause --> World : Lanjutkan
    Pause --> Map : Peta
    Pause --> Title : Keluar ke judul, game disimpan
    World --> Map : Tab
    Map --> World : Tab atau Kembali
    World --> Death : HP 0
    Death --> World : bangkit di Perapian terakhir
    World --> BossFight : masuk pintu arena
    BossFight --> Death : HP 0, Bayang di dalam pintu arena
    BossFight --> Reward : benang terakhir putus
    Reward --> World : simpan, pintu arena terbuka
    BossFight --> Ending : Sang Dalang kalah
    Ending --> Credits
    Credits --> Title : Lakon Ulang terbuka
    Encore --> Results : bos keempat kalah atau HP 0
    Results --> Encore : Ulangi
    Results --> Title : Selesai
```

Catatan:
- `Pause` dan `Map` adalah adegan overlay di atas `WorldScene` pada `SceneStack`: dunia tidak dibongkar dan langsung lanjut saat ditutup.
- Di mode sematan, kehilangan fokus iframe sama dengan menekan Jeda.
- Lakon Ulang dari landing (`?mode=lakon-ulang`) tidak memakai slot; hasilnya disimpan di `boss_rush_runs` dengan `slot` null.

## 2. Graf gerbang dunia dan kemampuan

24 ruang. Garis biasa: terbuka. Garis berlabel: butuh kemampuan atau syarat. Garis tebal: hadiah bos. Ruang bertanda ▲ punya Perapian.

```mermaid
flowchart LR
    subgraph HUB["0 Perkemahan Bara"]
        camp_01["camp_01 ▲ Perapian, toko"]
        camp_02["camp_02 Gerbang Menara"]
    end
    subgraph WOOD["1 Hutan Kelam"]
        wood_01["wood_01"]
        wood_02["wood_02 tebing, Jimat"]
        wood_03["wood_03 jurang duri"]
        wood_04["wood_04"]
        wood_05["wood_05 ▲"]
        wood_arena["wood_arena Sang Penenung"]
    end
    subgraph MIRE["2 Rawa Busuk"]
        mire_01["mire_01"]
        mire_02["mire_02 dinding, Jimat"]
        mire_03["mire_03 tebing tinggi"]
        mire_04["mire_04 ▲"]
        mire_arena["mire_arena Cacing Bara"]
    end
    subgraph CRYPT["3 Makam dan Katedral"]
        crypt_01["crypt_01"]
        crypt_02["crypt_02 ▲"]
        crypt_03["crypt_03"]
        crypt_04["crypt_04 poros vertikal"]
        crypt_05["crypt_05 ▲"]
        crypt_arena["crypt_arena Penjaga Makam"]
    end
    subgraph SPIRE["4 Menara Dalang"]
        spire_01["spire_01"]
        spire_02["spire_02"]
        spire_03["spire_03"]
        spire_04["spire_04 ▲"]
        spire_arena["spire_arena Sang Dalang"]
    end

    DASH{{"Lesat"}}
    DJUMP{{"Lompat Ganda"}}
    CLING{{"Cengkeram"}}

    camp_01 --- camp_02
    camp_01 --- wood_01
    wood_01 --- wood_02
    wood_02 --- wood_03
    wood_03 --- wood_04
    wood_04 --- wood_05
    wood_05 --- wood_arena
    wood_arena ==> DASH

    wood_03 ---|"Lesat"| mire_01
    mire_01 --- mire_02
    mire_02 --- mire_03
    mire_03 --- mire_04
    mire_04 --- mire_arena
    mire_arena ==> DJUMP

    mire_03 ---|"Lompat Ganda"| crypt_01
    crypt_01 --- crypt_02
    crypt_02 --- crypt_03
    crypt_03 --- crypt_05
    crypt_05 --- crypt_arena
    crypt_arena ==> CLING
    crypt_03 --- crypt_04
    crypt_04 ---|"Cengkeram, jalan pintas"| camp_02

    camp_02 ---|"3 bos kalah + Cengkeram"| spire_01
    spire_01 --- spire_02
    spire_02 --- spire_03
    spire_03 --- spire_04
    spire_04 --- spire_arena
```

Urutan yang dijamin validator (`docs/ERD.md` aturan R3, R4, R6):

| Langkah | Kemampuan yang dimiliki | Ruang baru yang terjangkau | Gerbang |
|---|---|---|---|
| 1 | - | Hub, Hutan Kelam (6) | - |
| 2 | Lesat | Rawa Busuk (5); Jimat di batu gantung `wood_02` dan kantong di ceruk `wood_04` (keduanya hanya terjangkau dengan Lesat) | `link.wood_03.bottom`: jurang duri, `required_ability_id = ability.dash` |
| 3 | Lesat, Lompat Ganda | Makam & Katedral (6) | `link.mire_03.top`: `ability.double_jump` |
| 4 | Ketiganya | Poros `crypt_04` ke hub; Jimat di dinding `mire_02` | `link.crypt_04.top`: `ability.wall_cling` |
| 5 | Ketiganya + 3 bos kalah | Menara Dalang (5) | `link.camp_02.door`: `ability.wall_cling`, `required_bosses = 3` |

Setiap arena bertautan langsung dengan ruang ber-Perapian (`wood_05`, `mire_04`, `crypt_05`, `spire_04`), memenuhi aturan "kurang dari 10 detik ke pintu arena".

## 3. Siklus pertarungan bos

```mermaid
flowchart TD
    rest["Perapian: simpan, HP dan Bara penuh"] --> walk["Jalan ke pintu arena, kurang dari 10 detik"]
    walk --> shadeQ{"Bayang menunggu di dalam pintu?"}
    shadeQ -->|ya| shadeHit["Tebas Bayang: Keping kembali"]
    shadeQ -->|tidak| enter
    shadeHit --> enter["Masuk arena: pintu menutup, kamera terkunci, benang turun"]
    enter --> introQ{"Pertemuan pertama?"}
    introQ -->|ya| intro["Intro siluet di layar latar, 2,5 detik"]
    introQ -->|tidak| pick
    intro --> pick["Pilih serangan fase aktif: bobot, jarak, larangan ulang"]
    pick --> tele["Telegraf: bayangan membesar di latar, bunyi, kilat. Min 300 ms di fase 1, 200 ms setelahnya"]
    tele --> act["Aktif: hitbox menyala sesuai attack_hitboxes"]
    act --> hurtQ{"Pemain terkena?"}
    hurtQ -->|ya| hurt["Hit-stop 83 ms, dorongan, i-frame 1 detik"]
    hurt --> deadQ{"HP pemain 0?"}
    deadQ -->|ya| death["Mati: Bayang di dalam pintu membawa semua Keping"]
    death --> rest
    deadQ -->|tidak| punish
    hurtQ -->|tidak| punish["Jendela hukuman: pemulihan + punish_ticks, min 250 ms"]
    punish --> hpQ{"HP bos melewati ambang fase?"}
    hpQ -->|tidak| pick
    hpQ -->|ya| snap["Benang putus: hit-stop 150 ms, guncangan kuat, bos limbung 0,5 detik"]
    snap --> lastQ{"Benang terakhir?"}
    lastQ -->|tidak| phase["Fase baru: backdrop dan cahaya berganti, serangan baru, lebih cepat"]
    phase --> pick
    lastQ -->|ya| win["Bos jatuh lunglai, gerak lambat, hadiah kemampuan, simpan, pintu terbuka"]
```

Siklus yang sama dipakai di Lakon Ulang, dengan tiga beda: tidak ada Perapian (HP penuh di awal, Bara diisi penuh antar bos), mati berarti percobaan selesai dan masuk ke Hasil, dan waktu tiap bos dicatat sebagai `boss_rush_splits`.
