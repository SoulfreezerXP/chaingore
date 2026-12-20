#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>

#include "engine/model.h"

namespace engine
{
  class ModelExtender
  {
  public:
    // Count includes the original segment. Step is the translation between
    // adjacent segments of a repeatable, non-animated model.
    static auto extend( const Model& model, glm::vec3 step,
                        std::uint32_t count ) -> Model;

    // Future extension: follow a path with direction changes
    // to construct continuous structures from repeatable models.
  };
}  // namespace engine
