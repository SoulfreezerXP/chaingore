cmake_minimum_required(VERSION 3.25)
project(Game LANGUAGES CXX)

if(NOT EMSCRIPTEN)
  message(FATAL_ERROR "Configure with emcmake.")
endif()

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_program(CLANG_FORMAT NAMES clang-format-22 clang-format REQUIRED)
find_program(CLANG_TIDY NAMES clang-tidy-22 clang-tidy REQUIRED)

set(SOURCES
  src/main.cpp
  src/engine/Engine.cpp
  src/engine/EventQueue.cpp
  src/engine/platform/PlatformWeb.cpp
  src/game/Game.cpp
)
set(HEADERS
  include/engine/Engine.h
  include/engine/EventQueue.h
  include/engine/GameInterface.h
  include/engine/Renderer.h
  include/engine/RenderQueue.h
  include/engine/platform/Platform.h
  include/game/Game.h
)

add_custom_target(format-check ALL
  COMMAND "${CLANG_FORMAT}" --dry-run --Werror ${SOURCES} ${HEADERS}
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  VERBATIM
)

execute_process(
  COMMAND "${CMAKE_CXX_COMPILER}" --cflags
  OUTPUT_VARIABLE EMSCRIPTEN_CLANG_FLAGS
  OUTPUT_STRIP_TRAILING_WHITESPACE
  COMMAND_ERROR_IS_FATAL ANY
)
separate_arguments(EMSCRIPTEN_CLANG_FLAGS NATIVE_COMMAND "${EMSCRIPTEN_CLANG_FLAGS}")
set(TIDY_COMMAND "${CLANG_TIDY}")
foreach(FLAG IN LISTS EMSCRIPTEN_CLANG_FLAGS)
  list(APPEND TIDY_COMMAND "--extra-arg=${FLAG}")
endforeach()

add_custom_target(tidy-check
  COMMAND ${TIDY_COMMAND} -p "${CMAKE_BINARY_DIR}" ${SOURCES}
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  VERBATIM
)
add_dependencies(tidy-check format-check)

add_executable(game ${SOURCES} ${HEADERS})
add_dependencies(game tidy-check)
target_include_directories(game PRIVATE include)
set_target_properties(game PROPERTIES
  OUTPUT_NAME index
  SUFFIX ".html"
)
target_compile_options(game PRIVATE
  -Wall
  -Wextra
  -Wpedantic
  -Werror
  -Wconversion
  -Wsign-conversion
  -Wshadow
  -Wold-style-cast
  -Wcast-align
  -Wnon-virtual-dtor
  -Woverloaded-virtual
  -Wformat=2
  -Wundef
  -Wdouble-promotion
  -Wimplicit-fallthrough
  -Wextra-semi
  -Wzero-as-null-pointer-constant
  -Wnull-dereference
  -Wmissing-declarations
  -Wunreachable-code
  -Wswitch-enum
  -Wdeprecated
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
  "${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html")
