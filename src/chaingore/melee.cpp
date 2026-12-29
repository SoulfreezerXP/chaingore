#include "melee.h"

#include <algorithm>
#include <cstddef>
#include <glm/ext/matrix_float3x3.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/matrix.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/euler_angles.hpp>
#include <optional>
#include <stdexcept>

#include "engine/game/animation.h"
#include "engine/game/bone.h"
#include "engine/game/collidable_model_entity.h"
#include "engine/game/collision_shape.h"
#include "engine/game/model.h"
#include "engine/game/model_entity.h"
#include "segment_box.h"

namespace chaingore
{
  namespace
  {
    auto rotation( glm::vec3 angles ) -> glm::mat3
    {
      return glm::mat3{ glm::eulerAngleYXZ( angles.y, angles.x, angles.z ) };
    }

    auto traceShape( const engine::game::CollidableModelEntity& body,
                     const engine::game::CollisionShape& box, glm::vec3 base,
                     glm::vec3 tip, float radius ) -> std::optional< float >
    {
      auto origin = base - body.position();
      auto delta = tip - base;
      if ( box.m_rotateWithEntity )
      {
        const auto inverse = glm::transpose( rotation( body.rotation() ) );
        origin = inverse * origin;
        delta = inverse * delta;
      }
      origin -= box.m_position;
      if ( box.m_rotation != glm::vec3{} )
      {
        const auto inverse = glm::transpose( rotation( box.m_rotation ) );
        origin = inverse * origin;
        delta = inverse * delta;
      }
      return segmentBoxEntry( origin, delta, box.m_dimensions * .5F + radius );
    }
  }  // namespace

  auto traceBody( const engine::game::CollidableModelEntity& body,
                  glm::vec3 base, glm::vec3 tip, float radius )
      -> std::optional< float >
  {
    std::optional< float > first;
    for ( const auto& box : body.collisionShapes() )
    {
      if ( !box.m_blocking )
        continue;
      const auto entry = traceShape( body, box, base, tip, radius );
      if ( entry && ( !first || *entry < *first ) )
        first = entry;
    }
    return first;
  }

  MeleeSwing::MeleeSwing( const engine::game::Model& model, MeleeAttack attack )
      : m_model{ model }, m_attack{ attack }
  {
    const auto& bones = model.data().m_bones;
    const auto& clips = model.data().m_animations;
    const auto joint =
        std::ranges::find( bones, attack.m_joint, &engine::game::Bone::m_name );
    const auto clip = std::ranges::find( clips, attack.m_clip,
                                         &engine::game::Animation::m_name );
    if ( joint == bones.end() || clip == clips.end() ||
         !( clip->m_duration > 0.F ) ||
         !( attack.m_open >= 0.F && attack.m_open < attack.m_close &&
            attack.m_close <= 1.F ) ||
         !( attack.m_radius > 0.F ) || attack.m_damage <= 0 )
      throw std::invalid_argument( "Invalid melee clip, joint or hit window" );
    m_joint = static_cast< std::size_t >( joint - bones.begin() );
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

  auto MeleeSwing::sample(
      const engine::game::ModelEntity& attacker,
      const engine::game::CollidableModelEntity& target,
      const std::optional< engine::game::CollisionShape >& guard, float dt )
      -> std::optional< glm::vec3 >
  {
    m_elapsed += dt;
    if ( m_spent || m_elapsed < m_attack.m_open * m_duration ||
         m_elapsed > m_attack.m_close * m_duration )
      return std::nullopt;

    // Follow just the joint's ancestry. Both points share the same pose,
    // including the parent's scale and the model's off-centre origin.
    auto base = m_attack.m_base;
    auto tip = m_attack.m_tip;
    const auto pose = attacker.bonePose();
    const auto& bones = m_model.data().m_bones;
    auto i = m_joint;
    for ( ;; )
    {
      const auto& bone = pose[ i ];
      base = bone.m_translation + bone.m_rotation * ( bone.m_scale * base );
      tip = bone.m_translation + bone.m_rotation * ( bone.m_scale * tip );
      if ( bones[ i ].m_parentIndex < 0 )
        break;
      i = static_cast< std::size_t >( bones[ i ].m_parentIndex );
    }
    const auto basis = rotation( attacker.rotation() );
    base = attacker.position() + basis * ( base - m_model.localCenter() );
    tip = attacker.position() + basis * ( tip - m_model.localCenter() );
    auto entry =
        guard ? traceShape( target, *guard, base, tip, m_attack.m_radius )
              : std::nullopt;
    if ( !entry )
      entry = traceBody( target, base, tip, m_attack.m_radius );
    if ( !entry )
      return std::nullopt;
    m_spent = true;
    return base + *entry * ( tip - base );
  }
}  // namespace chaingore
