#include "melee.h"

#include <algorithm>
#include <optional>
#include <stdexcept>

#include "engine/game/animation.h"
#include "engine/game/collision_mesh.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"

namespace chaingore
{
  MeleeSwing::MeleeSwing( const engine::game::Model& model,
                          const engine::game::ModelEntity& actor,
                          MeleeAttack attack )
      : m_source{ attack.m_weapon ? *attack.m_weapon : actor },
        m_attack{ attack },
        m_collisionShapeIndex{
            m_source.collisionIndex( attack.m_collisionShapeName ) }
  {
    const auto& clips = model.data().m_animations;
    const auto clip = std::ranges::find( clips, attack.m_clip,
                                         &engine::game::Animation::m_name );
    if ( clip == clips.end() || !( clip->m_duration > 0.F ) ||
         !( attack.m_open >= 0.F && attack.m_open < attack.m_close &&
            attack.m_close <= 1.F ) ||
         attack.m_damage <= 0 )
      throw std::invalid_argument( "Invalid melee clip or hit window" );
    m_duration = clip->m_duration;
  }

  auto MeleeSwing::stepSize( float dt ) const -> float
  {
    // At 50 Hz the tip can travel farther than a torso in one tick. Sample
    // the actual animation arc, and stop on the contacting pose on a block.
    if ( !m_spent && m_elapsed + dt >= m_attack.m_open * m_duration &&
         m_elapsed < m_attack.m_close * m_duration )
      return std::min( dt, .005F );
    return dt;
  }

  auto MeleeSwing::sample( const engine::game::ModelEntity& target,
                           const engine::game::ModelEntity* guard, float dt )
      -> std::optional< engine::game::MeshContact >
  {
    m_elapsed += dt;
    if ( m_spent || m_elapsed < m_attack.m_open * m_duration ||
         m_elapsed > m_attack.m_close * m_duration )
      return std::nullopt;

    const auto box = m_source.collisionBox( m_collisionShapeIndex );
    auto hit = guard ? guard->contactWith( box ) : std::nullopt;
    if ( !hit )
      hit = target.contactWith( box );
    m_spent = hit.has_value();
    return hit;
  }
}  // namespace chaingore
