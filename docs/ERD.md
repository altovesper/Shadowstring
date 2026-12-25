# ERD Shadowstring

Diperbarui 23 Des 2026 untuk tema dark fantasy, alur hub + 4 area, bos berfase, dan Lakon Ulang.

Game ini tidak memakai server basis data, tetapi datanya dirancang sebagai **model relasional** supaya integritasnya bisa diperiksa mesin, bukan hanya mata. Ada dua jenis data:

1. **Data konten** (hanya-baca). Ruang, tautan, dan penempatan entitas dibuat di LDtk; tabel lain (musuh, serangan, bos, jimat) berupa berkas JSON di `content/`. Keduanya divalidasi lalu dikonversi ke satu berkas biner ringkas (`content.bin`) oleh `tools/content_build` saat build. Game hanya membaca biner itu.
2. **Data simpanan** (baca-tulis). Satu berkas biner berversi per slot, ditambah pengaturan dan riwayat Lakon Ulang, di disk (desktop) atau IndexedDB lewat IDBFS (web).

Dokumen ini berpasangan dengan `docs/ARCHITECTURE.md`: setiap tabel di sini punya kelas atau struct yang memuatnya, dan bagian 5 menunjukkan pabrik yang mengubah baris menjadi objek.

## 1. Konvensi

- Nama tabel jamak `snake_case`, kolom `snake_case`, sesuai `../AGENTS.md` bagian 8.
- **Kunci konten berupa string stabil bernamespace** (`room.wood_03`, `boss.hexer`), bukan UUID. Alasannya: simpanan menyimpan kunci ini, jadi kunci harus tetap sama walau urutan atau isi konten berubah, dan harus terbaca saat meninjau data. Di biner, string diganti indeks `uint16` lewat tabel string; kunci string tetap dipakai di simpanan supaya simpanan lama cocok dengan build baru.
- Waktu dalam **tick** (120 per detik) untuk data permainan, dan milidetik untuk statistik. Posisi dalam piksel internal (resolusi 480 × 270).
- Kotak (hitbox) relatif terhadap titik asal aktor yang menghadap kanan; dicerminkan saat menghadap kiri.

**Penyesuaian terhadap konvensi bersama** (`../AGENTS.md` bagian 8, yang ditulis untuk produk SaaS Postgres):

| Konvensi | Di Shadowstring | Alasan |
|---|---|---|
| `id uuid` v7 | String stabil untuk konten; UUID v7 hanya untuk `boss_rush_runs` | Kunci konten harus terbaca dan stabil lintas build |
| `created_at`, `updated_at` | Hanya di data simpanan (`saved_at`, `started_at`) | Data konten adalah artefak build, waktunya ada di Git |
| Buku besar tambah-saja untuk uang | Keping dan Bara disimpan sebagai angka di slot | Bukan uang sungguhan; nilai berubah puluhan kali per menit dan hanya satu pemain yang menulis. Riwayat yang penting (bos, rekor waktu) tetap tercatat sebagai baris tambah-saja |
| Kolom pemilik + RLS | Tidak ada | Tidak ada server dan tidak ada multi-pengguna |

## 2. Diagram

```mermaid
erDiagram
    areas ||--|{ rooms : contains
    backdrops ||--|{ parallax_layers : stacks
    backdrops ||--o{ rooms : "drawn behind"
    rooms ||--o{ room_links : "exits through"
    rooms ||--o{ room_links : "entered by"
    abilities |o--o{ room_links : gates
    rooms ||--o{ entity_spawns : places
    enemy_types |o--o{ entity_spawns : "spawned as"
    bosses |o--o{ entity_spawns : "spawned as"
    pickups |o--o{ entity_spawns : "spawned as"
    charms |o--o{ pickups : "granted by"
    attacks ||--|{ attack_hitboxes : "hits with"
    attacks |o--o{ enemy_types : "used by"
    rooms ||--o| bosses : "arena of"
    abilities |o--o| bosses : "rewarded by"
    bosses ||--|{ boss_phases : "split into"
    backdrops |o--o{ boss_phases : lights
    boss_phases ||--|{ boss_attacks : "picks from"
    attacks ||--o{ boss_attacks : "frame data for"

    save_slots ||--o{ save_flags : records
    save_slots ||--o| save_shades : "may hold"
    rooms ||--o{ save_shades : "lies in"
    entity_spawns |o--o{ save_slots : "last rested at"
    save_slots |o--o{ boss_rush_runs : "started from"
    boss_rush_runs ||--|{ boss_rush_splits : "timed as"
    bosses ||--o{ boss_rush_splits : "fought in"
    save_flags }o..o| abilities : "kind ability"
    save_flags }o..o| bosses : "kind boss_defeated"
    save_flags }o..o| pickups : "kind pickup_taken"
    save_flags }o..o| rooms : "kind room_visited"
    save_flags }o..o| charms : "kind charm_equipped"

    areas {
        string id PK "area.gloomwood"
        string name_id
        string name_en
        int sort_order UK "0 hub, 1 to 4"
        bool is_hub
        string music_track
        string palette_lut
    }
    backdrops {
        string id PK "backdrop.gloomwood_day"
        string area_id FK
        color fog_color
        float fog_density "0 to 1"
        float light_flicker "0 to 1"
    }
    parallax_layers {
        string id PK
        string backdrop_id FK
        int z_order "unique per backdrop"
        string texture
        float depth_x "0 sky, 1 play, above 1 front"
        float depth_y
        int offset_y
        bool repeat_x
        float drift_x "px per s"
        color tint
        blend_mode blend "alpha or additive"
    }
    rooms {
        string id PK "room.wood_03"
        string area_id FK
        string backdrop_id FK
        string ldtk_iid UK
        int width_tiles "min 30"
        int height_tiles "min 17"
        int map_x
        int map_y
        bool is_arena
        bool is_dark
        int key_light_x
        int key_light_y
        color key_light_color
        int key_light_radius
    }
    room_links {
        string id PK "link.wood_03.right"
        string room_id FK
        link_edge edge "left right top bottom door"
        int span_from
        int span_to
        string target_room_id FK
        string target_link_id FK
        string required_ability_id FK "nullable"
        int required_bosses "0 to 3"
        bool one_way
    }
    entity_spawns {
        string id PK "spawn.wood_03.goblin_a"
        string room_id FK
        spawn_kind kind "enemy boss pickup campfire hazard"
        string enemy_type_id FK "nullable"
        string boss_id FK "nullable"
        string pickup_id FK "nullable"
        float x
        float y
        facing facing
        respawn_rule respawn "on_rest never on_enter"
        int patrol_px "nullable"
    }
    enemy_types {
        string id PK "enemy.goblin"
        string name_id
        string name_en
        string sprite_set
        int max_hp
        int contact_damage
        string attack_id FK "nullable"
        behavior behavior "patrol chase flyer ambush turret"
        float move_speed
        int aggro_range_px
        float knockback_resist "0 to 1"
        int shard_drop
        int ember_per_hit
    }
    attacks {
        string id PK "attack.player.slash"
        int startup_ticks
        int active_ticks
        int recovery_ticks
        int cancel_tick "nullable"
        int damage
        float knockback_x
        float knockback_y
        int hit_stop_ticks
        float shake_trauma
        telegraph telegraph "none flash shadow_grow floor_glow sound"
        string projectile_sprite "nullable"
        bool deflectable
    }
    attack_hitboxes {
        string attack_id PK, FK
        int idx PK
        int from_tick
        int to_tick
        int x
        int y
        int w
        int h
    }
    bosses {
        string id PK "boss.hexer"
        string name_id
        string name_en
        string title_id
        string title_en
        string arena_room_id FK, UK
        string sprite_set
        int max_hp
        bool is_mini
        bool is_final
        string reward_ability_id FK, UK "nullable"
        int intro_ticks
        int shard_reward
    }
    boss_phases {
        string id PK "phase.hexer.2"
        string boss_id FK
        int phase_index "1 to 3"
        int hp_threshold_pct "100 for phase 1"
        string backdrop_id FK "nullable"
        int stagger_ticks
        float speed_scale
        string music_layer
        string key_light_color
        float key_light_scale
    }
    boss_attacks {
        string id PK
        string phase_id FK
        string attack_id FK
        int weight
        int min_range_px
        int max_range_px
        int cooldown_ticks
        int punish_ticks
        int max_repeat
    }
    abilities {
        string id PK "ability.dash"
        string name_id
        string name_en
        int sort_order UK
        string class_key "factory key"
    }
    pickups {
        string id PK "pickup.wood_ledge_charm"
        pickup_kind kind "charm heart_shard ember_vessel shard_cache"
        string charm_id FK "nullable"
        int amount
        int price "nullable, shop in hub"
    }
    charms {
        string id PK "charm.mist_step"
        string name_id
        string name_en
        int slot_cost "1 to 3"
        charm_modifier modifier
        float magnitude
    }

    save_slots {
        int slot PK "1 to 3"
        int format_version
        datetime saved_at
        int play_time_ms
        string last_campfire_id FK
        int hp_max
        int hp
        int ember_max
        int ember
        int shards
        int charm_slots
        int deaths
        int completion_pct
        int checksum_crc32
    }
    save_flags {
        int slot PK, FK
        flag_kind kind PK
        string content_id PK
        int set_at_ms
    }
    save_shades {
        int slot PK, FK
        string room_id FK
        float x
        float y
        int shards
    }
    boss_rush_runs {
        string id PK "UUID v7"
        int slot FK "nullable, null from landing"
        datetime started_at
        bool finished
        int total_ms
        int hits_taken
        string build_version
    }
    boss_rush_splits {
        string run_id PK, FK
        int seq PK "1 to 4"
        string boss_id FK
        int time_ms
        int hits_taken
    }
    settings {
        int id PK "always 1"
        language language "id or en"
        bool reduced_motion
        float shake_scale "0 to 1"
        float music_volume
        float sfx_volume
        touch_side touch_side "left or right"
        string key_bindings
    }
```

Garis putus-putus (`save_flags` ke tabel konten) adalah referensi logis: `content_id` menunjuk tabel yang berbeda menurut `kind`. Integritasnya diperiksa kode saat memuat simpanan (bagian 4.2), bukan lewat kunci asing. `settings` berdiri sendiri tanpa relasi.

## 3. Tabel per entitas

Tipe: `string` (UTF-8), `int` (32 bit bertanda kecuali disebut), `float` (32 bit), `bool`, `color` (RGBA 8 bit), `enum` (daftar nilai tetap, disimpan `uint8`), `datetime` (detik Unix, 64 bit). Kolom tanpa tanda "null" wajib terisi.

### 3.1 Data konten

**`areas`**: satu baris per wilayah dunia. Dimuat sebagai `AreaDef`.

| Kolom | Tipe | Kunci | Batasan |
|---|---|---|---|
| `id` | string | PK | pola `area.<slug>` |
| `name_id`, `name_en` | string | | 1 sampai 32 karakter |
| `sort_order` | int | UK | 0 untuk hub, 1 sampai 4 untuk area; tepat satu baris `is_hub` dengan `sort_order` 0 |
| `is_hub` | bool | | |
| `music_track` | string | | kunci aset yang ada |
| `palette_lut` | string | | kunci tekstur LUT 8 × 1 untuk shader palet (8 tingkat terang, `docs/ART_DIRECTION.md` bagian 2.2) |

Isi: `area.ember_camp`, `area.gloomwood`, `area.rotmire`, `area.crypt`, `area.spire`.

**`backdrops`**: satu set lapis latar yang bisa dipakai banyak ruang dan fase bos. Dimuat sebagai `Backdrop`.

| Kolom | Tipe | Kunci | Batasan |
|---|---|---|---|
| `id` | string | PK | `backdrop.<slug>` |
| `area_id` | string | FK → `areas.id` | |
| `fog_color` | color | | |
| `fog_density`, `light_flicker` | float | | 0 sampai 1 |

**`parallax_layers`**: satu lapis gambar dalam backdrop. Dimuat sebagai `ParallaxLayer`.

| Kolom | Tipe | Kunci | Batasan |
|---|---|---|---|
| `id` | string | PK | |
| `backdrop_id` | string | FK → `backdrops.id` | |
| `z_order` | int | UK bersama `backdrop_id` | 0 = paling jauh |
| `texture` | string | | kunci aset yang tercatat di `assets/CREDITS.md` |
| `depth_x`, `depth_y` | float | | 0 sampai 1,6. 0 = diam (langit), 1 = bergerak bersama lapis main, di atas 1 = lapis depan yang lewat lebih cepat. `depth_x` adalah faktor kedalaman di `docs/ART_DIRECTION.md` bagian 7; `depth_y` bawaannya `depth_x × 0,5` |
| `offset_y` | int | | geser vertikal dalam piksel |
| `repeat_x` | bool | | lapis diulang mendatar |
| `drift_x` | float | | gerak sendiri px/s (kabut), boleh 0 |
| `tint` | color | | |
| `blend` | enum `blend_mode` | | `alpha`, `additive` |
| `src_y` | int | | baris awal potongan dari gambar sumber, bawaan 0 (ditambahkan 23 Des 2026 untuk lapis depan yang dipotong dari lukisan latar) |
| `scale` | int | | 1 atau 2, pembesaran bilangan bulat, bawaan 1 |
| `blur` | bool | | lapis dikaburkan 1 px saat dimuat, bawaan false |

`texture` boleh berupa `procedural:<nama>` (kabut, cahaya) untuk tekstur yang dibuat kode saat dimuat; tidak perlu baris lisensi karena tidak berasal dari paket.

Nilai bawaan semua area (`docs/ART_DIRECTION.md` bagian 7): langit 0,02; siluet jauh 0,12; siluet tengah 0,28; dinding belakang 0,48; dekat 0,72; lapis main 1,0 (tilemap, bukan baris); lapis depan 1,35.

**`rooms`**: satu layar atau lebih yang dibatasi tautan. Dimuat sebagai `Room` lewat `RoomFactory`.

| Kolom | Tipe | Kunci | Batasan |
|---|---|---|---|
| `id` | string | PK | `room.<area>_<nn>` atau `room.<area>_arena` |
| `area_id` | string | FK → `areas.id` | |
| `backdrop_id` | string | FK → `backdrops.id` | |
| `ldtk_iid` | string | UK | iid level LDtk, untuk melacak balik ke editor |
| `width_tiles`, `height_tiles` | int | | minimal 30 × 17 (satu layar 480 × 270) |
| `map_x`, `map_y` | int | | posisi di peta; tidak tumpang tindih dengan ruang lain |
| `is_arena` | bool | | benar hanya bila ada bos yang `arena_room_id`-nya ruang ini |
| `is_dark` | bool | | ruang gelap: hanya terang 64 px di sekitar Pahlawan dan cahaya titik (`docs/ART_DIRECTION.md` bagian 6) |
| `key_light_x`, `key_light_y` | int | | posisi sumber cahaya utama ruang, boleh di luar ruang (bulan) |
| `key_light_color` | color | | |
| `key_light_radius` | int | | > 0 |

**`room_links`**: satu pintu atau tepi keluar. Setiap tautan punya pasangan di ruang tujuan.

| Kolom | Tipe | Kunci | Batasan |
|---|---|---|---|
| `id` | string | PK | `link.<room>.<edge>[_n]` |
| `room_id` | string | FK → `rooms.id` | |
| `edge` | enum `link_edge` | | `left`, `right`, `top`, `bottom`, `door` |
| `span_from`, `span_to` | int | | rentang tile di sepanjang tepi; `span_from < span_to` |
| `target_room_id` | string | FK → `rooms.id` | bukan ruang yang sama |
| `target_link_id` | string | FK → `room_links.id` | tautan pasangan di ruang tujuan |
| `required_ability_id` | string null | FK → `abilities.id` | kemampuan untuk melewati |
| `required_bosses` | int | | jumlah bos yang harus sudah kalah, 0 sampai 3 (Gerbang Menara: 3) |
| `one_way` | bool | | tautan satu arah (jalan pintas yang dibuka dari satu sisi) |
| `sealed` | bool | | jalan ke ruang yang belum ada di build ini (`areas.planned_rooms`); digambar tertutup dengan petunjuk syaratnya, tanpa pasangan dan tanpa R2 |

**`entity_spawns`**: penempatan apa pun di ruang. Dibuat di LDtk; dimuat sebagai turunan `Entity` lewat `EntityFactory`.

| Kolom | Tipe | Kunci | Batasan |
|---|---|---|---|
| `id` | string | PK | `spawn.<room>.<slug>` |
| `room_id` | string | FK → `rooms.id` | |
| `kind` | enum `spawn_kind` | | `enemy`, `boss`, `pickup`, `campfire`, `hazard` |
| `enemy_type_id` | string null | FK → `enemy_types.id` | terisi bila dan hanya bila `kind = enemy` |
| `boss_id` | string null | FK → `bosses.id` | terisi bila dan hanya bila `kind = boss` |
| `pickup_id` | string null | FK → `pickups.id` | terisi bila dan hanya bila `kind = pickup` |
| `x`, `y` | float | | di dalam batas ruang, tidak di dalam tile padat |
| `facing` | enum | | `left`, `right` |
| `respawn` | enum `respawn_rule` | | `on_rest` (musuh biasa), `never` (pickup, bos), `on_enter` |
| `patrol_px` | int null | | jarak patroli untuk perilaku `patrol` |

**`enemy_types`**: arketipe musuh (pola Type Object). Dimuat sebagai `EnemyArchetype`, dipakai bersama oleh semua `Enemy` jenis itu.

| Kolom | Tipe | Kunci | Batasan |
|---|---|---|---|
| `id` | string | PK | `enemy.<slug>` |
| `name_id`, `name_en` | string | | |
| `sprite_set` | string | | kunci aset animasi |
| `max_hp` | int | | 1 sampai 40 |
| `contact_damage` | int | | 0 sampai 2 |
| `attack_id` | string null | FK → `attacks.id` | null untuk musuh yang hanya menabrak |
| `behavior` | enum | | `patrol`, `chase`, `flyer`, `ambush` (Peti Penipu), `turret` |
| `move_speed` | float | | px/s |
| `aggro_range_px` | int | | |
| `knockback_resist` | float | | 0 sampai 1 |
| `shard_drop`, `ember_per_hit` | int | | ≥ 0 |
| `body` | rect | | kotak tabrakan relatif terhadap kaki, menghadap kanan (ditambahkan 23 Des 2026) |
| `hurtbox` | rect | | kotak kena, lebih kecil dari sprite (pilar 2) |
| `attack_range_px` | int | | jarak mulai mengayun, bawaan 32 |

Isi: goblin, mushroom, flying_eye, slime, fire_worm, rat, skeleton, ghost, bat, mimic, skeleton_elite, goblin_elite.

**`attacks`**: data bingkai untuk **setiap** serangan, milik pemain, musuh, maupun bos. Satu sumber kebenaran, sehingga aturan hitbox dan hit-stop sama untuk semua. Dimuat sebagai `FrameData` oleh `AttackLibrary`.

| Kolom | Tipe | Kunci | Batasan |
|---|---|---|---|
| `id` | string | PK | `attack.<pemilik>.<slug>` |
| `startup_ticks` | int | | ≥ 1 |
| `active_ticks` | int | | ≥ 1 |
| `recovery_ticks` | int | | ≥ 0 |
| `cancel_tick` | int null | | bila terisi: ≥ `startup_ticks + active_ticks` dan ≤ total |
| `damage` | int | | ≥ 0 |
| `knockback_x`, `knockback_y` | float | | px/s |
| `hit_stop_ticks` | int | | 0 sampai 30 |
| `shake_trauma` | float | | 0 sampai 1 |
| `telegraph` | enum | | `none`, `flash`, `shadow_grow`, `floor_glow`, `sound` |
| `projectile_sprite` | string null | | terisi bila serangan melepas proyektil |
| `deflectable` | bool | | proyektil bisa ditangkis Tebas |

**`attack_hitboxes`**: kotak yang menyala dalam jendela tertentu dari satu serangan. Satu serangan bisa punya beberapa kotak (misalnya sabetan sabit yang menyapu).

| Kolom | Tipe | Kunci | Batasan |
|---|---|---|---|
| `attack_id` | string | PK, FK → `attacks.id` | |
| `idx` | int | PK | 0, 1, 2, ... berurutan |
| `from_tick`, `to_tick` | int | | `startup ≤ from_tick < to_tick ≤ startup + active` |
| `x`, `y`, `w`, `h` | int | | piksel relatif titik asal menghadap kanan; `w, h > 0` |

**`bosses`**: satu baris per bos. Dimuat sebagai `Boss` lewat `BossFactory`.

| Kolom | Tipe | Kunci | Batasan |
|---|---|---|---|
| `id` | string | PK | `boss.<slug>` |
| `name_id`, `name_en` | string | | |
| `arena_room_id` | string | FK → `rooms.id`, UK | ruang dengan `is_arena` |
| `sprite_set` | string | | |
| `max_hp` | int | | |
| `is_mini`, `is_final` | bool | | tidak keduanya benar; tepat satu bos `is_final` |
| `reward_ability_id` | string null | FK → `abilities.id`, UK | kosong untuk bos akhir dan untuk bos yang kemampuannya sudah dimiliki sejak awal (Sang Penenung, sejak 25 Des 2026) |
| `intro_ticks` | int | | ≤ 300 |
| `shard_reward` | int | | |

Isi: `boss.hexer` (Sang Penenung), `boss.ember_worm` (Cacing Bara, mini), `boss.crypt_warden` (Penjaga Makam), `boss.puppeteer` (Sang Dalang, akhir).

**`boss_phases`**: satu fase = satu benang bayang. Dimuat sebagai `BossPhase`.

| Kolom | Tipe | Kunci | Batasan |
|---|---|---|---|
| `id` | string | PK | `phase.<boss>.<n>` |
| `boss_id` | string | FK → `bosses.id` | |
| `phase_index` | int | UK bersama `boss_id` | berurutan dari 1; 3 fase untuk bos utama dan akhir, 2 untuk mini |
| `hp_threshold_pct` | int | | fase 1 = 100; turun tegas per fase (misalnya 100, 66, 33) |
| `backdrop_id` | string null | FK → `backdrops.id` | latar dan cahaya fase; null = tetap |
| `stagger_ticks` | int | | waktu limbung saat benang putus, 30 sampai 120 |
| `speed_scale` | float | | 1,0 sampai 1,4 |
| `music_layer` | string | | lapis musik yang dinyalakan |
| `key_light_color` | string | | `#RRGGBB`, cahaya kunci arena selama fase ini |
| `key_light_scale` | float | | kekuatan cahaya kunci, 1,0 = seperti ruang |

**`boss_attacks`**: serangan yang bisa dipilih dalam satu fase. Data bingkainya diambil dari `attacks` lewat `attack_id`; tabel ini menambah aturan pemilihan dan jendela hukuman.

| Kolom | Tipe | Kunci | Batasan |
|---|---|---|---|
| `id` | string | PK | |
| `phase_id` | string | FK → `boss_phases.id` | |
| `attack_id` | string | FK → `attacks.id` | `telegraph` serangan ini bukan `none` |
| `weight` | int | | ≥ 1 |
| `min_range_px`, `max_range_px` | int | | `min < max` |
| `cooldown_ticks` | int | | ≥ 0 |
| `punish_ticks` | int | | tambahan waktu rentan setelah pemulihan, ≥ 0 |
| `max_repeat` | int | | 1 sampai 2 |

**`abilities`**: tiga kemampuan. Dimuat sebagai turunan `Ability` lewat `AbilityFactory` (`class_key` = `Dash`, `DoubleJump`, `WallCling`).

| Kolom | Tipe | Kunci | Batasan |
|---|---|---|---|
| `id` | string | PK | `ability.<slug>` |
| `name_id`, `name_en` | string | | Lesat / Dash, Lompat Ganda / Double Jump, Cengkeram / Wall Cling |
| `sort_order` | int | UK | 1, 2, 3, urutan didapat |
| `class_key` | string | | terdaftar di `AbilityFactory` |
| `starting` | bool | | dimiliki sejak awal permainan; Lesat `true` sejak 25 Des 2026 |

**`pickups`**: apa yang diberikan sebuah benda. Penempatannya lewat `entity_spawns`.

| Kolom | Tipe | Kunci | Batasan |
|---|---|---|---|
| `id` | string | PK | `pickup.<slug>` |
| `kind` | enum | | `charm`, `heart_shard`, `ember_vessel`, `shard_cache` |
| `charm_id` | string null | FK → `charms.id` | terisi bila dan hanya bila `kind = charm` |
| `amount` | int | | 1 untuk benda, jumlah Keping untuk `shard_cache` |
| `price` | int null | | terisi bila dijual di hub; null bila ditemukan di dunia |

**`charms`**: enam Jimat.

| Kolom | Tipe | Kunci | Batasan |
|---|---|---|---|
| `id` | string | PK | `charm.<slug>` |
| `name_id`, `name_en` | string | | |
| `slot_cost` | int | | 1 sampai 3 |
| `modifier` | enum | | `dash_iframes`, `slash_reach`, `ember_gain`, `heal_speed`, `shard_magnet`, `stagger_damage` |
| `magnitude` | float | | arti tergantung `modifier` (tick, persen, atau jumlah) |

Isi: Langkah Kabut (`dash_iframes`, 12 tick, 2 slot), Bilah Panjang (`slash_reach`, +20%, 2), Lidah Bara (`ember_gain`, +1, 2), Rawat Cepat (`heal_speed`, −35%, 1), Magnet Keping (`shard_magnet`, 2×, 1), Pemutus Benang (`stagger_damage`, +25%, 3).

### 3.2 Data simpanan

**`save_slots`**: keadaan pemain per slot. Dimuat sebagai `SaveData` oleh `SaveSystem`.

| Kolom | Tipe | Kunci | Batasan |
|---|---|---|---|
| `slot` | int | PK | 1 sampai 3 |
| `format_version` | int | | ≤ versi build; lebih lama dimigrasikan |
| `saved_at` | datetime | | |
| `play_time_ms` | int | | |
| `last_campfire_id` | string | FK → `entity_spawns.id` | spawn dengan `kind = campfire` |
| `hp_max`, `hp` | int | | 5 ≤ `hp_max` ≤ 7; 1 ≤ `hp` ≤ `hp_max` |
| `ember_max`, `ember` | int | | `ember_max` ∈ {9, 12, 15}; 0 ≤ `ember` ≤ `ember_max` |
| `shards` | int | | ≥ 0 |
| `charm_slots` | int | | 3 |
| `deaths` | int | | ≥ 0 |
| `completion_pct` | int | | 0 sampai 100; disimpan ulang dari bendera agar menu slot tidak perlu menghitung |
| `checksum_crc32` | int (tanpa tanda) | | CRC32 seluruh isi slot |

**`save_flags`**: semua yang "sudah terjadi", sebagai satu himpunan. Satu tabel menggantikan tujuh tabel kecil, sehingga format biner sederhana dan menambah jenis bendera tidak mengubah format.

| Kolom | Tipe | Kunci | Batasan |
|---|---|---|---|
| `slot` | int | PK, FK → `save_slots.slot` | |
| `kind` | enum `flag_kind` | PK | `ability`, `boss_defeated`, `pickup_taken`, `room_visited`, `room_mapped`, `link_opened`, `charm_owned`, `charm_equipped`, `story_seen` |
| `content_id` | string | PK | menunjuk tabel sesuai `kind` |
| `set_at_ms` | int | | `play_time_ms` saat bendera dipasang |

**`save_shades`**: Bayang yang tertinggal, paling banyak satu per slot.

| Kolom | Tipe | Kunci | Batasan |
|---|---|---|---|
| `slot` | int | PK, FK → `save_slots.slot` | PK sekaligus menjamin paling banyak satu |
| `room_id` | string | FK → `rooms.id` | |
| `x`, `y` | float | | di arena: dipindah ke titik di dalam pintu |
| `shards` | int | | > 0 (Bayang tanpa Keping tidak dibuat) |

**`boss_rush_runs`**: satu percobaan Lakon Ulang, tambah-saja.

| Kolom | Tipe | Kunci | Batasan |
|---|---|---|---|
| `id` | string | PK | UUID v7, terurut waktu |
| `slot` | int null | FK → `save_slots.slot` | null bila dimulai dari landing |
| `started_at` | datetime | | |
| `finished` | bool | | benar bila keempat bos kalah |
| `total_ms` | int | | jumlah `time_ms` split |
| `hits_taken` | int | | |
| `build_version` | string | | rekor dari build berbeda ditampilkan terpisah |

**`boss_rush_splits`**: waktu per bos dalam satu percobaan.

| Kolom | Tipe | Kunci | Batasan |
|---|---|---|---|
| `run_id` | string | PK, FK → `boss_rush_runs.id` | |
| `seq` | int | PK | 1 sampai 4, berurutan |
| `boss_id` | string | FK → `bosses.id` | urutan tetap: hexer, ember_worm, crypt_warden, puppeteer |
| `time_ms`, `hits_taken` | int | | |

**`settings`**: pengaturan perangkat, satu baris.

| Kolom | Tipe | Kunci | Batasan |
|---|---|---|---|
| `id` | int | PK | selalu 1 |
| `language` | enum | | `id`, `en` |
| `reduced_motion` | bool | | awalnya mengikuti `prefers-reduced-motion` |
| `shake_scale`, `music_volume`, `sfx_volume` | float | | 0 sampai 1 |
| `touch_side` | enum | | `left`, `right` |
| `key_bindings` | string | | daftar pasangan aksi dan tombol yang sudah diserialisasi |

### 3.3 Catatan irisan hub dan Hutan Kelam (23 Des 2026)

Yang sudah dibaca game dari `content/` dan berbeda dari rancangan di atas:

- **`rooms.props`**: dekor yang digambar kode atau diambil dari aset Gothicvania, kolom `kind`, `x`, `y`, `flip`. Perkemahan: `tent`, `big_tent`, `cart`, `lamp_post` (lampu bertiang dengan genangan cahaya di tanah), `lantern`, `crates`, `log_seat`, `stone_ring`, `woodpile`, `banner`, `rack`, `signpost`, `bench`. Hutan: `statue`, `grave_1` sampai `grave_4`, `grave_cross`, `dead_tree`, `mossy_tree`, `bush`, `column`, `cage`. Bukan entitas: tidak punya tabrakan dan tidak disimpan.
- **Tile ruang**: `.` udara, `#` tanah padat (hanya menempel ke tepi ruang atau undakan, tidak pernah gundukan kecil yang mengambang), `S` batu pahatan padat (tiang jembatan, tangga, dan tembok runtuh), `L` batang pohon tumbang padat (satu baris), `^` duri (bahaya; pahlawan terluka dan kembali ke pijakan aman terakhir), `F` dinding palsu (padat di mata, tembus saat dilewati; menyembunyikan rahasia). Lempeng batu tipis yang melayang digantung rantai dari kanopi.
- **`entity_spawns.kind`** menambah `pickup` (FK `pickup_id`) dan `shop` (lapak Peta, tanpa NPC).
- **`pickups`** saat ini: dua `shard_cache` (25 dan 45 Keping) dan satu `charm` (Jimat Lidah Bara di tebing `room.wood_02`). Diambil sekali, dicatat sebagai `save_flags` `pickup_taken`.
- **`abilities`** berisi ketiga kemampuan dengan `hint_id` (teks kartu hadiah). Baru Lesat yang diberikan bos; dua lainnya hanya menjadi syarat jalan tertutup.
- **Berkas simpanan** (`src/data/SaveCodec.cpp`): `SSAV`, versi u16, cadangan u16, panjang isi u32, isi, CRC32 isi. Versi 2. Slot di `slot_N.sav` dengan cadangan `slot_N.bak` yang hanya ditimpa bila berkas lama masih utuh. Desktop di `%APPDATA%/Shadowstring` (Linux: `~/.local/share/shadowstring`), web di `/saves` (IDBFS) dengan `FS.syncfs` setelah setiap simpan. Migrasi v1 → v2 dan pemulihan dari cadangan diuji di `tests/test_save.cpp`.

## 4. Aturan integritas

### 4.1 Saat build (`tools/content_build --validate`)

Build gagal dengan pesan yang menyebut tabel, baris, dan cara memperbaikinya. Setiap aturan punya uji doctest dengan data rusak yang sengaja dibuat.

| # | Aturan | Cara cek |
|---|---|---|
| R1 | Setiap PK unik, setiap FK menunjuk baris yang ada, setiap UK unik | Indeks hash per tabel |
| R2 | **Pintu dua arah**: `target_link_id` dari tautan tujuan menunjuk balik ke tautan ini, tepi berlawanan (`left`↔`right`, `top`↔`bottom`, `door`↔`door`), panjang rentang sama. Pengecualian: `one_way` | Per tautan |
| R3 | **Keterjangkauan**: dengan semua kemampuan dan semua bos kalah, setiap ruang bisa dicapai dari `room.camp_01` | BFS di graf ruang |
| R4 | **Bebas kunci mati**: telusuri keadaan (ruang, himpunan kemampuan, jumlah bos kalah) mulai dari `room.camp_01` tanpa kemampuan. Setiap arena bos harus terjangkau hanya dengan kemampuan yang hadiahnya sudah didapat sebelumnya, dan dari setiap ruang yang terjangkau selalu ada jalan kembali ke sebuah Perapian | BFS bertahap per `abilities.sort_order` |
| R5 | `entity_spawns`: tepat satu FK terisi sesuai `kind` (tidak ada untuk `campfire` dan `hazard`); spawn bos hanya di ruang `is_arena`; posisi di dalam ruang dan tidak di tile padat | Cek IntGrid LDtk |
| R6 | Setiap area punya minimal satu Perapian; setiap arena punya Perapian di ruang yang bertautan langsung dengannya, dengan jarak jalan ≤ 1.500 px (kurang dari 10 detik pada 150 px/s) | Jarak dari spawn Perapian ke tautan arena |
| R7 | `attacks`: `startup ≥ 1`, `active ≥ 1`; setiap `attack_hitboxes` berada di dalam jendela aktif; `cancel_tick` (bila ada) tidak sebelum akhir jendela aktif | Per serangan |
| R8 | **Keadilan bos**: setiap `boss_attacks` punya telegraf bukan `none`; `startup_ticks / speed_scale` ≥ 36 di fase 1 dan ≥ 24 di fase lain; `recovery_ticks + punish_ticks` ≥ 30; setiap fase punya minimal 2 serangan | Per baris, dengan skala fase |
| R9 | `boss_phases`: `phase_index` berurutan dari 1; `hp_threshold_pct` fase 1 = 100 lalu turun tegas; jumlah fase 3 (utama dan akhir) atau 2 (mini) | Per bos |
| R10 | **Paralaks**: setiap backdrop punya ≥ 5 lapis dengan `depth_x < 1` dan ≥ 1 lapis dengan `depth_x > 1`; `z_order` unik; `depth_x` tidak turun saat `z_order` naik (yang jauh selalu lebih lambat) | Per backdrop |
| R11 | `abilities.sort_order` berurutan 1 sampai 3; setiap kemampuan dimiliki sejak awal (`starting`) atau jadi hadiah tepat satu bos; tepat satu bos `is_final` tanpa hadiah | Lintas tabel |
| R12 | Setiap kunci aset (`texture`, `sprite_set`, `music_track`, `palette_lut`, `projectile_sprite`) ada di `assets/` **dan** punya baris di `assets/CREDITS.md` dengan lisensi CC0, CC BY, CC BY-SA, atau OFL | Cocokkan dengan tabel kredit |
| R13 | Ruang minimal 30 × 17 tile; `map_x`, `map_y` ruang tidak tumpang tindih | Per ruang |
| R14 | **Bisa dilewati**: dari setiap pintu samping, setiap pintu samping lain yang tidak disegel terjangkau dengan lompatan yang nyaman (kecepatan lompat 89 %, lari 90 %, tanpa koreksi sudut), dan setiap pickup, Perapian, dan lapak berdiri di pijakan yang terjangkau. Pickup yang hanya terjangkau dengan Lesat dicatat sebagai alasan untuk kembali | Simulasi busur lompat per pijakan (`src/world/Traversal.cpp`), sama dengan fisika pemain |
| R15 | **Tanpa jebakan**: dari setiap pijakan yang terjangkau selalu ada jalan kembali ke sebuah pintu | Graf pijakan yang sama, ditelusuri mundur |
| R16 | Ruang minimal selebar dan setinggi satu layar, supaya kamera tidak pernah menampilkan kekosongan | Per ruang |
| R17 | Pintu samping yang berpasangan punya lantai di baris peta yang sama (`map_y + span_to`), supaya pahlawan keluar dan masuk di ketinggian yang sama | Per pasangan tautan |

Kedua rute di `tests/routes/` direkam dengan input papan ketik saja dan diputar ulang oleh `tests/test_traversal.cpp`: dari Perapian perkemahan ke Gerbang Menara, kembali, lalu seluruh hutan sampai arena; dan setelah Sang Penenung kalah, dari arena pulang ke perkemahan sambil mengambil dua rahasia Lesat.

### 4.2 Saat memuat simpanan (`SaveSystem::load`)

Simpanan yang rusak tidak pernah membuat game crash. Pemain mendapat pesan yang menyebut slot dan apa yang dilakukan ("Slot 2 rusak. Cadangan terakhir dari 07.15 dipakai.").

1. CRC32 salah: slot ditandai rusak, cadangan terakhir (`slot_N.bak`, ditulis sebelum setiap simpan) dipakai.
2. `format_version` lebih lama: migrasi berurutan `v1 → v2 → ...`, masing-masing fungsi murni yang diuji.
3. `content_id` di `save_flags` yang tidak ada di build ini (konten dihapus): dibuang dan dicatat di log, bukan galat.
4. Jumlah `slot_cost` Jimat yang ber-bendera `charm_equipped` melebihi `charm_slots`: semua Jimat dilepas, pemain diberi tahu.
5. `last_campfire_id` tidak valid: pemain mulai di `spawn.camp_01.campfire`.

## 5. Dari baris ke objek

Pemuatan selalu satu arah: biner → baris (struct POD) → pabrik → objek yang dimiliki `unique_ptr`. Baris tidak pernah diubah saat game berjalan; objek menyimpan referensi baca-saja ke barisnya. Kelas dan kepemilikan dijelaskan di `docs/ARCHITECTURE.md` bagian 2 dan 4.

| Tabel | Struct baris (`data/Rows.hpp`) | Pabrik | Objek hasil | Kapan |
|---|---|---|---|---|
| `areas` | `AreaRow` | (langsung) | `AreaDef` | Saat `ContentDb` dimuat |
| `backdrops` + `parallax_layers` | `BackdropRow`, `ParallaxLayerRow` | `RoomFactory` | `Backdrop` berisi `ParallaxLayer` | Saat masuk ruang atau ganti fase bos |
| `rooms` + tilemap LDtk | `RoomRow` | `RoomFactory::build` | `unique_ptr<Room>` | Saat transisi ruang |
| `room_links` | `RoomLinkRow` | `RoomFactory` | `RoomLink` (nilai, di dalam `Room`) | Bersama ruang |
| `entity_spawns` | `SpawnRow` | `EntityFactory::create` (registri per `kind`) | `Enemy`, `Boss`, `Pickup`, `Campfire`, `Hazard` | Bersama ruang, disaring bendera simpanan |
| `enemy_types` | `EnemyTypeRow` | `EntityFactory` | `EnemyArchetype` (dibagi) + `Enemy` | Arketipe sekali per muat, `Enemy` per spawn |
| `attacks` + `attack_hitboxes` | `AttackRow`, `HitboxRow` | `AttackLibrary` | `FrameData` (nilai, dibagi) | Sekali saat `ContentDb` dimuat |
| `bosses` + `boss_phases` + `boss_attacks` | `BossRow`, `PhaseRow`, `BossAttackRow` | `BossFactory` | `Boss` berisi `BossPhase` dan `ShadowStrings` | Saat spawn bos |
| `abilities` | `AbilityRow` | `AbilityFactory::make(class_key)` | `unique_ptr<Ability>` (`Dash`, ...) | Saat kemampuan didapat atau simpanan dimuat |
| `pickups`, `charms` | `PickupRow`, `CharmRow` | `EntityFactory` | `Pickup`; `CharmDef` untuk menu | Bersama ruang |
| `save_*` | `SaveData` | `SaveCodec::decode` | `SaveData` + `WorldFlags` (himpunan hash per `kind`) | Saat memilih slot |
| `boss_rush_*` | `RunRecord` | `SaveCodec` | `BossRushScene` membaca rekor | Saat membuka Lakon Ulang |

Contoh jalur satu baris `entity_spawns` berjenis `enemy`:

1. `RoomFactory::build("room.wood_03")` membaca `RoomRow` dan semua `SpawnRow` milik ruang itu.
2. Spawn dengan `respawn = never` yang sudah ber-bendera `pickup_taken` atau `boss_defeated` dilewati.
3. `EntityFactory::create(row)` memilih pembuat yang terdaftar untuk `spawn_kind::enemy`.
4. Pembuat itu mengambil `EnemyArchetype` untuk `enemy_type_id` (HP, kecepatan, perilaku) dan `FrameData` untuk `attack_id` dari `AttackLibrary`.
5. Hasilnya `std::make_unique<Enemy>(archetype, frameData, spawnPoint)` dengan `AiController` sesuai `behavior`, diserahkan ke `Room::spawn`, yang memilikinya sampai ruang dibongkar.
