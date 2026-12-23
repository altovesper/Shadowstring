# Arsitektur Shadowstring

Rancangan berorientasi objek untuk game ini: kelas apa saja, siapa memiliki siapa, pola apa yang dipakai dan kenapa, serta urutan kerja satu tick. Model data yang dimuat kelas-kelas ini ada di `docs/ERD.md`; angka rasa main ada di `docs/FONDASI.md` bagian 7.

Prinsip yang dipegang:
- **Pewarisan dangkal, komposisi di mana-mana.** Hierarki paling dalam tiga tingkat (`Entity` → `Actor` → `Player`). Kemampuan, kotak tabrakan, animasi, dan pengendali dipasang sebagai bagian, bukan diturunkan.
- **Data di luar kode.** Angka permainan datang dari baris konten (`docs/ERD.md`); kode menyimpan perilaku, bukan nilai.
- **Kepemilikan yang jelas.** Setiap objek di heap punya tepat satu pemilik `std::unique_ptr`. Tidak ada `new` atau `delete` mentah.
- **Deterministik.** Langkah waktu tetap, seed acak tetap, dan input yang bisa direkam, sehingga uji putar ulang memberi hasil yang sama di setiap mesin.

## 1. Gambaran lapisan

```
platform (desktop / web)   jendela, berkas vs IDBFS, sematan
core                       Game, FixedClock, SceneStack, EventBus, AssetCache, input → perintah
scenes                     Title, SlotSelect, World, Pause, Map, BossRush, Credits
world                      WorldSim, Room, Tilemap, Backdrop, ParallaxLayer, CameraRig
entities + components      Entity, Actor, Player, Enemy, Boss, ...; PhysicsBody, Animator, Hitbox, Hurtbox
abilities, fsm, combat     Ability, State, StateMachine, BossPhase, CombatSystem, FrameData
data + factories           ContentDb, SaveSystem, RoomFactory, EntityFactory, BossFactory, AbilityFactory
```

Lapisan atas boleh memakai lapisan bawah, tidak sebaliknya. `entities` tidak tahu soal `scenes`; ia hanya menerbitkan peristiwa ke `EventBus`.

## 2. Diagram kelas

Dibagi tiga supaya tetap terbaca. Ketiganya satu model; nama kelas yang sama berarti kelas yang sama.

### 2.1 Inti dan adegan

```mermaid
classDiagram
    direction LR

    class Game {
        -FixedClock clock
        -SceneStack scenes
        -AssetCache assets
        -EventBus events
        -SaveSystem saves
        -InputMapper input
        +run() void
        -frame() void
    }
    class FixedClock {
        +int TICK_RATE
        -double accumulator
        +advance(double frameSeconds) int
        +alpha() float
    }
    class SceneStack {
        -vector~unique_ptr~Scene~~ stack
        +push(unique_ptr~Scene~ scene) void
        +pop() void
        +replace(unique_ptr~Scene~ scene) void
        +tick(InputFrame input) void
        +render(float alpha) void
    }
    class Scene {
        <<abstract>>
        +onEnter() void
        +onExit() void
        +tick(InputFrame input)* void
        +render(float alpha)* void
        +isOverlay() bool
    }
    class TitleScene
    class SlotSelectScene
    class WorldScene {
        -unique_ptr~WorldSim~ sim
        -int slot
    }
    class PauseScene
    class MapScene
    class BossRushScene {
        -unique_ptr~WorldSim~ sim
        -RunTimer timer
        -int bossIndex
    }
    class CreditsScene
    class WorldSim {
        -unique_ptr~Room~ room
        -unique_ptr~Player~ player
        -CombatSystem combat
        -HitStop hitStop
        -CameraRig camera
        -ParticlePool particles
        -ProjectilePool projectiles
        +tick(InputFrame input) void
        +render(float alpha) void
        +enterRoom(RoomId room, LinkId via) void
    }
    class EventBus {
        -vector~GameEvent~ queue
        +publish(GameEvent event) void
        +subscribe(EventKind kind, Handler handler) Subscription
        +dispatch() void
    }
    class Subscription {
        <<RAII>>
        -EventBus bus
        -int token
    }
    class InputMapper {
        -Bindings bindings
        -InputBuffer buffer
        +sample() InputFrame
    }
    class AssetCache {
        -TextureTable textures
        -SoundTable sounds
        +texture(AssetKey key) TextureRef
        +sound(AssetKey key) SoundRef
    }
    class TextureHandle {
        <<RAII>>
        -Texture2D texture
        +get() Texture2D
    }

    Game *-- FixedClock
    Game *-- SceneStack
    Game *-- EventBus
    Game *-- AssetCache
    Game *-- InputMapper
    SceneStack "1" *-- "1..*" Scene : owns
    Scene <|-- TitleScene
    Scene <|-- SlotSelectScene
    Scene <|-- WorldScene
    Scene <|-- PauseScene
    Scene <|-- MapScene
    Scene <|-- BossRushScene
    Scene <|-- CreditsScene
    WorldScene *-- WorldSim
    BossRushScene *-- WorldSim
    EventBus ..> Subscription : returns
    AssetCache "1" *-- "0..*" TextureHandle : owns
```

`WorldScene` dan `BossRushScene` sama-sama **memiliki** `WorldSim` alih-alih saling menurunkan: Lakon Ulang memakai simulasi yang sama dengan aturan alur berbeda (pengatur waktu, urutan bos, tanpa simpan ke slot).

### 2.2 Entitas, komponen, kemampuan, dan mesin status

```mermaid
classDiagram
    direction TB

    class Room {
        -RoomId id
        -Tilemap tiles
        -Backdrop backdrop
        -vector~RoomLink~ links
        -vector~unique_ptr~Entity~~ entities
        +spawn(unique_ptr~Entity~ entity) EntityId
        +find(EntityId id) EntityRef
        +removeDead() void
    }
    class Entity {
        <<abstract>>
        #EntityId id
        #Vec2 position
        #Vec2 previousPosition
        #bool alive
        +update(TickContext ctx)* void
        +draw(RenderContext rc, float alpha)* void
        +bounds() Rect
    }
    class Actor {
        <<abstract>>
        #PhysicsBody body
        #Animator animator
        #Hurtbox hurtbox
        #Health health
        #Facing facing
        #unique_ptr~Controller~ controller
        +takeHit(HitInfo hit) HitResult
        #onHit(HitInfo hit)* void
        #apply(Command cmd)* void
    }
    class Player {
        -StateMachine~Player~ fsm
        -AbilitySet abilities
        -Wallet wallet
        -CharmLoadout charms
    }
    class Enemy {
        -EnemyArchetype archetype
        -StateMachine~Enemy~ fsm
        -Hitbox attackBox
    }
    class Boss {
        -vector~BossPhase~ phases
        -int phaseIndex
        -StateMachine~Boss~ fsm
        -ShadowStrings strings
        +advancePhase() void
    }
    class Projectile
    class Pickup
    class Campfire
    class Shade
    class Hazard

    class PhysicsBody {
        +Vec2 velocity
        +Rect collider
        +bool grounded
        +int wallSide
        +integrate(Tilemap tiles, float dt) void
    }
    class Animator {
        -AnimSet clips
        -int frame
        +play(AnimId id) void
        +advance() void
    }
    class Hitbox {
        +Team team
        +FrameData frames
        -HitRegistry alreadyHit
        +activeRects(int tick, Facing facing) RectList
        +reset() void
    }
    class Hurtbox {
        +Team team
        +Rect local
        +int invulnerableTicks
    }
    class Health {
        +int current
        +int max
    }

    class Controller {
        <<interface>>
        +poll(Actor actor, TickContext ctx) CommandList
    }
    class PlayerController
    class AiController
    class ReplayController

    class Ability {
        <<abstract>>
        +id() AbilityId
        +tick(Player player, InputFrame input)* void
        +onLand(Player player) void
    }
    class Dash {
        -int cooldownTicks
        -bool usedInAir
    }
    class DoubleJump {
        -bool available
    }
    class WallCling {
        -int coyoteTicks
    }
    class AbilitySet {
        -vector~unique_ptr~Ability~~ owned
        +grant(unique_ptr~Ability~ ability) void
        +has(AbilityId id) bool
    }

    class State~TOwner~ {
        <<abstract>>
        +enter(TOwner owner) void
        +tick(TOwner owner)* StateId
        +exit(TOwner owner) void
    }
    class StateMachine~TOwner~ {
        -StateTable states
        -StateId current
        +change(StateId next) void
        +tick(TOwner owner) void
    }
    class PlayerState {
        <<abstract>>
    }
    class AttackState {
        -AttackId attack
        -int tick
    }
    class DashState
    class BossAttackState {
        -BossAttackDef attack
        -AttackPhase stage
    }
    class BossStaggerState
    class BossPhase {
        +int hpThresholdPct
        +float speedScale
        +BackdropId backdrop
        +vector~BossAttackDef~ attacks
        +pickAttack(BossContext ctx) BossAttackDef
    }

    Room "1" *-- "0..*" Entity : owns
    Entity <|-- Actor
    Entity <|-- Projectile
    Entity <|-- Pickup
    Entity <|-- Campfire
    Entity <|-- Shade
    Entity <|-- Hazard
    Actor <|-- Player
    Actor <|-- Enemy
    Actor <|-- Boss
    Actor *-- PhysicsBody
    Actor *-- Animator
    Actor *-- Hurtbox
    Actor *-- Health
    Actor *-- Controller
    Enemy *-- Hitbox
    Player "1" *-- "1..*" Hitbox : attacks
    Boss "1" *-- "1..*" Hitbox : attacks
    Controller <|.. PlayerController
    Controller <|.. AiController
    Controller <|.. ReplayController
    Player *-- AbilitySet
    AbilitySet "1" *-- "0..3" Ability : owns
    Ability <|-- Dash
    Ability <|-- DoubleJump
    Ability <|-- WallCling
    Player *-- StateMachine
    StateMachine o-- State
    State <|-- PlayerState
    PlayerState <|-- AttackState
    PlayerState <|-- DashState
    State <|-- BossAttackState
    State <|-- BossStaggerState
    Boss "1" *-- "2..3" BossPhase : one per string
    BossAttackState ..> BossPhase : reads attacks
```

Status pemain lain (`IdleState`, `RunState`, `JumpState`, `FallState`, `WallSlideState`, `HurtState`, `HealState`, `DeadState`) mengikuti pola `AttackState` dan tidak digambar satu per satu. `Enemy` memakai `StateMachine<Enemy>` dengan status `Patrol`, `Chase`, `Windup`, `Strike`, `Recover`, `Stunned`.

### 2.3 Data, pabrik, dan layanan

```mermaid
classDiagram
    direction LR

    class ContentDb {
        -StringTable strings
        -RowTables tables
        +load(span~byte~ blob) ContentDb$
        +room(RoomId id) RoomRow
        +spawnsIn(RoomId id) SpawnRowSpan
        +enemyType(EnemyTypeId id) EnemyTypeRow
        +boss(BossId id) BossRow
    }
    class AttackLibrary {
        -FrameDataTable frames
        +frameData(AttackId id) FrameData
    }
    class FrameData {
        +int startup
        +int active
        +int recovery
        +int cancelTick
        +HitboxWindowList boxes
        +int hitStopTicks
        +Telegraph telegraph
    }
    class RoomFactory {
        +build(RoomId id, WorldFlags flags) unique_ptr~Room~
        -buildBackdrop(BackdropId id) Backdrop
    }
    class EntityFactory {
        -CreatorTable creators
        +registerKind(SpawnKind kind, Creator fn) void
        +create(SpawnRow row) unique_ptr~Entity~
    }
    class BossFactory {
        +create(BossRow row) unique_ptr~Boss~
    }
    class AbilityFactory {
        -CreatorTable creators
        +make(string classKey) unique_ptr~Ability~
    }
    class Backdrop {
        -vector~ParallaxLayer~ layers
        -FogParams fog
        +drawBehind(Vec2 camera, float alpha) void
        +drawFront(Vec2 camera, float alpha) void
    }
    class ParallaxLayer {
        -TextureRef texture
        -float depthX
        -float depthY
        -bool repeatX
        -float driftX
        +draw(Vec2 camera) void
    }
    class SaveSystem {
        -unique_ptr~SaveStorage~ storage
        +load(int slot) LoadResult
        +save(int slot, SaveData data) void
        -migrate(SaveData data) SaveData
    }
    class SaveStorage {
        <<interface>>
        +read(string name) Bytes
        +write(string name, Bytes data) void
    }
    class FileStorage
    class IdbfsStorage
    class SaveCodec {
        +encode(SaveData data)$ Bytes
        +decode(Bytes data)$ SaveData
    }
    class ObjectPool~T~ {
        -array storage
        -FreeList free
        +acquire() SlotRef
        +release(T item) void
        +forEachLive(Fn fn) void
    }
    class CombatSystem {
        +resolve(Room room, HitStop hitStop, EventBus bus) void
    }

    ContentDb <.. RoomFactory : reads
    ContentDb <.. EntityFactory : reads
    ContentDb <.. BossFactory : reads
    AttackLibrary *-- FrameData
    EntityFactory ..> AttackLibrary : frame data
    BossFactory ..> AttackLibrary : frame data
    RoomFactory ..> EntityFactory : per spawn row
    EntityFactory ..> BossFactory : kind boss
    RoomFactory ..> Backdrop : builds
    Backdrop "1" *-- "6..*" ParallaxLayer : owns
    SaveSystem *-- SaveStorage
    SaveStorage <|.. FileStorage
    SaveStorage <|.. IdbfsStorage
    SaveSystem ..> SaveCodec : uses
    CombatSystem ..> FrameData : reads windows
```

`ParticlePool` dan `ProjectilePool` di diagram 2.1 adalah `ObjectPool<Particle>` dan `ObjectPool<Projectile>`.

## 3. Pola yang dipakai dan alasannya

| Pola | Di mana | Kenapa di sini |
|---|---|---|
| **State** | `StateMachine<TOwner>` + turunan `State<TOwner>`: status pemain, perilaku musuh, serangan dan limbung bos | Logika per status terpisah dan bisa diuji sendiri; transisi eksplisit (`tick` mengembalikan `StateId` berikutnya) sehingga tidak ada tumpukan `if` boolean. Status disimpan di tabel milik mesin, bukan dibuat ulang tiap transisi, jadi tidak ada alokasi |
| **Object Pool** | `ObjectPool<Particle>` (512), `ObjectPool<Projectile>` (64) | Percikan dan proyektil muncul dan hilang puluhan kali per detik. Kapasitas tetap dialokasikan sekali saat `WorldSim` dibuat, memenuhi aturan "tanpa alokasi di loop main" dan menjaga frame web stabil |
| **Factory + registri** | `EntityFactory`, `BossFactory`, `AbilityFactory`, `RoomFactory` | Baris data menyebut jenis (`kind`, `class_key`), pabrik memilih kelasnya. Menambah jenis entitas berarti mendaftarkan satu pembuat, bukan mengubah `switch` di banyak tempat. Ini juga titik tunggal tempat baris konten menjadi objek (ERD bagian 5) |
| **Type Object** | `EnemyArchetype` dari `enemy_types`, `FrameData` dari `attacks` | Dua belas jenis musuh tanpa dua belas kelas: perbedaan angka ada di data, perbedaan perilaku di `AiController` per `behavior` |
| **Observer (event bus)** | `EventBus` dengan antrean; `HitEvent`, `DeathEvent`, `BossPhaseChanged`, `AbilityGranted`, `RoomEntered`, `CampfireRested`, `ShadeRecovered` | Pertarungan tidak perlu tahu soal audio, HUD, kamera, atau simpanan. Peristiwa diantre dan dikirim sekali di akhir tick, sehingga pelanggan tidak bisa mengubah dunia di tengah resolusi tabrakan. `Subscription` RAII mencabut langganan otomatis saat pemiliknya hancur |
| **Command** | `Controller` menghasilkan `Command` (`Move`, `Jump`, `ReleaseJump`, `Attack`, `Dash`, `Heal`), `Actor::apply` menjalankannya | Pemain, musuh, dan uji memakai jalur yang sama: `PlayerController` dari input, `AiController` dari keputusan AI, `ReplayController` dari rekaman. Ini juga cerita gamenya: Sang Dalang menggerakkan monster lewat benang, dan di kode monster digerakkan lewat aliran perintah. Pemetaan ulang tombol dan kontrol sentuh hanya mengubah `InputMapper` |
| **Strategy** | `SaveStorage` (`FileStorage` desktop, `IdbfsStorage` web), `AiController` per perilaku | Satu `SaveSystem` untuk dua platform; perbedaan platform terkurung di satu kelas kecil |
| **RAII** | `TextureHandle`, `SoundHandle`, `ShaderHandle`, `Subscription`, `RenderTarget` | Sumber daya raylib dilepas di destruktor; kelas hanya bisa dipindah, tidak bisa disalin, sehingga tidak ada pelepasan ganda |
| **Komposisi komponen** | `Actor` memiliki `PhysicsBody`, `Animator`, `Hurtbox`, `Health`, `Controller` sebagai anggota | Bagian dipakai ulang lintas jenis aktor tanpa pewarisan berlapis; komponen nilai (bukan heap) sehingga rapat di memori |

Yang **sengaja tidak** dipakai: ECS penuh (berlebihan untuk puluhan entitas per ruang dan menyembunyikan OOP yang ingin dipamerkan), singleton global (dependensi diteruskan lewat `TickContext`), dan pewarisan untuk kemampuan (`Player` tidak punya turunan `PlayerWithDash`).

## 4. Kepemilikan dan umur objek

| Objek | Pemilik | Bentuk | Umur |
|---|---|---|---|
| `Scene` | `SceneStack` | `unique_ptr<Scene>` di vektor | Sampai di-`pop` atau di-`replace` |
| `WorldSim` | `WorldScene` atau `BossRushScene` | `unique_ptr` | Selama adegan hidup |
| `Room` | `WorldSim` | `unique_ptr<Room>` | Sampai transisi ruang; ruang lama dibongkar setelah ruang baru siap |
| `Player` | `WorldSim` | `unique_ptr<Player>` | Selama adegan; **bukan** milik `Room`, karena pemain berpindah ruang. `Room` tidak menyimpan pointer ke pemain; pemain diteruskan lewat `TickContext` |
| `Enemy`, `Boss`, `Pickup`, ... | `Room` | `unique_ptr<Entity>` di vektor | Sampai mati (dibuang di `removeDead`) atau ruang dibongkar |
| `Ability` | `AbilitySet` milik `Player` | `unique_ptr<Ability>` | Selamanya setelah didapat |
| Komponen (`PhysicsBody`, `Hitbox`, ...) | Aktornya | Anggota nilai | Sama dengan aktornya |
| `Controller` | Aktornya | `unique_ptr<Controller>` | Sama dengan aktornya |
| Partikel, proyektil | `ObjectPool` milik `WorldSim` | Slot di `std::array` | Dipinjam dan dikembalikan; tidak pernah dialokasikan saat main |
| Tekstur, suara, shader | `AssetCache` | `TextureHandle` (RAII) | Sampai game ditutup; pemakai memegang `TextureRef` tanpa memiliki |
| Baris konten | `ContentDb` | Tabel struct POD dari satu blob | Seluruh umur game; tidak pernah diubah |

Aturan:
1. **Tidak ada `new` atau `delete` mentah.** Objek heap dibuat dengan `std::make_unique`. Pemeriksaan `clang-tidy` (`cppcoreguidelines-owning-memory`) di CI.
2. **Pointer mentah dan referensi hanya untuk meminjam**, tidak pernah menyimpan kepemilikan, dan tidak disimpan melewati satu tick.
3. **Entitas merujuk entitas lain lewat `EntityId`** (indeks + generasi), bukan pointer, karena entitas bisa mati kapan saja. `Room::find` mengembalikan `nullptr` bila id sudah usang.
4. Entitas tidak dihapus di tengah iterasi: `alive = false`, lalu `Room::removeDead` membuangnya di akhir tick.
5. Kelas pemegang sumber daya: salin dihapus (`= delete`), pindah diizinkan (rule of five).

## 5. Loop waktu tetap dan urutan update

```
setiap frame (requestAnimationFrame di web, vsync di desktop):
  steps = clock.advance(frameSeconds)     // akumulator, dibatasi 250 ms agar tidak spiral
  repeat steps kali (maks 8):
      input = inputMapper.sample()        // satu InputFrame per tick, dengan buffer
      sceneStack.tick(input)              // hanya adegan teratas, kecuali overlay
  sceneStack.render(clock.alpha())        // interpolasi antara posisi tick lalu dan kini
```

Logika berjalan 120 Hz (`FixedClock::TICK_RATE`), render mengikuti layar (60 Hz atau lebih). Posisi digambar di `lerp(previousPosition, position, alpha)`, sehingga gerak halus di layar 60, 120, atau 144 Hz tanpa mengubah fisika.

**Urutan satu tick `WorldSim::tick`** (urutan ini bagian dari kontrak dan diuji):

| # | Langkah | Catatan |
|---|---|---|
| 1 | Simpan `previousPosition` semua entitas | Untuk interpolasi render |
| 2 | Bila `hitStop.active()`: kurangi hit-stop, perbarui kamera, guncangan, partikel, lalu **berhenti** | Dunia beku, rasa tetap hidup (FONDASI 7.4) |
| 3 | Pengendali: setiap `Controller::poll` menghasilkan perintah, `Actor::apply` | Pemain dulu, lalu musuh dan bos |
| 4 | Mesin status dan kemampuan: `fsm.tick`, `AbilitySet` | Status menentukan kecepatan dan hitbox yang aktif |
| 5 | Fisika: `PhysicsBody::integrate` dengan swept AABB, sumbu X lalu Y, terhadap tilemap | Koreksi sudut 4 px di sini |
| 6 | Proyektil bergerak | Dari `ProjectilePool` |
| 7 | `CombatSystem::resolve`: hitbox aktif melawan hurtbox lawan; pukulan pemain lebih dulu | Menghasilkan kerusakan, dorongan, permintaan hit-stop, partikel, peristiwa |
| 8 | Ambang fase bos dicek: benang putus bila HP melewati ambang | Menerbitkan `BossPhaseChanged` |
| 9 | `EventBus::dispatch` | Audio, HUD, guncangan kamera, bendera simpanan |
| 10 | `Room::removeDead`, pool mengembalikan slot yang selesai | |
| 11 | Cek tautan ruang: pemain menyentuh `RoomLink` yang boleh dilewati | Memulai transisi 18 tick |
| 12 | `CameraRig::tick`: zona mati, lookahead, batas, guncangan | |

**Urutan render**: lapis paralaks di belakang (jauh ke dekat) → tilemap belakang → entitas (urut lapis) → partikel → tilemap depan → lapis paralaks depan → pass cahaya dan kabut → shader palet ke seluruh target 480 × 270 → perbesar bilangan bulat ke layar → HUD dan adegan overlay pada resolusi layar.

## 6. Satu pukulan, dari bingkai aktif sampai peristiwa

Contoh: Pahlawan memakai `attack.player.slash` (startup 6, aktif 8, hit-stop 6) ke seekor Goblin.

```mermaid
sequenceDiagram
    autonumber
    participant AS as AttackState
    participant HB as Hitbox
    participant CS as CombatSystem
    participant EN as Enemy
    participant HS as HitStop
    participant FX as ParticlePool
    participant BUS as EventBus
    participant SUB as Audio HUD Camera

    Note over AS: tick 6 dari 28, startup selesai
    AS->>HB: aktifkan jendela tick 6 sampai 13
    CS->>HB: activeRects(tick, facing)
    CS->>EN: hurtbox world rect
    alt tumpang tindih, belum di HitRegistry, tidak kebal
        CS->>EN: takeHit(damage 1, knockback 220)
        EN->>EN: HP turun, dorongan, kilat 4 tick
        EN-->>CS: HitResult masih hidup
        CS->>HB: catat id Goblin di HitRegistry
        CS->>AS: hit confirmed, Bara +1, pantul mundur 90 px/s
        CS->>HS: request 6 tick
        CS->>FX: acquire 6 percikan di titik kontak
        CS->>BUS: publish HitEvent
    else tidak kena
        CS-->>AS: tidak ada apa-apa
    end
    Note over BUS: akhir tick yang sama
    BUS->>SUB: dispatch HitEvent
    SUB->>SUB: bunyi tebasan, trauma 0.10, angka Bara di HUD
    Note over HS: 6 tick berikutnya dunia beku, kamera dan partikel tetap jalan
    HS-->>AS: lanjut ke tick 7, tebasan tidak mengenai Goblin dua kali
```

Hal yang ditunjukkan diagram ini: **data bingkai** menentukan kapan hitbox menyala, **hitbox dan hurtbox terpisah** dari sprite, **HitRegistry** mencegah kena ganda, **hit-stop** adalah permintaan ke satu objek (nilai terbesar menang), dan sisi audio-visual hanya mendengar **peristiwa**.

## 7. Peta berkas `src/`

| Folder | Berkas utama | Kelas |
|---|---|---|
| `main.cpp` | | Membuat `Game`, memilih platform |
| `core/` | `Game.hpp/.cpp`, `FixedClock.hpp`, `SceneStack.hpp/.cpp`, `Scene.hpp`, `EventBus.hpp/.cpp`, `GameEvent.hpp`, `AssetCache.hpp/.cpp`, `ResourceHandles.hpp`, `InputMapper.hpp/.cpp`, `Command.hpp`, `Random.hpp` | `Game`, `FixedClock`, `SceneStack`, `Scene`, `EventBus`, `Subscription`, `AssetCache`, `TextureHandle`, `InputMapper`, `InputFrame`, `Command` |
| `scenes/` | `TitleScene`, `SlotSelectScene`, `WorldScene`, `PauseScene`, `MapScene`, `BossRushScene`, `CreditsScene` (`.hpp/.cpp`) | Satu kelas per berkas |
| `world/` | `WorldSim`, `Room`, `RoomLink.hpp`, `Tilemap`, `Backdrop`, `ParallaxLayer`, `CameraRig`, `RoomTransition` | |
| `entities/` | `Entity.hpp`, `Actor.hpp/.cpp`, `Player`, `Enemy`, `Boss`, `ShadowStrings`, `Projectile`, `Pickup`, `Campfire`, `Shade`, `Hazard` | |
| `components/` | `PhysicsBody`, `Animator`, `Hitbox`, `Hurtbox`, `Health.hpp`, `HitRegistry.hpp` | |
| `controllers/` | `Controller.hpp`, `PlayerController`, `AiController`, `ReplayController` | |
| `abilities/` | `Ability.hpp`, `Dash`, `DoubleJump`, `WallCling`, `AbilitySet` | |
| `fsm/` | `State.hpp`, `StateMachine.hpp` (templat), `PlayerStates.hpp/.cpp`, `EnemyStates.hpp/.cpp`, `BossPhase.hpp`, `BossStates.hpp/.cpp` | |
| `combat/` | `CombatSystem`, `FrameData.hpp`, `HitInfo.hpp`, `HitStop.hpp` | |
| `factories/` | `RoomFactory`, `EntityFactory`, `BossFactory`, `AbilityFactory`, `AttackLibrary` | |
| `data/` | `Rows.hpp` (struct baris, sama dengan ERD), `ContentDb`, `SaveData.hpp`, `SaveSystem`, `SaveCodec`, `SaveMigrations`, `WorldFlags` | |
| `fx/` | `ObjectPool.hpp` (templat), `Particle.hpp`, `ScreenShake`, `Flash` | |
| `ui/` | `Hud`, `MapView`, `Menu`, `TouchControls` | |
| `platform/` | `FileStorage`, `IdbfsStorage`, `Embed` (web), `Window` | |

Di luar `src/`: `tools/content_build/` (validator dan pengubah LDtk + JSON → `content.bin`, memakai `Rows.hpp` yang sama sehingga format tidak bisa menyimpang), `shaders/`, dan `tests/`.

## 8. Uji

| Yang diuji | Cara |
|---|---|
| Fisika dan tabrakan | Kasus swept AABB di tepi tile, sudut, dan kecepatan tinggi |
| Rasa gerak | **Uji putar ulang**: rekaman `InputFrame` diputar lewat `ReplayController` di ruang uji, posisi akhir dan status dibandingkan dengan nilai yang disimpan. Mengubah konstanta gerak tanpa sengaja menggagalkan uji |
| Data bingkai | Hitbox menyala tepat di tick startup, mati setelah aktif, tidak kena dua kali, pembatalan di `cancel_tick` |
| Mesin status | Transisi pemain (lompat → jatuh → mendarat, serang → batal ke Lesat) dan fase bos pada ambang HP |
| Validator konten | Satu kasus data rusak per aturan R1 sampai R13 di `docs/ERD.md` |
| Simpanan | Pulang-pergi `encode` → `decode`, CRC rusak memakai cadangan, migrasi tiap versi |
| Pool dan alokasi | Penghitung alokasi di build uji memastikan nol alokasi selama 600 tick main |
