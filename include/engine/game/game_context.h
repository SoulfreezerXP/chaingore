#pragma once

#include <cstdint>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <string_view>

namespace engine::game
{
  struct Material;
  struct Model;
  enum class ModelShape : std::uint8_t;

  // Services offered by the engine to game implementations.
  class GameContext
  {
  public:
    virtual ~GameContext() = default;

    [[nodiscard]] virtual auto viewportDimensions() const -> glm::vec2 = 0;
    virtual auto loadMaterial( std::string_view id )
        -> std::shared_ptr< const Material > = 0;
    virtual auto loadModel( std::string_view id )
        -> std::shared_ptr< const Model > = 0;
    virtual auto createModel( std::string_view id, ModelShape shape,
                              glm::vec3 dimensions,
                              std::shared_ptr< const Material > material )
        -> std::shared_ptr< const Model > = 0;
    virtual auto terminate() -> void = 0;
  };
}  // namespace engine::game
