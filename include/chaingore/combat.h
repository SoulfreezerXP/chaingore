#pragma once

#include <algorithm>
#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>

#include "engine/game/entity.h"

namespace chaingore
{
  enum class Attack : std::uint8_t
  {
    Light,
    Heavy
  };

  enum class HitResult : std::uint8_t
  {
    Miss,
    Blocked,
    Wounded
  };

  // Health and a short, decaying displacement. Entity::setPosition resolves
  // contacts with the level, just as it does for ordinary locomotion.
  class Combatant
  {
  public:
    explicit Combatant( int health ) : m_max( health ), m_health( health )
    {
    }
    [[nodiscard]] auto current() const -> int
    {
      return m_health;
    }
    [[nodiscard]] auto alive() const -> bool
    {
      return m_health > 0;
    }
    [[nodiscard]] auto fraction() const -> float
    {
      return static_cast< float >( m_health ) / static_cast< float >( m_max );
    }
    auto hit( int damage, glm::vec3 direction, float displacement ) -> void
    {
      m_health = std::max( 0, m_health - damage );
      direction.y = 0.F;
      const float distance = glm::length( direction );
      if ( distance > .001F )
        m_remaining = direction * ( displacement / distance );
    }
    auto recoil( engine::game::Entity& body, float dt ) -> void
    {
      if ( glm::dot( m_remaining, m_remaining ) < .000001F )
        return;
      const auto step = m_remaining * std::min( 1.F, dt * 14.F );
      body.setPosition( body.position() + step );
      m_remaining -= step;
    }

  private:
    int m_max;
    int m_health;
    glm::vec3 m_remaining{};
  };
}  // namespace chaingore
