add_executable(shadow_tests
  test_main.cpp
  test_fixed_step.cpp
  test_collision.cpp
  test_player_timing.cpp
  test_combat.cpp
  test_content.cpp
  test_boss.cpp
  test_save.cpp
  test_world_hub.cpp
  test_validator.cpp
  test_audio.cpp
  test_world_look.cpp
  test_traversal.cpp
)
target_link_libraries(shadow_tests PRIVATE shadow_core doctest::doctest)
target_compile_definitions(shadow_tests PRIVATE SHADOW_CONTENT_DIR="${CMAKE_SOURCE_DIR}/content/")
if(WIN32 AND NOT MSVC)
  target_link_options(shadow_tests PRIVATE -static -static-libgcc -static-libstdc++)
endif()
add_test(NAME shadow_tests COMMAND shadow_tests)

# The content checker over the real repository: world graph, two-way doors,
# and a licence line in assets/CREDITS.md for every shipped asset.
add_executable(shadow_content_check ${CMAKE_SOURCE_DIR}/tools/content_check.cpp)
target_link_libraries(shadow_content_check PRIVATE shadow_core)
if(WIN32 AND NOT MSVC)
  target_link_options(shadow_content_check PRIVATE -static -static-libgcc -static-libstdc++)
endif()
add_test(NAME content_validator COMMAND shadow_content_check ${CMAKE_SOURCE_DIR})
