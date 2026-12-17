#pragma once
#include <string>
#include <vector>

#include "engine/Mesh3D.h"
#include "engine/Model3D.h"
#include "engine/TextureStore.h"
namespace engine
{
// Import metadata is discarded before publishing the engine resource.
struct ImportedPrimitive
{
  Mesh3D geometry;
  std::string binding;
  Material material;
};
[[nodiscard]] auto loadGLB( const char* path, TextureStore& store )
    -> std::vector<ImportedPrimitive>;
}  // namespace engine
