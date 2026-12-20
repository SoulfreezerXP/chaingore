#pragma once

#include <glm/ext/vector_float2.hpp>

namespace engine
{
  enum class TextureProjection
  {
    UV,
    LocalTriplanar
  };

  struct TextureMapping
  {
    TextureProjection m_projection{ TextureProjection::UV };
    glm::vec2 m_frequency{ 1.0F };
  };
}  // namespace engine
