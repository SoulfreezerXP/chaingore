#pragma once

#include <algorithm>
#include <cmath>
#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "chaingore/player.h"
#include "engine/game/collidable.h"
#include "engine/game/collidable_model_entity.h"
#include "engine/game/collision_shape.h"
#include "engine/game/entity.h"
#include "engine/game/model.h"
#include "engine/game/trigger.h"
#include "segment_box.h"

namespace chaingore
{
  // Cutaway tests share the live wall shapes. The floor owns the fixed lintel
  // and triggers. Door leaves and posts have independent collision shapes.
  class HouseFloor final : public engine::game::CollidableModelEntity
  {
  public:
    HouseFloor( std::shared_ptr< const engine::game::Model > model,
                engine::game::Entity& shell, engine::game::Entity& roof,
                const Player& player,
                const std::optional< glm::vec3 >& viewOffset,
                const bool& fadeRoofs )
        : CollidableModelEntity{ std::move( model ) },
          m_shell{ shell },
          m_roof{ roof },
          m_player{ player },
          m_viewOffset{ viewOffset },
          m_fadeRoofs{ fadeRoofs }
    {
    }

    // A wall may have several solid sections around an opening.
    auto addWallSection( engine::game::Entity& group, glm::vec3 center,
                         glm::vec3 dimensions,
                         const engine::game::Collidable* panel = nullptr )
        -> void
    {
      auto wall = std::ranges::find( m_walls, &group, &Wall::m_group );
      if ( wall == m_walls.end() )
      {
        m_walls.push_back( Wall{ .m_group = &group, .m_sections = {} } );
        wall = m_walls.end() - 1;
      }
      wall->m_sections.emplace_back( center, dimensions, panel );
    }

    auto onTrigger( const std::vector< engine::game::Trigger >& triggers )
        -> void override
    {
      for ( const auto& trigger : triggers )
      {
        if ( trigger.m_source != &m_player )
          continue;
        if ( trigger.m_type == engine::game::TriggerType::Enter )
          m_playerInside = true;
        else if ( trigger.m_type == engine::game::TriggerType::Exit )
          m_playerInside = false;
        else
          continue;
        setUpdatePolicy( engine::game::UpdatePolicy::Always );
        updateCutaway( 0.0F );
      }
    }

    auto update( double deltaTime ) -> void override
    {
      CollidableModelEntity::update( deltaTime );
      updateCutaway( static_cast< float >( deltaTime ) );
    }

  private:
    class Section
    {
    public:
      Section( glm::vec3 center, glm::vec3 dimensions,
               const engine::game::Collidable* panel )
          : m_center{ center }, m_halfExtents{ dimensions * .5F }, m_panel{ panel }
      {
      }

      // Clip the finite eye-to-chest segment against the house-local box.
      [[nodiscard]] auto blocks( glm::vec3 eye, glm::vec3 chest ) const -> bool
      {
        if ( !m_panel )
          return segmentBoxEntry( eye - m_center, chest - eye, m_halfExtents )
              .has_value();
        // Panels use the house axes. The static lintel keeps its own box.
        for ( const auto& shape : m_panel->collisionShapes() )
          if ( segmentBoxEntry( eye - m_center - shape.m_position, chest - eye,
                                shape.m_dimensions * .5F ) )
            return true;
        return false;
      }

    private:
      glm::vec3 m_center;
      glm::vec3 m_halfExtents;
      const engine::game::Collidable* m_panel;
    };

    struct Wall
    {
      engine::game::Entity* m_group;
      std::vector< Section > m_sections;
      float m_visibilityProgress{ 1.0F };
    };

    auto updateWalls( float seconds ) -> bool
    {
      const auto relative = m_player.position() - position();
      const float c = std::cos( rotation().y ), s = std::sin( rotation().y );
      const auto local = [ c, s ]( glm::vec3 p ) -> glm::vec3
      {
        return { c * p.x - s * p.z, p.y, s * p.x + c * p.z };
      };
      auto chest = local( relative );
      chest.y += .28F * m_player.naturalDimensions().y;
      const auto half = naturalDimensions() * .5F;
      // The roof trigger extends onto the porch. Walls only fade indoors.
      const bool indoors = m_playerInside && m_viewOffset &&
                           std::abs( chest.x ) < half.x &&
                           std::abs( chest.z ) < half.z;
      const auto eye = indoors ? local( relative + *m_viewOffset ) : chest;
      bool restored = true;
      for ( auto& wall : m_walls )
      {
        const bool blocked =
            indoors &&
            std::ranges::any_of( wall.m_sections,
                                 [ & ]( const Section& section ) -> bool
                                 {
                                   return section.blocks( eye, chest );
                                 } );
        constexpr float duration = .15F;
        wall.m_visibilityProgress =
            m_viewOffset
                ? std::clamp( wall.m_visibilityProgress +
                                  ( blocked ? -seconds : seconds ) / duration,
                              0.0F, 1.0F )
                : 1.0F;
        wall.m_group->setOpacity(
            glm::smoothstep( 0.0F, 1.0F, wall.m_visibilityProgress ) );
        restored = restored && wall.m_visibilityProgress == 1.0F;
      }
      return restored;
    }

    auto updateCutaway( float seconds ) -> void
    {
      // The orthographic camera keeps the original instant cutaway.
      const bool iso = !m_viewOffset;
      m_shell.setVisible( !iso || !m_playerInside );
      // Instant mode skips render interpolation on both entry and exit.
      const bool fade = !iso && m_fadeRoofs;
      m_roof.setVisible( fade || !m_playerInside );
      constexpr float duration = 0.15F;
      if ( !fade )
        m_roofVisibilityProgress = m_playerInside ? 0.0F : 1.0F;
      else
        m_roofVisibilityProgress =
            std::clamp( m_roofVisibilityProgress +
                            ( m_playerInside ? -seconds : seconds ) / duration,
                        0.0F, 1.0F );
      m_roof.setOpacity( glm::smoothstep( 0.0F, 1.0F, m_roofVisibilityProgress ) );
      const bool wallsRestored = updateWalls( seconds );
      if ( !m_playerInside && m_roofVisibilityProgress == 1.0F && wallsRestored )
        setUpdatePolicy( engine::game::UpdatePolicy::Never );
    }

    std::vector< Wall > m_walls;
    engine::game::Entity& m_shell;
    engine::game::Entity& m_roof;
    const Player& m_player;
    const std::optional< glm::vec3 >& m_viewOffset;
    const bool& m_fadeRoofs;
    bool m_playerInside{};
    float m_roofVisibilityProgress{ 1.0F };
  };
}  // namespace chaingore
