"""Render the class diagram and the ERD as inline SVG into site/index.html.

The landing loads no diagram library: both drawings are plain SVG written
between the <!-- diagram:NAME --> markers at build time. Run from anywhere:

    python site/tools/diagrams.py

Tables and columns follow docs/ERD.md; classes follow docs/ARCHITECTURE.md.
"""
from __future__ import annotations

import html
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parents[1]
INDEX = ROOT / "index.html"

HEAD = 24   # box header height
ROW = 17    # row height
PAD = 6     # bottom padding


def esc(s: str) -> str:
    return html.escape(s, quote=True)


def box_h(rows: int) -> int:
    return HEAD + ROW * rows + PAD


class Svg:
    def __init__(self, w: int, h: int, label: str, cls: str):
        self.w, self.h, self.label, self.cls = w, h, label, cls
        self.back: list[str] = []
        self.lines: list[str] = []
        self.boxes: list[str] = []

    def box(self, name, x, y, rows, w=186, kind="", note=""):
        """rows: list of (text, tag) where tag is '', 'pk', 'fk', 'x' or 'm'."""
        h = box_h(len(rows))
        cls = "b" + (" b--" + kind if kind else "")
        out = [f'<g class="{cls}">',
               f'<rect x="{x}" y="{y}" width="{w}" height="{h}" class="b__body"/>',
               f'<rect x="{x}" y="{y}" width="{w}" height="{HEAD}" class="b__head"/>']
        title = esc(name)
        if note:
            out.append(f'<text x="{x + w - 8}" y="{y + 16}" class="b__note" text-anchor="end">{esc(note)}</text>')
        out.append(f'<text x="{x + 10}" y="{y + 16}" class="b__name">{title}</text>')
        for i, (text, tag) in enumerate(rows):
            ty = y + HEAD + ROW * i + 13
            if tag in ("pk", "fk", "pkfk"):
                label = {"pk": "PK", "fk": "FK", "pkfk": "PK FK"}[tag]
                out.append(f'<text x="{x + w - 8}" y="{ty}" class="b__tag b__tag--{tag}" text-anchor="end">{label}</text>')
            out.append(f'<text x="{x + 10}" y="{ty}" class="b__row b__row--{tag or "n"}">{esc(text)}</text>')
        out.append("</g>")
        self.boxes.append("".join(out))
        return h

    def path(self, d, start="", end="", dashed=False, label="", lx=0, ly=0):
        attrs = [f'd="{d}"', 'class="e' + (' e--dash' if dashed else '') + '"']
        if start:
            attrs.append(f'marker-start="url(#{self.cls}-{start})"')
        if end:
            attrs.append(f'marker-end="url(#{self.cls}-{end})"')
        self.lines.append(f'<path {" ".join(attrs)}/>')
        if label:
            self.lines.append(f'<text x="{lx}" y="{ly}" class="e__label">{esc(label)}</text>')

    def zone(self, x, y, w, h, title, sub, kind=""):
        self.back.append(
            f'<rect x="{x}" y="{y}" width="{w}" height="{h}" class="z{" z--" + kind if kind else ""}"/>'
            f'<text x="{x + 12}" y="{y - 12}" class="z__title">{esc(title)}</text>'
            + (f'<text x="{x + w - 12}" y="{y - 12}" class="z__sub" text-anchor="end">{esc(sub)}</text>' if sub else ""))

    def render(self, markers: str) -> str:
        return (f'<svg class="dg {self.cls}" viewBox="0 0 {self.w} {self.h}" role="img" aria-label="{esc(self.label)}">'
                f'<defs>{markers}</defs>' + "".join(self.back) + "".join(self.lines) + "".join(self.boxes) + "</svg>")


def erd() -> str:
    s = Svg(1180, 880, "ERD Shadowstring: tabel konten di kiri, tabel simpanan di kanan", "erd")
    A, B, C, D, S = 24, 244, 464, 684, 954
    s.zone(8, 56, 884, 812, "Konten, hanya-baca", "JSON + LDtk → validator → content.bin")
    s.zone(930, 56, 238, 812, "Simpanan, baca-tulis", "", kind="save")

    s.box("areas", A, 76, [("id", "pk"), ("sort_order", ""), ("is_hub", ""), ("palette_lut", "")])
    s.box("backdrops", A, 226, [("id", "pk"), ("area_id", "fk"), ("fog_color", ""), ("fog_density", "")])
    s.box("parallax_layers", A, 376, [("id", "pk"), ("backdrop_id", "fk"), ("z_order", ""), ("depth_x", ""), ("drift_x", "")])
    s.box("rooms", B, 76, [("id", "pk"), ("area_id", "fk"), ("backdrop_id", "fk"), ("is_arena", ""), ("key_light_color", "")])
    s.box("room_links", B, 246, [("id", "pk"), ("room_id", "fk"), ("target_link_id", "fk"), ("required_ability_id", "fk"), ("sealed", "")])
    s.box("abilities", B, 416, [("id", "pk"), ("sort_order", ""), ("class_key", "")])
    s.box("entity_spawns", C, 76, [("id", "pk"), ("room_id", "fk"), ("kind", ""), ("enemy_type_id", "fk"), ("boss_id", "fk"), ("pickup_id", "fk")])
    s.box("enemy_types", C, 266, [("id", "pk"), ("attack_id", "fk"), ("behavior", ""), ("max_hp", "")])
    s.box("pickups", C, 416, [("id", "pk"), ("kind", ""), ("charm_id", "fk")])
    s.box("charms", C, 546, [("id", "pk"), ("modifier", ""), ("slot_cost", "")])
    s.box("bosses", D, 76, [("id", "pk"), ("arena_room_id", "fk"), ("reward_ability_id", "fk"), ("max_hp", "")])
    s.box("boss_phases", D, 226, [("id", "pk"), ("boss_id", "fk"), ("hp_threshold_pct", ""), ("speed_scale", "")])
    s.box("boss_attacks", D, 376, [("id", "pk"), ("phase_id", "fk"), ("attack_id", "fk"), ("punish_ticks", "")])
    s.box("attacks", D, 526, [("id", "pk"), ("startup_ticks", ""), ("active_ticks", ""), ("recovery_ticks", ""), ("hit_stop_ticks", "")])
    s.box("attack_hitboxes", D, 696, [("attack_id", "pkfk"), ("idx", "pk"), ("from_tick, to_tick", ""), ("x, y, w, h", "")])

    sw = 200
    s.box("save_slots", S, 76, [("slot", "pk"), ("format_version", ""), ("last_campfire_id", "x"), ("→ entity_spawns", "m"), ("hp, ember, shards", ""), ("checksum_crc32", "")], w=sw)
    s.box("save_flags", S, 266, [("slot", "pkfk"), ("kind", "pk"), ("content_id", "pk"), ("→ konten menurut kind", "m")], w=sw)
    s.box("save_shades", S, 416, [("slot", "pkfk"), ("room_id → rooms", "x"), ("shards", "")], w=sw)
    s.box("boss_rush_runs", S, 546, [("id", "pk"), ("slot", "fk"), ("total_ms", "")], w=sw)
    s.box("boss_rush_splits", S, 676, [("run_id", "pkfk"), ("seq", "pk"), ("boss_id → bosses", "x"), ("time_ms", "")], w=sw)
    s.box("settings", S, 800, [("id = 1", "pk")], w=sw, note="tanpa relasi")

    one, many = "one", "many"
    # world
    s.path("M210,88 H244", one, many)                       # areas -> rooms
    s.path("M117,174 V226", one, many)                      # areas -> backdrops
    s.path("M117,324 V376", one, many)                      # backdrops -> parallax_layers
    s.path("M210,276 H227 V160 H244", one, many)            # backdrops -> rooms
    s.path("M337,191 V246", one, many)                      # rooms -> room_links
    s.path("M337,416 V361", one, many)                      # abilities gate room_links
    # what stands in a room
    s.path("M430,104 H464", one, many)                      # rooms -> entity_spawns
    s.path("M557,266 V208", one, many)                      # enemy_types -> entity_spawns
    s.path("M464,446 H449 V186 H464", one, many)            # pickups -> entity_spawns
    s.path("M557,546 V497", one, many)                      # charms -> pickups
    s.path("M684,140 H650", one, many)                      # bosses -> entity_spawns
    s.path("M337,76 V62 H777 V76", one, "one")               # rooms -> bosses (arena)
    # combat
    s.path("M777,174 V226", one, many)                      # bosses -> boss_phases
    s.path("M777,324 V376", one, many)                      # boss_phases -> boss_attacks
    s.path("M777,526 V474", one, many)                      # attacks -> boss_attacks
    s.path("M777,641 V696", one, many)                      # attacks -> attack_hitboxes
    s.path("M684,556 H667 V310 H650", one, many)            # attacks -> enemy_types
    # saves
    s.path("M1054,208 V266", one, many)                     # save_slots -> save_flags
    s.path("M1154,150 H1160 V446 H1154", one, "one")         # save_slots -> save_shades (at most one)
    s.path("M954,170 H942 V576 H954", one, many)            # save_slots -> boss_rush_runs
    s.path("M1054,627 V676", one, many)                     # runs -> splits

    s.lines.append('<text x="782" y="58" class="e__label">arena</text>')
    s.lines.append('<text x="342" y="404" class="e__label">membuka</text>')

    markers = (
        '<marker id="erd-one" viewBox="0 0 12 12" refX="1" refY="6" markerWidth="12" markerHeight="12" orient="auto-start-reverse" markerUnits="userSpaceOnUse">'
        '<path d="M6 1V11" class="mk"/></marker>'
        '<marker id="erd-many" viewBox="0 0 14 14" refX="13" refY="7" markerWidth="14" markerHeight="14" orient="auto-start-reverse" markerUnits="userSpaceOnUse">'
        '<path d="M1 7H13M13 1L5 7L13 13" class="mk"/></marker>')
    return s.render(markers)


def classes() -> str:
    s = Svg(1180, 800, "Diagram kelas Shadowstring: inti, dunia, entitas, kemampuan, pabrik", "cls")
    A, B, C, D, E = 24, 244, 464, 684, 924
    w = 190
    s.zone(8, 40, 892, 752, "Game", "C++20, raylib 5.5")
    s.zone(912, 40, 260, 752, "Data dan pabrik", "", kind="save")

    s.box("Game", A, 60, [("-clock: FixedClock", ""), ("-scenes: SceneStack", ""), ("+run()", "")], w=w)
    s.box("SceneStack", B, 60, [("+push(Scene)", ""), ("+tick(InputFrame)", ""), ("+render(alpha)", "")], w=w)
    s.box("Scene", C, 60, [("+tick(InputFrame)*", ""), ("+render(alpha)*", "")], w=w, kind="abs", note="abstrak")
    s.box("Room", A, 190, [("-layers: ParallaxLayer[]", ""), ("-entities: unique_ptr[]", ""), ("+spawn(Entity)", ""), ("+removeDead()", "")], w=w)
    s.box("WorldSim", B, 190, [("-room: unique_ptr<Room>", ""), ("-player: unique_ptr", ""), ("-pools: ObjectPool", ""), ("+tick(TickContext)", "")], w=w)
    s.box("WorldScene", C, 190, [("-sim: WorldSim", ""), ("+tick(InputFrame)", "")], w=w)
    s.box("BossRushScene", D, 190, [("-sim: WorldSim", ""), ("-splits: RunRecord", "")], w=w)
    s.box("ParallaxLayer", A, 330, [("depth_x, depth_y", ""), ("drift_x", ""), ("+draw(cameraX)", "")], w=w)
    s.box("Entity", B, 330, [("+update(Tick)*", ""), ("+draw(alpha)*", ""), ("alive: bool", "")], w=w, kind="abs", note="abstrak")
    s.box("Komponen", A, 450, [("PhysicsBody", ""), ("Hurtbox, Hitbox", ""), ("Animator", ""), ("Health", "")], w=w, kind="val", note="nilai")
    s.box("Actor", B, 450, [("-controller: Controller", ""), ("-fsm: StateMachine", ""), ("+apply(Command)", "")], w=w)
    s.box("BossPhase", D, 450, [("hp_threshold_pct", ""), ("attacks: BossAttack[]", "")], w=w)
    s.box("Player", A, 580, [("-abilities: AbilitySet", ""), ("-ember, shards", ""), ("+heal()", "")], w=w)
    s.box("Enemy", B, 580, [("-type: EnemyArchetype", ""), ("-ai: AiController", "")], w=w)
    s.box("Boss", C, 580, [("-phases: BossPhase[]", ""), ("-strings: ShadowStrings", ""), ("+cutString()", "")], w=w)
    s.box("ShadowStrings", D, 580, [("anchors, springs", ""), ("+snap(index)", "")], w=w)
    s.box("AbilitySet", A, 700, [("-owned: unique_ptr[]", ""), ("+has(id)", "")], w=w)
    s.box("Ability", B, 700, [("+tryActivate(Player)*", ""), ("+tick(Player)*", "")], w=w, kind="abs", note="abstrak")
    s.box("Dash", 464, 724, [("Lesat", "")], w=130)
    s.box("DoubleJump", 610, 724, [("Lompat Ganda", "")], w=130)
    s.box("WallCling", 756, 724, [("Cengkeram", "")], w=130)

    s.box("ContentDb", E, 60, [("tabel baris POD", ""), ("+room(id), +attack(id)", "")], w=232)
    s.box("RoomFactory", E, 160, [("+build(RoomRow)", ""), ("→ unique_ptr<Room>", "m")], w=232)
    s.box("EntityFactory", E, 260, [("+create(SpawnRow)", ""), ("→ unique_ptr<Entity>", "m")], w=232)
    s.box("BossFactory", E, 360, [("+build(BossRow)", ""), ("→ Boss + BossPhase", "m")], w=232)
    s.box("AbilityFactory", E, 460, [("+make(class_key)", ""), ("→ unique_ptr<Ability>", "m")], w=232)
    s.box("AttackLibrary", E, 560, [("attacks → FrameData", "")], w=232)

    comp, agg, tri, arr = "comp", "agg", "tri", "arr"
    s.path("M214,90 H244", comp)                            # Game *-- SceneStack
    s.path("M434,90 H464", agg)                             # SceneStack o-- Scene
    s.path("M779,190 V160 H559", "", "")                    # BossRushScene joins
    s.path("M559,190 V124", "", tri)                        # WorldScene --|> Scene
    s.path("M464,220 H434", comp)                           # WorldScene *-- WorldSim
    s.path("M244,220 H214", comp)                           # WorldSim *-- Room
    s.path("M119,288 V330", comp, label="6..*", lx=126, ly=318)   # Room *-- ParallaxLayer
    s.path("M214,250 H229 V360 H244", agg, label="*", lx=234, ly=350)  # Room o-- Entity
    s.path("M339,450 V411", "", tri)                        # Actor --|> Entity
    s.path("M244,480 H214", comp)                           # Actor *-- Komponen
    s.path("M119,580 V566 H339", "", "")                    # Player joins
    s.path("M339,580 V531", "", tri)                        # Enemy --|> Actor
    s.path("M464,610 H434", "", tri)                        # Boss --|> Enemy
    s.path("M654,600 H669 V480 H684", comp, label="1..3", lx=674, ly=474)  # Boss *-- BossPhase
    s.path("M654,620 H684", comp)                           # Boss *-- ShadowStrings
    s.path("M119,661 V700", comp)                           # Player *-- AbilitySet
    s.path("M214,730 H244", agg)                            # AbilitySet o-- Ability
    s.path("M821,724 V712 H449 V730 H434", "", tri)        # WallCling bus --|> Ability
    s.path("M529,724 V712", "", "")
    s.path("M675,724 V712", "", "")
    s.path("M924,190 H910 V92 H924", "", arr, dashed=True)   # factories read ContentDb
    for y in (290, 390, 490, 584):
        s.path(f"M924,{y} H910 V190", "", "", dashed=True)

    markers = (
        '<marker id="cls-tri" viewBox="0 0 14 14" refX="13" refY="7" markerWidth="14" markerHeight="14" orient="auto-start-reverse" markerUnits="userSpaceOnUse">'
        '<path d="M1 1L13 7L1 13Z" class="mk mk--hollow"/></marker>'
        '<marker id="cls-comp" viewBox="0 0 18 10" refX="1" refY="5" markerWidth="18" markerHeight="10" orient="auto-start-reverse" markerUnits="userSpaceOnUse">'
        '<path d="M1 5L9 1L17 5L9 9Z" class="mk mk--fill"/></marker>'
        '<marker id="cls-agg" viewBox="0 0 18 10" refX="1" refY="5" markerWidth="18" markerHeight="10" orient="auto-start-reverse" markerUnits="userSpaceOnUse">'
        '<path d="M1 5L9 1L17 5L9 9Z" class="mk mk--hollow"/></marker>'
        '<marker id="cls-arr" viewBox="0 0 12 12" refX="11" refY="6" markerWidth="12" markerHeight="12" orient="auto-start-reverse" markerUnits="userSpaceOnUse">'
        '<path d="M1 1L11 6L1 11" class="mk"/></marker>')
    return s.render(markers)


def inject(text: str, name: str, svg: str) -> str:
    pat = re.compile(rf"(<!-- diagram:{name} -->).*?(<!-- /diagram:{name} -->)", re.S)
    if not pat.search(text):
        raise SystemExit(f"marker diagram:{name} not found in {INDEX}")
    return pat.sub(lambda m: m.group(1) + "\n" + svg + "\n" + m.group(2), text)


def main() -> None:
    text = INDEX.read_text(encoding="utf-8")
    text = inject(text, "class", classes())
    text = inject(text, "erd", erd())
    INDEX.write_text(text, encoding="utf-8", newline="\n")
    print("diagrams written to", INDEX)


if __name__ == "__main__":
    main()
