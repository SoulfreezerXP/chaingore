#pragma once

#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <string_view>

#include "engine/game/material.h"
#include "engine/game/mesh.h"
#include "engine/game/model_shape.h"
#include "engine/game/texture.h"

namespace engine::game
{
  struct Model;

  // Borrowed from EngineToolsInterface. Loads reuse live assets by type and ID.
  class AssetManagerInterface
  {
  public:
    [[nodiscard]] virtual auto loadModel( std::string_view id )
        -> std::shared_ptr< const Model > = 0;
    [[nodiscard]] virtual auto loadMaterial( std::string_view id )
        -> std::shared_ptr< const Material > = 0;
    [[nodiscard]] virtual auto loadTexture( std::string_view id )
        -> std::shared_ptr< const Texture > = 0;

    // Creation rejects live IDs and IDs reserved by files, regardless of load order.
    [[nodiscard]] virtual auto createModel(
        std::string_view id, ModelShape shape, glm::vec3 dimensions,
        std::shared_ptr< const Material > material,
        glm::vec3 surfaceUvExtents = glm::vec3{ 1.0F },
        glm::vec3 maskUvExtents = glm::vec3{ 1.0F },
        BoxUvRegion region = {} )
        -> std::shared_ptr< const Model > = 0;
    [[nodiscard]] virtual auto createMaterial( std::string_view id,
                                               Material::Data data )
        -> std::shared_ptr< const Material > = 0;
    [[nodiscard]] virtual auto createTexture( std::string_view id,
                                              Texture::Data data )
        -> std::shared_ptr< const Texture > = 0;

  protected:
    virtual ~AssetManagerInterface() = default;
  };
}  // namespace engine::game
