#include "falling_tree.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <glm/common.hpp>
#include <glm/ext/matrix_float3x3.hpp>
#include <glm/ext/vector_float3.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/euler_angles.hpp>
#include <memory>
#include <numbers>
#include <utility>

#include "breakable.h"
#include "chaingore/debris.h"
#include "chaingore/destructible.h"
#include "engine/game/level.h"
#include "engine/game/model.h"

namespace chaingore
{
  FallingTree::FallingTree( std::shared_ptr< const engine::game::Model > tree,
                            std::shared_ptr< const engine::game::Model > log,
                            glm::vec3 root, float yaw, glm::vec3 trunk )
      : Breakable{ std::move( tree ), FragmentKind::Wood },
        m_log{ std::move( log ) },
        m_root{ root },
        m_yaw{ yaw }
  {
    const auto center = model().localCenter();
    setPosition( root + glm::mat3{ glm::eulerAngleY( yaw ) } * center );
    setRotation( { 0, yaw, 0 } );
    setCollisionShapes(
        { { .m_position = glm::vec3{ 0, trunk.y * .5F, 0 } - center,
            .m_dimensions = trunk } } );
  }

  auto FallingTree::cut( Contact, glm::vec3 attacker, std::uint64_t,
                         Debris& debris ) -> void
  {
    const auto direction = m_root - attacker;
    m_fallYaw = std::atan2( direction.x, direction.z );
    const auto notch = m_root + glm::vec3{ 0, .74F, 0 };
    sever();
    debris.burst( FragmentKind::Wood, notch, { .42F, .5F, .42F }, m_yaw,
                  notch );
  }

  auto FallingTree::advanceBreaks( engine::game::Level& level,
                                   Destruction& destruction, float dt ) -> bool
  {
    m_time += dt;
    const float t = std::min( 1.F, m_time / .81F );
    const float pitch =
        t * ( .22F + .78F * t ) * std::numbers::pi_v< float > * .5F;
    const auto basis = glm::eulerAngleYXZ( m_fallYaw, pitch, 0.F ) *
                       glm::eulerAngleY( m_yaw - m_fallYaw );
    glm::vec3 angles{};
    glm::extractEulerAngleYXZ( basis, angles.y, angles.x, angles.z );
    setRotation( angles );
    setPosition( m_root + glm::mat3{ basis } * model().localCenter() );
    setOpacity( 1.F - glm::smoothstep( .76F, 1.F, t ) );
    if ( t < 1.F )
      return true;

    setVisible( false );
    const glm::vec3 forward{ std::sin( m_fallYaw ), 0, std::cos( m_fallYaw ) };
    const glm::vec3 side{ forward.z, 0, -forward.x };
    const auto size = m_log->naturalDimensions();
    const int count = naturalDimensions().y > 6.F ? 3 : 2;
    for ( int i = 0; i < count; ++i )
    {
      // Fallen wood is walkable. Each length is a separate saw target.
      const float sign = i % 2 == 0 ? 1.F : -1.F;
      auto piece = std::make_unique< Breakable >( m_log, FragmentKind::Wood );
      const auto center =
          m_root +
          forward * ( .75F + static_cast< float >( i ) * ( size.z + .12F ) ) +
          side * ( .14F * sign ) + glm::vec3{ 0, size.y * .5F, 0 };
      piece->setPosition( center );
      piece->setRotation( { 0, m_fallYaw + sign * .17F, 0 } );
      auto& target = *piece;
      level.add( std::move( piece ) );
      destruction.add( target );
      destruction.debris().burst( FragmentKind::Leaves, center, size, m_fallYaw,
                                  center );
    }
    return false;
  }
}  // namespace chaingore
