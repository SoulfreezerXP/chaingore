#pragma once

#include <cstdint>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float4.hpp>
#include <memory>
#include <string>
#include <vector>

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
      std::shared_ptr< const Texture > m_colorTexture;
      std::shared_ptr< const Texture > m_normalTexture;

      // Both surface textures sample mesh UVs * surface UV scale.
      glm::vec2 m_surfaceUvScale{ 1.0F };
      TextureWrap m_surfaceWrap{ TextureWrap::ClampToEdge };
      float m_normalScale{ 1.0F };

      // Sample the optional mask linearly at mesh UVs * blend mask UV scale.
      // Red channel: 0 = no contribution, 1 = full contribution.
      // A null mask has a value of 1 everywhere.
      std::shared_ptr< const Texture > m_blendMaskTexture;
      glm::vec2 m_blendMaskUvScale{ 1.0F };
      TextureWrap m_blendMaskWrap{ TextureWrap::ClampToEdge };

      // Global blend factor in [0, 1]. Effective blend = mask value * blend weight.
      // Blend the accumulated lower layers toward this layer using that factor.
      float m_blendWeight{ 1.0F };
    };

    explicit Material( std::string id );
    Material( std::string id, const Material& source );
    [[nodiscard]] auto id() const -> const std::string&;

    Material( const Material& ) = default;
    Material( Material&& ) noexcept = default;
    auto operator=( const Material& ) -> Material& = delete;
    auto operator=( Material&& ) -> Material& = delete;

    // Public data payload; identity is private and cannot be assigned.
    // NOLINTBEGIN(misc-non-private-member-variables-in-classes)
    glm::vec4 m_color{ 1.0F };

    std::vector< Layer > m_layers;

    AlphaMode m_alphaMode{ AlphaMode::Opaque };
    float m_alphaCutoff{ 0.5F };

    float m_specularStrength{ 0.1F };
    float m_roughness{ 0.5F };
    // NOLINTEND(misc-non-private-member-variables-in-classes)

  private:
    std::string m_id;
  };
}  // namespace engine::game
