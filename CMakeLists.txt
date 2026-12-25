cmake_minimum_required(VERSION 3.25)
project(Shadowstring VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(SHADOW_BUILD_TESTS "Build the doctest suite" ON)
if(EMSCRIPTEN)
  set(SHADOW_BUILD_TESTS OFF)
endif()

include(FetchContent)
include(cmake/Dependencies.cmake)
include(cmake/GameData.cmake)

# Simulation, rendering and scenes live in one library so the tests link
# the exact code the game runs.
file(GLOB_RECURSE SHADOW_SOURCES CONFIGURE_DEPENDS src/*.cpp)
list(FILTER SHADOW_SOURCES EXCLUDE REGEX ".*/main\\.cpp$")

add_library(shadow_core STATIC ${SHADOW_SOURCES})
target_include_directories(shadow_core PUBLIC src)
target_link_libraries(shadow_core PUBLIC raylib nlohmann_json::nlohmann_json)
target_compile_definitions(shadow_core PUBLIC SHADOW_VERSION="${PROJECT_VERSION}")
if(NOT MSVC)
  target_compile_options(shadow_core PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-sign-conversion)
endif()

add_executable(shadowstring src/main.cpp)
target_link_libraries(shadowstring PRIVATE shadow_core)
add_dependencies(shadowstring gamedata)

if(EMSCRIPTEN)
  set_target_properties(shadowstring PROPERTIES OUTPUT_NAME "index" SUFFIX ".html")
  target_link_options(shadowstring PRIVATE
    -sUSE_GLFW=3
    -sALLOW_MEMORY_GROWTH=1
    -sINITIAL_MEMORY=33554432
    -sSTACK_SIZE=1048576
    -sENVIRONMENT=web
    -sEXPORTED_RUNTIME_METHODS=[]
    "-sEXPORTED_FUNCTIONS=['_main','_ss_touch','_ss_pause']"
    -lidbfs.js
    --shell-file ${CMAKE_SOURCE_DIR}/web/shell.html
    "SHELL:--preload-file ${SHADOW_GAMEDATA_DIR}@/gamedata"
  )
  set_property(TARGET shadowstring APPEND PROPERTY LINK_DEPENDS ${CMAKE_SOURCE_DIR}/web/shell.html)
  # Relink (and repack index.data) whenever a staged game file changes.
  set_property(TARGET shadowstring APPEND PROPERTY LINK_DEPENDS ${SHADOW_GAMEDATA_STAGED})
  add_custom_command(TARGET shadowstring POST_BUILD
    COMMAND ${CMAKE_COMMAND} -DOUT_DIR=$<TARGET_FILE_DIR:shadowstring> -P ${CMAKE_SOURCE_DIR}/cmake/StampWebBuild.cmake
    VERBATIM)
elseif(WIN32)
  if(CMAKE_BUILD_TYPE STREQUAL "Release")
    set_target_properties(shadowstring PROPERTIES WIN32_EXECUTABLE ON)
    if(NOT MSVC)
      target_link_options(shadowstring PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
  endif()
endif()

if(SHADOW_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
