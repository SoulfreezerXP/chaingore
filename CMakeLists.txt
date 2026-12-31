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
FetchContent_MakeAvailable(glm nlohmann_json)

find_program(EMBUILDER NAMES embuilder REQUIRED)
execute_process(
  COMMAND "${EMBUILDER}" build libpng
  COMMAND_ERROR_IS_FATAL ANY
)

set(GAME_EXT_SOURCES
  src/engine/game_ext/box_sweep.cpp
  src/engine/game_ext/camera.cpp
  src/engine/game_ext/collision_handler.cpp
  src/engine/game_ext/entity.cpp
  src/engine/game_ext/level.cpp
  src/engine/game_ext/level_registry.cpp
  src/engine/game_ext/light.cpp
  src/engine/game_ext/model_entity.cpp
  src/engine/game_ext/physics.cpp
  src/engine/game_ext/scene_renderer.cpp
  src/engine/game_ext/world.cpp
)
set(GAMEPLAY_SOURCES
  src/chaingore/bat.cpp
  src/chaingore/boss.cpp
  src/chaingore/breakable.cpp
  src/chaingore/combat.cpp
  src/chaingore/enemy.cpp
  src/chaingore/house.cpp
  src/chaingore/wall.cpp
  src/chaingore/level_demo.cpp
  src/chaingore/pickup.cpp
  src/chaingore/player.cpp
  src/chaingore/player_camera.cpp
  src/chaingore/player_controls.cpp
  src/chaingore/raven.cpp
  src/chaingore/roof.cpp
  src/chaingore/scenery.cpp
  src/chaingore/shambler.cpp
  src/chaingore/trigger_context_registry.cpp
)
set(SOURCES
  src/main.cpp
  ${GAMEPLAY_SOURCES}
  src/chaingore/chaingore.cpp
  src/chaingore/debris.cpp
  src/chaingore/soul_flow.cpp
  src/chaingore/effects.cpp
  src/chaingore/hud.cpp
  src/chaingore/soundscape.cpp
  src/chaingore/start_screen.cpp
  src/engine/engine.cpp
  ${GAME_EXT_SOURCES}
  src/engine/game/world.cpp
  src/engine/game/level.cpp
  src/engine/game/level_registry.cpp
  src/engine/game/collision_handler.cpp
  src/engine/game/trigger_queue.cpp
  src/engine/game/entity.cpp
  src/engine/renderer/renderer_interface.cpp
  src/renderer/renderer_rich.cpp
  src/engine/game/camera.cpp
  src/engine/game/light.cpp
  src/engine/game/particle_emitter.cpp
  src/engine/game/particle_system.cpp
  src/engine/game/decal_system.cpp
  src/engine/game/decal_emitter.cpp
  src/engine/game/decal.cpp
  src/engine/game/box.cpp
  src/engine/game/sprite.cpp
  src/engine/game/filled_area.cpp
  src/engine/game/rectangle.cpp
  src/engine/game/text.cpp
  src/engine/game/particle_batch.cpp
  src/engine/game/model_entity.cpp
  src/engine/game/material.cpp
  src/engine/game/sound.cpp
  src/engine/game/texture.cpp
  src/engine/game/model.cpp
  src/engine/game/mesh.cpp
  src/engine/tools/sound_engine.cpp
  src/engine/tools/asset_manager.cpp
  src/engine/tools/asset_loader.cpp
  src/engine/tools/event_queue.cpp
  src/engine/tools/input_processor.cpp
  src/engine/platform/platform_web.cpp
)
set(HEADERS
  src/chaingore/bat.h
  src/chaingore/boss.h
  src/chaingore/breakable.h
  src/chaingore/chaingore.h
  src/chaingore/combat.h
  src/chaingore/debris.h
  src/chaingore/soul_flow.h
  src/chaingore/effects.h
  src/chaingore/enemy.h
  src/chaingore/wall.h
  src/chaingore/hud.h
  src/chaingore/level_demo.h
  src/chaingore/pickup.h
  src/chaingore/player.h
  src/chaingore/player_camera.h
  src/chaingore/player_controls.h
  src/chaingore/raven.h
  src/chaingore/roof.h
  src/chaingore/scenery.h
  src/chaingore/shambler.h
  src/chaingore/soundscape.h
  src/chaingore/start_screen.h
  src/chaingore/trigger_context_registry.h
  src/engine/game_ext/box_sweep.h
  src/engine/game_ext/collision_handler.h
  src/engine/game_ext/level_registry.h
  src/engine/game_ext/physics.h
  include/engine/game_ext/camera.h
  include/engine/game_ext/entity.h
  include/engine/game_ext/entity_state.h
  include/engine/game_ext/group_entity.h
  include/engine/game_ext/level.h
  include/engine/game_ext/light.h
  include/engine/game_ext/model_entity.h
  include/engine/game_ext/scene_renderer.h
  include/engine/game_ext/trigger_message.h
  include/engine/game_ext/world.h
  include/engine/game/sound_engine_interface.h
  include/engine/game/asset_id.h
  include/engine/game/asset_reader_interface.h
  include/engine/game/asset_manager_interface.h
  src/engine/debug_keys.h
  src/engine/engine.h
  include/engine/game/world.h
  include/engine/game/level.h
  src/engine/game/level_registry.h
  src/engine/game/collision_handler.h
  src/engine/game/trigger_queue.h
  include/engine/game/trigger.h
  include/engine/game/entity.h
  include/engine/game/group_entity.h
  include/engine/renderer/renderer_interface.h
  include/engine/renderer/collision_debug.h
  include/engine/renderer/performance_metrics.h
  include/renderer/renderer_rich.h
  include/engine/game/camera.h
  include/engine/game/light.h
  include/engine/game/particle_emitter.h
  src/engine/game/particle_system.h
  src/engine/game/decal_system.h
  include/engine/game/decal_emitter.h
  include/engine/game/decal.h
  include/engine/game/box.h
  include/engine/game/sprite.h
  include/engine/game/filled_area.h
  include/engine/game/rectangle.h
  include/engine/game/text.h
  include/engine/game/particle_batch.h
  include/engine/game/model_entity.h
  include/engine/game/mesh.h
  include/engine/game/material.h
  include/engine/game/sound.h
  include/engine/game/texture.h
  include/engine/game/bone.h
  include/engine/game/animation.h
  include/engine/game/model.h
  src/engine/tools/sound_engine.h
  src/engine/tools/asset_manager.h
  src/engine/tools/asset_loader.h
  include/engine/game/surface_hit.h
  include/engine/game/collision_mesh.h
  include/engine/game/collision_shape.h
  src/engine/tools/event_queue.h
  src/engine/tools/input_processor.h
  include/engine/game/game_interface.h
  include/engine/game/engine_tools_interface.h
  include/engine/game/event.h
  include/engine/game/event_reader_interface.h
  include/engine/game/model_shape.h
  include/engine/game/render_submission_interface.h
  src/engine/platform/platform.h
)

add_executable(chaingore ${SOURCES} ${HEADERS})
target_include_directories(chaingore PRIVATE include)
target_link_libraries(chaingore PRIVATE glm::glm nlohmann_json::nlohmann_json)
set_target_properties(chaingore PROPERTIES OUTPUT_NAME index SUFFIX ".html")
target_compile_options(chaingore PRIVATE
  -fexceptions
  -Wall -Wextra -Wpedantic -Werror
  -Wconversion -Wsign-conversion -Wshadow -Wold-style-cast -Wcast-align
  -Wnon-virtual-dtor -Woverloaded-virtual -Wformat=2 -Wundef
  -Wdouble-promotion -Wimplicit-fallthrough -Wextra-semi
  -Wzero-as-null-pointer-constant -Wnull-dereference -Wmissing-declarations
  -Wunreachable-code -Wswitch-enum -Wdeprecated
  $<$<CONFIG:Release>:-O3>
  $<$<CONFIG:Release>:-flto>
)
target_compile_definitions(chaingore PRIVATE $<$<CONFIG:Release>:NDEBUG>)
target_link_options(chaingore PRIVATE
  -fexceptions
  -sMIN_WEBGL_VERSION=2
  -sMAX_WEBGL_VERSION=2
  --use-port=libpng
  $<$<CONFIG:Release>:-O3>
  $<$<CONFIG:Release>:-flto>
  -sEXIT_RUNTIME=0
  -sALLOW_MEMORY_GROWTH=1
  "SHELL:--js-library \"${CMAKE_CURRENT_SOURCE_DIR}/src/engine/platform/sound_web.js\""
  "SHELL:--js-library \"${CMAKE_CURRENT_SOURCE_DIR}/src/engine/platform/window_web.js\""
  --shell-file "${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html"
)
file(GLOB_RECURSE RUNTIME_ASSETS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/*")
# The executable can be built while the runtime asset library is being rebuilt.
if(RUNTIME_ASSETS)
  target_link_options(chaingore PRIVATE
    "SHELL:--preload-file \"${CMAKE_CURRENT_SOURCE_DIR}/assets@/assets\""
  )
endif()
set_property(TARGET chaingore APPEND PROPERTY LINK_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/src/engine/platform/sound_web.js"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/engine/platform/window_web.js"
  "${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html"
  ${RUNTIME_ASSETS}
)

# Standalone engine tests. The browser build remains independent of Node.
add_executable(game_ext_tests EXCLUDE_FROM_ALL
  tests/game_ext_tick.cpp
  ${GAME_EXT_SOURCES}
  src/engine/tools/event_queue.cpp
  src/engine/tools/input_processor.cpp
  src/engine/game/model.cpp
  src/engine/game/material.cpp
  src/engine/game/texture.cpp
)
target_include_directories(game_ext_tests PRIVATE include src)
target_link_libraries(game_ext_tests PRIVATE glm::glm)
target_compile_options(game_ext_tests PRIVATE -fexceptions)
target_link_options(game_ext_tests PRIVATE -fexceptions -sENVIRONMENT=node -sEXIT_RUNTIME=1)

# Run with Node from the repository root to exercise the shipped model data.
add_executable(gameplay_tests EXCLUDE_FROM_ALL
  tests/gameplay.cpp
  ${GAMEPLAY_SOURCES}
  ${GAME_EXT_SOURCES}
  src/engine/tools/asset_manager.cpp
  src/engine/tools/asset_loader.cpp
  src/engine/tools/event_queue.cpp
  src/engine/game/model.cpp
  src/engine/game/mesh.cpp
  src/engine/game/material.cpp
  src/engine/game/sound.cpp
  src/engine/game/texture.cpp
)
target_include_directories(gameplay_tests PRIVATE include src)
target_link_libraries(gameplay_tests PRIVATE glm::glm nlohmann_json::nlohmann_json)
target_compile_options(gameplay_tests PRIVATE -fexceptions)
target_link_options(gameplay_tests PRIVATE -fexceptions --use-port=libpng
  -sENVIRONMENT=node -sEXIT_RUNTIME=1 -sNODERAWFS=1 -sALLOW_MEMORY_GROWTH=1)
