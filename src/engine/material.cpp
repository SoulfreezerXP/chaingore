#include "engine/material.h"

#include <string>
#include <utility>

namespace engine
{
  Material::Material( std::string id ) : m_id{ std::move( id ) }
  {
  }

  Material::Material( std::string id, const Material& source )
      : m_id{ std::move( id ) },
        m_color{ source.m_color },
        m_layers{ source.m_layers },
        m_alphaMode{ source.m_alphaMode },
        m_alphaCutoff{ source.m_alphaCutoff },
        m_specularStrength{ source.m_specularStrength },
        m_roughness{ source.m_roughness }
  {
  }

  auto Material::id() const -> const std::string&
  {
    return m_id;
  }
}  // namespace engine
