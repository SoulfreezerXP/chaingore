#pragma once

#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <string>

#include "engine/game/model.h"
#include "engine/game/model_shape.h"

namespace engine::game
{
  struct Material;
}

namespace engine::tools
{
  class ModelCreator
  {
  public:
    // Dimensions are full extents in metres, centered at the model origin.
    [[nodiscard]] static auto create(
        std::string id, game::ModelShape shape, glm::vec3 dimensions,
        std::shared_ptr< const game::Material > material ) -> game::Model;
  };
}  // namespace engine::tools
