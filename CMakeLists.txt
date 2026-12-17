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

find_program(CLANG_FORMAT NAMES clang-format-22 clang-format)
find_program(CLANG_TIDY NAMES clang-tidy-22 clang-tidy REQUIRED)

include(FetchContent)
set(GLM_BUILD_LIBRARY OFF CACHE BOOL "" FORCE)
set(GLM_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
set(JSON_SystemInclude ON CACHE BOOL "" FORCE)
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

find_program(EMBUILDER NAMES embuilder REQUIRED)
execute_process(
  COMMAND "${EMBUILDER}" build libpng
  COMMAND_ERROR_IS_FATAL ANY
)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/tools/prepare_iso_assets.py"
  "${CMAKE_CURRENT_SOURCE_DIR}/tools/prepare_triposr_models.py"
  "${CMAKE_CURRENT_SOURCE_DIR}/tools/package_model_geometry.py"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/imported-player/source.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/imported-saw/source.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a11/roof-wood-color.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a11/roof-wood-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a11/roof-large-front-color.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a11/roof-large-front-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a11/roof-large-back-color.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a11/roof-large-back-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a11/masonry-color.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a11/masonry-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a11/wall-color.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a11/wall-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a11/plaster-color.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a11/plaster-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a11/foliage-color.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a11/foliage-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a11/cloth-color.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a11/cloth-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a11/housing-color.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a11/housing-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a11/metal-color.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a11/metal-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a11/skin-color.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a11/skin-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/tools/prepare_destruction_fragments.py"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/wall-color.jpg"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/wall-normal.jpg"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/floor-color.jpg"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/floor-normal.jpg"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/wood-color.jpg"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/wood-normal.jpg"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/bed/bed.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/cabinet/cabinet.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/stool/stool.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a6/wall-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a6/grass-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a6/floor-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a6/wood-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a6/foliage-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a6/roof-large-front-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a6/roof-large-back-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a6/couch-back-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a6/couch-seat-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a6/couch-arm-side-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a6/couch-front-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a6/couch-arm-top-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a6/bed-top-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a6/cabinet-front-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a6/soil-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a6/plaster-normal.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a3/floor-color.jpg"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a3/grass-color.jpg"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a3/roof-large-back-color.jpg"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a3/roof-large-front-color.jpg"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a3/wall-color.jpg"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a4/ground-mask.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a4/plaster-color.jpg"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a4/soil-color.jpg"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a4/wall-mask.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a5/leaf-litter.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a5/gravel.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a5/dirt-wear.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a5/floor-scuffs.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/materials/a3/cabinet-front-color.jpg"
)
execute_process(
  COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/prepare_iso_assets.py" "${CMAKE_CURRENT_BINARY_DIR}/iso-materials"
  COMMAND_ERROR_IS_FATAL ANY
)

execute_process(
  COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/prepare_destruction_fragments.py" "${CMAKE_CURRENT_BINARY_DIR}/destruction-models"
  COMMAND_ERROR_IS_FATAL ANY
)
file(GLOB DESTRUCTION_MODELS "${CMAKE_CURRENT_BINARY_DIR}/destruction-models/*.glb")
execute_process(
  COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/prepare_triposr_models.py" "${CMAKE_CURRENT_BINARY_DIR}/triposr-models"
  COMMAND_ERROR_IS_FATAL ANY
)
set(TRIPOSR_MODELS "${CMAKE_CURRENT_BINARY_DIR}/triposr-models/player.glb" "${CMAKE_CURRENT_BINARY_DIR}/triposr-models/chainsaw.glb")
execute_process(
  COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/package_model_geometry.py"
    "${CMAKE_CURRENT_BINARY_DIR}/destruction-models"
    "${CMAKE_CURRENT_BINARY_DIR}/triposr-models"
    "${CMAKE_CURRENT_BINARY_DIR}/model-assets"
  COMMAND_ERROR_IS_FATAL ANY
)
file(GLOB_RECURSE MODEL_MANIFESTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/*/model.json")
file(GLOB_RECURSE MODEL_GENERATED "${CMAKE_CURRENT_BINARY_DIR}/model-assets/*.glb")

set(SOURCES
  src/game/SceneEffects.cpp
  src/engine/InputProcessor.cpp
  src/engine/OpenGLRenderer.cpp
  src/engine/GLBLoader.cpp
  src/engine/TextureStore.cpp
  src/engine/Model3DLoader.cpp
  src/game/SceneAssets.cpp
  src/engine/CollisionHandler.cpp
  src/main.cpp
  src/engine/Engine.cpp
  src/engine/EventQueue.cpp
  src/engine/platform/PerformanceOverlay.cpp
  src/engine/platform/PlatformWeb.cpp
  src/game/Game.cpp
)
set(HEADERS
  include/engine/IsoView.h
  include/game/SceneIndex.h
  include/game/SceneEffects.h
  include/engine/ActionQueue.h
  include/engine/GameObject.h
  include/engine/InputProcessor.h
  include/engine/OpenGLRenderer.h
  include/engine/GLBLoader.h
  include/engine/Mesh3D.h
  include/engine/GameObject3D.h
  include/engine/TextureStore.h
  include/engine/Model3D.h
  include/engine/Model3DLoader.h
  include/game/Models.h
  include/game/SceneAssets.h
  include/engine/CollisionHandler.h
  include/engine/Engine.h
  include/engine/EventQueue.h
  include/engine/GameInterface.h
  include/engine/Renderer.h
  include/engine/RenderQueue.h
  include/engine/platform/Platform.h
  src/engine/platform/PerformanceOverlay.h
  include/game/Game.h
)

set(FORMAT_STAMP "${CMAKE_CURRENT_BINARY_DIR}/format-check.stamp")
set(TIDY_STAMP "${CMAKE_CURRENT_BINARY_DIR}/tidy-check.stamp")

if(CLANG_FORMAT)
  add_custom_command(
    OUTPUT "${FORMAT_STAMP}"
    COMMAND "${CLANG_FORMAT}" --dry-run --Werror ${SOURCES} ${HEADERS}
    COMMAND "${CMAKE_COMMAND}" -E touch "${FORMAT_STAMP}"
    DEPENDS ${SOURCES} ${HEADERS} .clang-format CMakeLists.txt "${CLANG_FORMAT}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    VERBATIM
  )
  add_custom_target(format-check DEPENDS "${FORMAT_STAMP}")
endif()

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

add_custom_command(
  OUTPUT "${TIDY_STAMP}"
  COMMAND ${TIDY_COMMAND} -p "${CMAKE_BINARY_DIR}" ${SOURCES}
  COMMAND "${CMAKE_COMMAND}" -E touch "${TIDY_STAMP}"
  DEPENDS ${SOURCES} ${HEADERS} .clang-tidy CMakeLists.txt
          "${CLANG_TIDY}" "${CMAKE_BINARY_DIR}/compile_commands.json"
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  VERBATIM
)
add_custom_target(tidy-check DEPENDS "${TIDY_STAMP}")

execute_process(
  COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/engine/create_static_mesh_fixtures.py" "${CMAKE_CURRENT_BINARY_DIR}/static-mesh-fixtures"
  COMMAND_ERROR_IS_FATAL ANY
)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/tests/engine/create_static_mesh_fixtures.py")
add_executable(static-mesh-tests tests/engine/static_mesh.cpp src/engine/GLBLoader.cpp
  src/engine/TextureStore.cpp src/engine/Model3DLoader.cpp)
target_include_directories(static-mesh-tests PRIVATE include)
target_link_libraries(static-mesh-tests PRIVATE glm::glm cgltf_impl nlohmann_json::nlohmann_json)
target_compile_options(static-mesh-tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_options(static-mesh-tests PRIVATE -sEXIT_RUNTIME=1 --use-port=libpng
  "SHELL:--preload-file \"${CMAKE_CURRENT_BINARY_DIR}/static-mesh-fixtures@/fixtures\"")
file(GLOB_RECURSE STATIC_MESH_FIXTURES "${CMAKE_CURRENT_BINARY_DIR}/static-mesh-fixtures/*")
set_property(TARGET static-mesh-tests APPEND PROPERTY LINK_DEPENDS ${STATIC_MESH_FIXTURES})

add_executable(collision-tests tests/collision.cpp src/engine/CollisionHandler.cpp)
target_include_directories(collision-tests PRIVATE include)
target_link_libraries(collision-tests PRIVATE glm::glm)
target_link_options(collision-tests PRIVATE -sEXIT_RUNTIME=1)
add_executable(effects-tests
  tests/effects.cpp tests/scrolling.cpp
  src/game/Game.cpp src/game/SceneEffects.cpp src/engine/CollisionHandler.cpp
  src/engine/Engine.cpp src/engine/EventQueue.cpp src/engine/InputProcessor.cpp)
target_include_directories(effects-tests PRIVATE include)
target_link_libraries(effects-tests PRIVATE glm::glm)
target_compile_options(effects-tests PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_options(effects-tests PRIVATE -sEXIT_RUNTIME=1)
add_executable(game ${SOURCES} ${HEADERS})
add_dependencies(game tidy-check)
target_include_directories(game PRIVATE include)
target_link_libraries(game PRIVATE glm::glm nlohmann_json::nlohmann_json cgltf_impl)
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
  -sALLOW_MEMORY_GROWTH=1
  -sMIN_WEBGL_VERSION=2
  -sMAX_WEBGL_VERSION=2
  --use-port=libpng
  "SHELL:--preload-file \"${CMAKE_CURRENT_SOURCE_DIR}/assets@/assets\""
  "SHELL:--preload-file \"${CMAKE_CURRENT_BINARY_DIR}/iso-materials@/assets/shared_textures\""
  "SHELL:--preload-file \"${CMAKE_CURRENT_BINARY_DIR}/model-assets@/assets/models\""
  --js-library "${CMAKE_CURRENT_SOURCE_DIR}/web/performance-overlay.js"
  --shell-file "${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html"
)
set_property(TARGET game APPEND PROPERTY LINK_DEPENDS
  ${DESTRUCTION_MODELS}
  ${TRIPOSR_MODELS}
  ${MODEL_MANIFESTS}
  ${MODEL_GENERATED}
  "${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html"
  "${CMAKE_CURRENT_SOURCE_DIR}/web/performance-overlay.js"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/objects/player/opengl/textures.json"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/objects/player/opengl/sprites.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/tree/tree.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/stool/stool.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/couch/couch.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/bed/bed.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/cabinet/cabinet.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/table/table.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/shrub/shrub.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/grass/grass.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/actor-torso/actor-torso.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/actor-head/actor-head.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/actor-leg/actor-leg.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/actor-boot/actor-boot.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/actor-arm/actor-arm.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/actor-forearm/actor-forearm.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/actor-hand/actor-hand.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/enemy-head/enemy-head.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/saw-housing/saw-housing.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/saw-blade/saw-blade.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/saw-tip/saw-tip.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/saw-tooth/saw-tooth.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/table-fragment-top/table-fragment-top.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/table-fragment-leg0/table-fragment-leg0.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/table-fragment-leg1/table-fragment-leg1.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/table-fragment-leg2/table-fragment-leg2.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/table-fragment-leg3/table-fragment-leg3.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/couch-fragment-0-0/couch-fragment-0-0.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/couch-fragment-0-1/couch-fragment-0-1.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/couch-fragment-0-2/couch-fragment-0-2.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/couch-fragment-0-3/couch-fragment-0-3.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/couch-fragment-1-0/couch-fragment-1-0.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/couch-fragment-2-0/couch-fragment-2-0.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/couch-fragment-2-1/couch-fragment-2-1.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/couch-fragment-3-0/couch-fragment-3-0.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/couch-fragment-3-1/couch-fragment-3-1.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/couch-fragment-4-0/couch-fragment-4-0.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/models/couch-fragment-4-1/couch-fragment-4-1.glb"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/environment.png"
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/iso/effects.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/wall-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/roof-wood-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/roof-wood-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/masonry-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/masonry-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/wall-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/roof-large-front-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/roof-large-front-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/floor-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/floor-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/bark-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/bark-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/metal-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/metal-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/housing-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/housing-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/cloth-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/cloth-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/grass-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/grass-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/wood-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/wood-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/foliage-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/foliage-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/roof-large-back-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/roof-large-back-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/skin-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/skin-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/couch-back-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/couch-back-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/couch-seat-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/couch-seat-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/couch-arm-side-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/couch-arm-side-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/bed-top-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/bed-top-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/cabinet-front-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/cabinet-front-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/couch-front-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/couch-front-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/couch-arm-top-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/couch-arm-top-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/soil-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/soil-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/plaster-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/plaster-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/ground-mask-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/ground-mask-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/wall-mask-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/wall-mask-normal.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/surface-decals-color.png"
  "${CMAKE_CURRENT_BINARY_DIR}/iso-materials/surface-decals-normal.png"
)
