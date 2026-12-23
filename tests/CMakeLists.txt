add_executable(shadow_tests
  test_main.cpp
  test_fixed_step.cpp
  test_collision.cpp
  test_player_timing.cpp
  test_combat.cpp
  test_content.cpp
  test_boss.cpp
)
target_link_libraries(shadow_tests PRIVATE shadow_core doctest::doctest)
target_compile_definitions(shadow_tests PRIVATE SHADOW_CONTENT_DIR="${CMAKE_SOURCE_DIR}/content/")
if(WIN32 AND NOT MSVC)
  target_link_options(shadow_tests PRIVATE -static -static-libgcc -static-libstdc++)
endif()
add_test(NAME shadow_tests COMMAND shadow_tests)
