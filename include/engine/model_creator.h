#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <string>

#include "engine/model.h"

namespace engine
{
  struct Material;

  enum class ModelShape : std::uint8_t
  {
    Box
  };

  class ModelCreator
  {
  public:
    // Dimensions are full extents in metres, centered at the model origin.
    [[nodiscard]] static auto create(
        std::string id, ModelShape shape, glm::vec3 dimensions,
        std::shared_ptr< const Material > material ) -> Model;
  };
}  // namespace engine
