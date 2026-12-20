cmake_minimum_required(VERSION 3.25)
project(ChainGore LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)
set(GLM_BUILD_LIBRARY OFF CACHE BOOL "" FORCE)
set(GLM_BUILD_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(glm
  URL https://github.com/g-truc/glm/archive/refs/tags/1.0.1.tar.gz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  SYSTEM)
FetchContent_Declare(nlohmann_json
  URL https://github.com/nlohmann/json/archive/refs/tags/v3.11.3.tar.gz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  SYSTEM)
FetchContent_Declare(cgltf
  URL https://github.com/jkuhlmann/cgltf/archive/refs/tags/v1.15.tar.gz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  SOURCE_SUBDIR unused)
FetchContent_MakeAvailable(glm nlohmann_json cgltf)

add_library(cgltf_impl STATIC src/thirdparty/cgltf_impl.cpp)
target_include_directories(cgltf_impl SYSTEM PUBLIC "${cgltf_SOURCE_DIR}")

set(SOURCES
  src/main.cpp
  src/engine/engine.cpp
  src/engine/world.cpp
  src/engine/level.cpp
  src/engine/entity.cpp
  src/engine/renderer.cpp
  src/engine/camera.cpp
  src/engine/light.cpp
  src/engine/particle_emitter.cpp
  src/engine/decal_emitter.cpp
  src/engine/decal.cpp
  src/engine/model_entity.cpp
  src/engine/mesh.cpp
  src/engine/material.cpp
  src/engine/material_layer.cpp
  src/engine/texture.cpp
  src/engine/bone.cpp
  src/engine/animation.cpp
  src/engine/model.cpp
  src/engine/model_loader.cpp
  src/engine/glb_loader.cpp
  src/engine/collision_shape.cpp
  src/engine/destructible.cpp
  src/engine/compound_destructible.cpp
  src/engine/component_destructible.cpp
  src/engine/contour_destructible.cpp
  src/engine/skeletal_destructible.cpp
  src/engine/shatter_destructible.cpp
  src/engine/model_extender.cpp
  src/engine/event_queue.cpp
  src/engine/input_processor.cpp
  src/engine/platform/platform_web.cpp
  src/game/game.cpp
  src/game/player.cpp
  src/game/terrain_overlay_painter.cpp
)
set(HEADERS
  include/engine/engine.h
  include/engine/world.h
  include/engine/level.h
  include/engine/entity.h
  include/engine/renderer.h
  include/engine/camera.h
  include/engine/light.h
  include/engine/particle_emitter.h
  include/engine/decal_emitter.h
  include/engine/decal.h
  include/engine/model_entity.h
  include/engine/mesh.h
  include/engine/material.h
  include/engine/material_layer.h
  include/engine/texture.h
  include/engine/bone.h
  include/engine/animation.h
  include/engine/model.h
  include/engine/model_loader.h
  include/engine/glb_loader.h
  include/engine/collision_shape.h
  include/engine/destructible.h
  include/engine/compound_destructible.h
  include/engine/component_destructible.h
  include/engine/contour_destructible.h
  include/engine/skeletal_destructible.h
  include/engine/shatter_destructible.h
  include/engine/model_extender.h
  include/engine/event_queue.h
  include/engine/input_processor.h
  include/engine/game_interface.h
  include/engine/platform/platform.h
  include/game/game.h
  include/game/player.h
  include/game/terrain_overlay_painter.h
)

add_executable(game ${SOURCES} ${HEADERS})
target_include_directories(game PRIVATE include)
target_link_libraries(game PRIVATE glm::glm nlohmann_json::nlohmann_json cgltf_impl)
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
  "SHELL:--preload-file \"${CMAKE_CURRENT_SOURCE_DIR}/assets/models@/assets/models\""
)
set_property(TARGET game APPEND PROPERTY LINK_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/player/model.json"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/player/model.glb"
)
