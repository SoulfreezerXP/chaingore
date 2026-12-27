#include "falling_tree.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <glm/ext/matrix_float3x3.hpp>
#include <glm/ext/vector_float3.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/euler_angles.hpp>
#include <memory>
#include <numbers>
#include <random>
#include <utility>

#include "breakable.h"
#include "chaingore/debris.h"
#include "chaingore/destructible.h"
#include "engine/game/level.h"
#include "engine/game/material.h"
#include "engine/game/model.h"

namespace chaingore
{
  FallingTree::FallingTree(
      std::shared_ptr< const engine::game::Model > tree,
      std::shared_ptr< const engine::game::Model > log,
      std::shared_ptr< const engine::game::Model > bough,
      std::shared_ptr< const engine::game::Material > bark, glm::vec3 root,
      float yaw, glm::vec3 trunk, Debris::Shards shards )
      : Breakable{ std::move( tree ), FragmentKind::Wood, std::move( shards ) },
        m_log{ std::move( log ) },
        m_bough{ std::move( bough ) },
        m_bark{ std::move( bark ) },
        m_random{ static_cast< std::minstd_rand::result_type >( id() ) },
        m_root{ root },
        m_yaw{ yaw }
  {
    setMaterialOverride( m_bark );
    const auto center = model().localCenter();
    setPosition( root + glm::mat3{ glm::eulerAngleY( yaw ) } * center );
    setRotation( { 0, yaw, 0 } );
    setCollisionShapes(
        { { .m_position = glm::vec3{ 0, trunk.y * .5F, 0 } - center,
            .m_dimensions = trunk } } );
  }

  auto FallingTree::cut( Contact hit, glm::vec3 attacker, std::uint64_t,
                         Debris& debris ) -> void
  {
    const auto direction = m_root - attacker;
    std::uniform_real_distribution< float > spread{ -1.F, 1.F };
    // Adjacent entity IDs give nearly identical first samples.
    m_random.discard( 1 );
    m_fallDuration = .46F + spread( m_random ) * .05F;
    m_fallYaw =
        std::atan2( direction.x, direction.z ) + spread( m_random ) * .31F;
    const auto notch =
        position() + glm::mat3{ glm::eulerAngleY( m_yaw ) } * hit.m_localPoint;
    sever();
    debris.burst( FragmentKind::Wood, notch, { .42F, .5F, .42F }, m_yaw, notch,
                  shards() );
  }

  namespace
  {
    constexpr float splitPitch = .84F;
    constexpr float gravity = 9.81F;
  }  // namespace

  auto FallingTree::advanceBreaks( engine::game::Level& level,
                                   Destruction& destruction, float dt ) -> bool
  {
    if ( !isVisible() )
      return advancePieces( destruction, dt );

    m_time += dt;
    const float t = std::min( 1.F, m_time / m_fallDuration );
    const float pitch = t * ( .30F + .70F * t ) * splitPitch;
    const auto basis = glm::eulerAngleYXZ( m_fallYaw, pitch, 0.F ) *
                       glm::eulerAngleY( m_yaw - m_fallYaw );
    glm::vec3 angles{};
    glm::extractEulerAngleYXZ( basis, angles.y, angles.x, angles.z );
    setRotation( angles );
    setPosition( m_root + glm::mat3{ basis } * model().localCenter() );
    if ( t >= 1.F )
    {
      splitTrunk( level, destruction.debris() );
      setVisible( false );
    }
    return true;
  }

  auto FallingTree::splitTrunk( engine::game::Level& level, Debris& debris )
      -> void
  {
    // All sections start along the tilted trunk. Their models run along +Z.
    const glm::vec3 forward{ std::sin( m_fallYaw ), 0, std::cos( m_fallYaw ) };
    const glm::vec3 side{ forward.z, 0, -forward.x };
    const auto axis = forward * std::sin( splitPitch ) +
                      glm::vec3{ 0, std::cos( splitPitch ), 0 };
    std::uniform_real_distribution< float > vary{ 0.F, 1.F };
    const float trunkLength = naturalDimensions().y * .61F;
    float distance = 0.F;
    float sign = vary( m_random ) < .5F ? -1.F : 1.F;
    for ( auto& slot : m_airborne )
    {
      const auto remaining = trunkLength - distance;
      if ( distance > m_log->naturalDimensions().z && remaining < .45F )
        break;
      const bool shortPiece =
          distance > 0 && ( remaining < m_log->naturalDimensions().z ||
                            vary( m_random ) < .37F );
      auto piece = std::make_unique< Breakable >(
          shortPiece ? m_bough : m_log, FragmentKind::Wood, shards() );
      piece->setMaterialOverride( m_bark );
      const auto size = piece->naturalDimensions();
      const float along = distance + size.z * .5F;
      const auto center = m_root + axis * along;
      const float pitch = splitPitch - std::numbers::pi_v< float > * .5F;
      piece->setPosition( center );
      piece->setRotation( { pitch, m_fallYaw, 0 } );
      const float lift = 1.F + vary( m_random ) * .85F - along * .46F;
      piece->setVelocity( forward * ( 1.15F + along * .48F ) +
                          side * sign * ( 1.05F + vary( m_random ) * 1.75F ) +
                          glm::vec3{ 0, lift, 0 } );
      piece->setAcceleration( { 0, -gravity, 0 } );
      // Distribute the tumble across the actual flight time. Each piece
      // approaches a horizontal rest pose instead of snapping flat on impact.
      const float height = center.y - m_root.y - size.y * .5F;
      const float flight =
          ( lift + std::sqrt( lift * lift + 2.F * gravity * height ) ) /
          gravity;
      piece->setAngularVelocity(
          { -pitch / flight, sign * ( .48F + vary( m_random ) * 1.3F ) / flight,
            0 } );
      slot = piece.get();
      level.add( std::move( piece ) );
      distance += size.z;
      sign = -sign;
    }
    const auto split = m_root + axis * ( distance * .56F );
    debris.burst( FragmentKind::Wood, split, { .54F, 1.1F, 1.4F }, m_fallYaw,
                  split, shards() );
  }

  auto FallingTree::advancePieces( Destruction& destruction, float dt ) -> bool
  {
    bool airborne = false;
    for ( auto& piece : m_airborne )
    {
      if ( !piece )
        continue;
      const auto velocity = piece->velocity();
      const auto acceleration = piece->acceleration();
      auto position =
          piece->position() + velocity * dt + acceleration * ( .5F * dt * dt );
      auto rotation = piece->rotation() + piece->angularVelocity() * dt;
      const auto size = piece->naturalDimensions();
      const float floor = m_root.y + size.y * .5F;
      if ( position.y > floor )
      {
        piece->setVelocity( velocity + acceleration * dt );
        piece->setPosition( position );
        piece->setRotation( rotation );
        airborne = true;
        continue;
      }

      position.y = floor;
      piece->setPosition( position );
      piece->setRotation( { 0, rotation.y, 0 } );
      piece->setVelocity( {} );
      piece->setAngularVelocity( {} );
      piece->setAcceleration( {} );
      // Only resting wood participates in the ground-level cutting assist.
      destruction.add( *piece );
      destruction.debris().scatter( shards(), 6, position, size, rotation.y,
                                    position );
      piece = nullptr;
    }
    return airborne;
  }
}  // namespace chaingore
