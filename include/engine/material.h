#pragma once

#include <cstdint>
#include <glm/ext/vector_float4.hpp>
#include <string>
#include <vector>

#include "engine/material_layer.h"

namespace engine
{
  enum class AlphaMode : std::uint8_t
  {
    Opaque,
    Mask,
    Blend
  };

  struct Material
  {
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

    std::vector< MaterialLayer > m_layers;

    AlphaMode m_alphaMode{ AlphaMode::Opaque };
    float m_alphaCutoff{ 0.5F };

    float m_specularStrength{ 0.1F };
    float m_roughness{ 0.5F };
    // NOLINTEND(misc-non-private-member-variables-in-classes)

  private:
    std::string m_id;
  };
}  // namespace engine
