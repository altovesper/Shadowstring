# ERD Shadowstring

Game ini tidak memakai server basis data. Datanya ada dua jenis, dan keduanya dirancang sebagai model relasional supaya integritasnya bisa diperiksa:

1. **Data konten** (hanya-baca): dibuat di editor LDtk dan berkas tabel, divalidasi dan dikonversi ke biner saat build oleh `tools/`.
2. **Data simpanan** (baca-tulis): satu berkas biner berversi per slot, di disk (desktop) atau IndexedDB (web).

Kunci konten memakai `id` string yang stabil (`room.rawa_03`) supaya simpanan lama tetap cocok setelah konten diubah.

```mermaid
erDiagram
    areas ||--|{ rooms : contains
    rooms ||--o{ room_exits : has
    room_exits }o--|| rooms : "leads to"
    abilities ||--o{ room_exits : "required by"
    rooms ||--o{ spawns : places
    enemy_types ||--o{ spawns : "spawned as"
    rooms ||--o| lamps : "may hold"
    rooms ||--o{ pickups : contains
    carvings ||--o{ pickups : "granted by"
    abilities ||--o{ pickups : "granted by"
    bosses ||--|| rooms : "fought in"
    bosses ||--o| abilities : rewards
    enemy_types ||--o{ attack_patterns : uses
    bosses ||--o{ attack_patterns : uses

    save_slots ||--|| player_states : stores
    lamps ||--o{ player_states : "last rested at"
    save_slots ||--o{ unlocked_abilities : records
    abilities ||--o{ unlocked_abilities : ""
    save_slots ||--o{ owned_carvings : records
    carvings ||--o{ owned_carvings : ""
    save_slots ||--o{ collected_pickups : records
    pickups ||--o{ collected_pickups : ""
    save_slots ||--o{ visited_rooms : records
    rooms ||--o{ visited_rooms : ""
    save_slots ||--o{ defeated_bosses : records
    bosses ||--o{ defeated_bosses : ""
    save_slots ||--o| dropped_shades : "may have"
    rooms ||--o{ dropped_shades : "lies in"
    save_slots ||--|| play_stats : tracks

    areas {
        string id PK "area.rawa_debog"
        string name_id
        string name_en
        string music_track
        color ambient_tint
    }
    rooms {
        string id PK "room.rawa_03"
        string area_id FK
        int width_tiles
        int height_tiles
        bool is_dark
        int map_x
        int map_y
    }
    room_exits {
        string id PK
        string room_id FK
        string target_room_id FK
        string target_exit_id
        exit_side side "left | right | up | down | door"
        string required_ability_id FK "nullable"
    }
    abilities {
        string id PK "ability.sabet"
        string name_id
        string name_en
        int order
    }
    enemy_types {
        string id PK
        string name_id
        int max_hp
        int contact_damage
        int keping_drop
        int pijar_per_hit
    }
    attack_patterns {
        string id PK
        string owner_id "enemy_type or boss"
        int windup_ms
        int active_ms
        int recovery_ms
        int damage
    }
    spawns {
        string id PK
        string room_id FK
        string enemy_type_id FK
        float x
        float y
        bool respawns_on_rest
    }
    lamps {
        string id PK "lamp.blencong_02"
        string room_id FK
        float x
        float y
    }
    pickups {
        string id PK
        string room_id FK
        pickup_kind kind "ability | carving | keping_cache | pijar_vessel"
        string ability_id FK "nullable"
        string carving_id FK "nullable"
        int amount
    }
    carvings {
        string id PK "carving.tatah_cepat"
        string name_id
        string name_en
        int slot_cost
        string effect "data-driven modifier key"
    }
    bosses {
        string id PK "boss.buto_debog"
        string room_id FK
        int max_hp
        int phases
        string reward_ability_id FK "nullable"
    }

    save_slots {
        int slot PK "1..3"
        int format_version
        datetime saved_at
        int checksum_crc32
    }
    player_states {
        int slot PK, FK
        string last_lamp_id FK
        int max_hp
        int hp
        int pijar
        int keping
        int carving_slots
    }
    unlocked_abilities {
        int slot PK, FK
        string ability_id PK, FK
        datetime unlocked_at
    }
    owned_carvings {
        int slot PK, FK
        string carving_id PK, FK
        bool equipped
    }
    collected_pickups {
        int slot PK, FK
        string pickup_id PK, FK
    }
    visited_rooms {
        int slot PK, FK
        string room_id PK, FK
        bool mapped
    }
    defeated_bosses {
        int slot PK, FK
        string boss_id PK, FK
        int attempts
        int time_ms
    }
    dropped_shades {
        int slot PK, FK
        string room_id FK
        float x
        float y
        int keping
    }
    play_stats {
        int slot PK, FK
        int play_time_ms
        int deaths
        int damage_taken
        int completion_pct
    }
```

## Aturan integritas (diperiksa `tools/validate` saat build)

- Setiap `room_exits.target_exit_id` ada dan menunjuk balik ke ruang asal (pintu dua arah), kecuali ditandai satu arah.
- Semua ruang bisa dicapai dari ruang awal bila semua kemampuan sudah dimiliki; dan **tidak ada kunci mati**: kemampuan yang dibutuhkan untuk keluar dari sebuah area bisa didapat sebelum atau di area itu (dicek dengan penelusuran graf per urutan kemampuan).
- `pickups` tepat satu dari `ability_id` / `carving_id` terisi sesuai `kind`.
- Jumlah `slot_cost` ukiran yang `equipped` ≤ `player_states.carving_slots` (diperiksa saat memuat simpanan; simpanan rusak ditolak dengan pesan, bukan crash).
- Paling banyak satu `dropped_shades` per slot; mati lagi menggantinya.
- `save_slots.format_version` lama dimigrasikan lewat fungsi berurutan; `checksum_crc32` salah berarti slot ditandai rusak dan cadangan terakhir dipakai.
