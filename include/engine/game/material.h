#pragma once

#include <cstdint>
#include <glm/ext/vector_float4.hpp>
#include <memory>
#include <vector>

#include "engine/game/asset_id.h"

namespace engine::game
{
  class Texture;

  enum class AlphaMode : std::uint8_t
  {
    Opaque,
    Mask,
    Blend
  };

  enum class TextureWrap : std::uint8_t
  {
    ClampToEdge,
    Repeat
  };

  struct Material
  {
    struct Layer
    {
      Layer() = default;
      Layer( std::shared_ptr< const Texture > color,
             std::shared_ptr< const Texture > normal,
             std::shared_ptr< const Texture > mask,
             TextureWrap surfaceWrap = TextureWrap::ClampToEdge,
             TextureWrap blendMaskWrap = TextureWrap::ClampToEdge,
             float normalScale = 1.0F, float blendWeight = 1.0F );

      [[nodiscard]] auto colorTextureId() const -> AssetId;
      [[nodiscard]] auto normalTextureId() const -> AssetId;
      [[nodiscard]] auto blendMaskTextureId() const -> AssetId;

      [[nodiscard]] auto surfaceWrap() const -> TextureWrap
      {
        return m_surfaceWrap;
      }
      [[nodiscard]] auto blendMaskWrap() const -> TextureWrap
      {
        return m_blendMaskWrap;
      }
      [[nodiscard]] auto normalScale() const -> float
      {
        return m_normalScale;
      }
      [[nodiscard]] auto blendWeight() const -> float
      {
        return m_blendWeight;
      }

    private:
      // Both surface textures sample the vertex surface UVs.
      TextureWrap m_surfaceWrap{ TextureWrap::ClampToEdge };
      float m_normalScale{ 1.0F };

      // Sample the optional mask linearly at the vertex mask UVs.
      // Red channel: 0 = no contribution, 1 = full contribution.
      // A null mask has a value of 1 everywhere.
      TextureWrap m_blendMaskWrap{ TextureWrap::ClampToEdge };

      // Global blend factor in [0, 1]. Effective blend = mask value * blend weight.
      // Blend the accumulated lower layers toward this layer using that factor.
      float m_blendWeight{ 1.0F };

      std::shared_ptr< const Texture > m_colorTexture;
      std::shared_ptr< const Texture > m_normalTexture;
      std::shared_ptr< const Texture > m_blendMaskTexture;
    };

    struct Data
    {
      glm::vec4 m_color{ 1.0F };
      std::vector< Layer > m_layers;
      AlphaMode m_alphaMode{ AlphaMode::Opaque };
      float m_alphaCutoff{ 0.5F };
      float m_specularStrength{ 0.1F };
      float m_roughness{ 0.5F };
    };

    [[nodiscard]] auto id() const -> AssetId;
    [[nodiscard]] auto data() const -> const Data&;

    // Construction alone does not register an ID. Use the asset manager for
    // renderable assets and AssetId::None for standalone data.
    Material( AssetId id, Data data );
    Material( const Material& ) = delete;
    Material( Material&& ) = delete;
    auto operator=( const Material& ) -> Material& = delete;
    auto operator=( Material&& ) -> Material& = delete;

  private:
    AssetId m_id;
    Data m_data;
  };
}  // namespace engine::game
