#include "engine/game/material.h"

#include <string>
#include <utility>

namespace engine::game
{
  Material::Material( std::string id, Data data )
      : m_id{ std::move( id ) }, m_data{ std::move( data ) }
  {
  }

  auto Material::data() const -> const Data&
  {
    return m_data;
  }

  auto Material::id() const -> const std::string&
  {
    return m_id;
  }
}  // namespace engine::game
