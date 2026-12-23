# Stages only the files the game loads into <build>/gamedata. The desktop
# build reads that folder next to the executable; the web build packs it
# with --preload-file. Keeping one list means nothing unused ships.
set(SHADOW_GAMEDATA_DIR "${CMAKE_BINARY_DIR}/gamedata")

set(SHADOW_GAMEDATA_FILES
  "content/areas.json"
  "content/attacks.json"
  "content/backdrops.json"
  "content/enemy_types.json"
  "content/bosses.json"
  "content/rooms/wood_01.json"
  "content/rooms/wood_arena.json"
  "shaders/sprite.fs"
  "shaders/post.fs"
  "assets/hero/hero-knight/Sprites/Idle.png"
  "assets/hero/hero-knight/Sprites/Run.png"
  "assets/hero/hero-knight/Sprites/Jump.png"
  "assets/hero/hero-knight/Sprites/Fall.png"
  "assets/hero/hero-knight/Sprites/Attack1.png"
  "assets/hero/hero-knight/Sprites/Attack2.png"
  "assets/hero/hero-knight/Sprites/Take Hit.png"
  "assets/hero/hero-knight/Sprites/Death.png"
  "assets/derived/hero-dash.png"
  "assets/backgrounds/dark-forest/dark_forest_1.png"
  "assets/backgrounds/dark-forest/dark_forest_2.png"
  "assets/backgrounds/dark-forest/dark_forest_3.png"
  "assets/backgrounds/dark-forest/dark_forest_4.png"
  "assets/backgrounds/dark-forest/dark_forest_5.png"
  "assets/tiles/gothicvania-swamp/Evironment/tileset.png"
  "assets/enemies/monsters-creatures-fantasy/Monsters_Creatures_Fantasy/Monsters_Creatures_Fantasy/Goblin/Idle.png"
  "assets/enemies/monsters-creatures-fantasy/Monsters_Creatures_Fantasy/Monsters_Creatures_Fantasy/Goblin/Run.png"
  "assets/enemies/monsters-creatures-fantasy/Monsters_Creatures_Fantasy/Monsters_Creatures_Fantasy/Goblin/Attack.png"
  "assets/enemies/monsters-creatures-fantasy/Monsters_Creatures_Fantasy/Monsters_Creatures_Fantasy/Goblin/Take Hit.png"
  "assets/enemies/monsters-creatures-fantasy/Monsters_Creatures_Fantasy/Monsters_Creatures_Fantasy/Goblin/Death.png"
  "assets/enemies/monsters-creatures-fantasy/Monsters_Creatures_Fantasy/Monsters_Creatures_Fantasy/Mushroom/Idle.png"
  "assets/enemies/monsters-creatures-fantasy/Monsters_Creatures_Fantasy/Monsters_Creatures_Fantasy/Mushroom/Run.png"
  "assets/enemies/monsters-creatures-fantasy/Monsters_Creatures_Fantasy/Monsters_Creatures_Fantasy/Mushroom/Attack.png"
  "assets/enemies/monsters-creatures-fantasy/Monsters_Creatures_Fantasy/Monsters_Creatures_Fantasy/Mushroom/Take Hit.png"
  "assets/enemies/monsters-creatures-fantasy/Monsters_Creatures_Fantasy/Monsters_Creatures_Fantasy/Mushroom/Death.png"
  "assets/bosses/evil-wizard-2/Sprites/Idle.png"
  "assets/bosses/evil-wizard-2/Sprites/Run.png"
  "assets/bosses/evil-wizard-2/Sprites/Fall.png"
  "assets/bosses/evil-wizard-2/Sprites/Attack1.png"
  "assets/bosses/evil-wizard-2/Sprites/Attack2.png"
  "assets/bosses/evil-wizard-2/Sprites/Take hit.png"
  "assets/bosses/evil-wizard-2/Sprites/Death.png"
  "assets/bosses/evil-wizard-3/Sprites/Projectile/Moving.png"
  "assets/vfx/pixel-battle-effects/Effect 2 - Sprite Sheet.png"
  "assets/vfx/pixel-battle-effects/Effect 3 - Sprite Sheet.png"
  "assets/vfx/smoke-puff/smoke_5.png"
)

set(SHADOW_GAMEDATA_STAGED)
foreach(_rel IN LISTS SHADOW_GAMEDATA_FILES)
  set(_src "${CMAKE_SOURCE_DIR}/${_rel}")
  set(_dst "${SHADOW_GAMEDATA_DIR}/${_rel}")
  if(NOT EXISTS "${_src}")
    message(FATAL_ERROR "Game data file is missing: ${_rel}")
  endif()
  add_custom_command(
    OUTPUT "${_dst}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${_src}" "${_dst}"
    DEPENDS "${_src}"
    COMMENT "Staging ${_rel}"
    VERBATIM)
  list(APPEND SHADOW_GAMEDATA_STAGED "${_dst}")
endforeach()

add_custom_target(gamedata ALL DEPENDS ${SHADOW_GAMEDATA_STAGED})
