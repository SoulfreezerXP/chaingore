#pragma once

#include <memory>

namespace engine
{
  class Texture;

  struct MaterialLayer
  {
    std::shared_ptr< const Texture > m_colorTexture;
    std::shared_ptr< const Texture > m_normalTexture;
    std::shared_ptr< const Texture > m_blendMaskTexture;

    float m_normalScale{ 1.0F };
    float m_blendWeight{ 1.0F };
  };
}  // namespace engine
