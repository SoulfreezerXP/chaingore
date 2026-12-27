#include "engine/game/material.h"

#include <memory>
#include <utility>

#include "engine/game/asset_id.h"
#include "engine/game/texture.h"

namespace engine::game
{
  Material::Material( AssetId id, Data data )
      : m_id{ id }, m_data{ std::move( data ) }
  {
  }

  Material::Layer::Layer( std::shared_ptr< const Texture > color,
                          std::shared_ptr< const Texture > normal,
                          std::shared_ptr< const Texture > mask,
                          TextureWrap surfaceWrap, TextureWrap blendMaskWrap,
                          float normalScale, float blendWeight )
      : m_surfaceWrap{ surfaceWrap },
        m_normalScale{ normalScale },
        m_blendMaskWrap{ blendMaskWrap },
        m_blendWeight{ blendWeight },
        m_colorTexture{ std::move( color ) },
        m_normalTexture{ std::move( normal ) },
        m_blendMaskTexture{ std::move( mask ) }
  {
  }

  auto Material::Layer::colorTextureId() const -> AssetId
  {
    return m_colorTexture ? m_colorTexture->id() : AssetId::None;
  }

  auto Material::Layer::normalTextureId() const -> AssetId
  {
    return m_normalTexture ? m_normalTexture->id() : AssetId::None;
  }

  auto Material::Layer::blendMaskTextureId() const -> AssetId
  {
    return m_blendMaskTexture ? m_blendMaskTexture->id() : AssetId::None;
  }

  auto Material::id() const -> AssetId
  {
    return m_id;
  }

  auto Material::data() const -> const Data&
  {
    return m_data;
  }
}  // namespace engine::game
