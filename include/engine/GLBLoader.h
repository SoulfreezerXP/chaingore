#pragma once
#include <vector>
#include "engine/Mesh3D.h"

namespace engine
{
[[nodiscard]] auto loadGLB( const char* path ) -> std::vector<Mesh3D>;
}  // namespace engine
