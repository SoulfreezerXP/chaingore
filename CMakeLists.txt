cmake_minimum_required(VERSION 3.25)
project(ChainGore LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(SOURCES
  src/main.cpp
  src/engine/engine.cpp
  src/engine/world.cpp
  src/engine/level.cpp
  src/engine/event_queue.cpp
  src/engine/input_processor.cpp
  src/engine/platform/platform_web.cpp
  src/game/game.cpp
)
set(HEADERS
  include/engine/engine.h
  include/engine/world.h
  include/engine/level.h
  include/engine/event_queue.h
  include/engine/input_processor.h
  include/engine/game_interface.h
  include/engine/platform/platform.h
  include/game/game.h
)

add_executable(game ${SOURCES} ${HEADERS})
target_include_directories(game PRIVATE include)
set_target_properties(game PROPERTIES OUTPUT_NAME index SUFFIX ".html")
target_compile_options(game PRIVATE
  -Wall -Wextra -Wpedantic -Werror
  -Wconversion -Wsign-conversion -Wshadow -Wold-style-cast -Wcast-align
  -Wnon-virtual-dtor -Woverloaded-virtual -Wformat=2 -Wundef
  -Wdouble-promotion -Wimplicit-fallthrough -Wextra-semi
  -Wzero-as-null-pointer-constant -Wnull-dereference -Wmissing-declarations
  -Wunreachable-code -Wswitch-enum -Wdeprecated
  $<$<CONFIG:Release>:-O3>
  $<$<CONFIG:Release>:-flto>
)
target_compile_definitions(game PRIVATE $<$<CONFIG:Release>:NDEBUG>)
target_link_options(game PRIVATE
  $<$<CONFIG:Release>:-O3>
  $<$<CONFIG:Release>:-flto>
  -sEXIT_RUNTIME=0
  --shell-file "${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html"
)
set_property(TARGET game APPEND PROPERTY LINK_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html"
)
