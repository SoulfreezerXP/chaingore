#include "breakable.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>
#include <utility>

#include "chaingore/debris.h"
#include "chaingore/destructible.h"
#include "engine/game/collidable_model_entity.h"
#include "engine/game/collision_shape.h"
#include "engine/game/entity.h"
#include "segment_box.h"

namespace chaingore
{
  namespace
  {
    auto yawed( glm::vec3 v, float yaw ) -> glm::vec3
    {
      const auto c = std::cos( yaw ), s = std::sin( yaw );
      return { c * v.x + s * v.z, v.y, c * v.z - s * v.x };
    }
  }  // namespace

  Breakable::Breakable( std::shared_ptr< const engine::game::Model > model,
                        FragmentKind kind, Debris::Shards shards )
      : CollidableModelEntity{ std::move( model ) },
        m_kind{ kind },
        m_shards{ std::move( shards ) }
  {
    setUpdatePolicy( engine::game::UpdatePolicy::Never );
  }

  auto Breakable::trace( glm::vec3 base, glm::vec3 tip, float radius ) const
      -> std::optional< Contact >
  {
    if ( m_severed )
      return std::nullopt;
    auto hit = traceScenery( *this, base, tip, radius, lowPropReach );
    if ( hit )
    {
      if ( m_kind == FragmentKind::Leaves )
        hit->m_impact = Impact::Soft;
      else if ( m_kind == FragmentKind::Glass )
        hit->m_impact = Impact::Glass;
    }
    return hit;
  }

  auto traceScenery( const engine::game::CollidableModelEntity& body,
                     glm::vec3 base, glm::vec3 tip, float radius,
                     float minimumTop )
      -> std::optional< Destructible::Contact >
  {
    using Contact = Destructible::Contact;
    const auto origin = yawed( base - body.position(), -body.rotation().y );
    const auto delta = yawed( tip - base, -body.rotation().y );
    std::optional< Contact > result;
    const auto test = [ & ]( const engine::game::CollisionShape& shape ) -> void
    {
      // Carry the cut down through low furniture and felled logs. Only
      // expand upwards, never sideways through a gap or down from a lintel.
      const float top =
          body.position().y + shape.m_position.y + shape.m_dimensions.y * .5F;
      const float lift = std::max( 0.F, minimumTop - top );
      const auto center = shape.m_position + glm::vec3{ 0, lift * .5F, 0 };
      auto half = shape.m_dimensions * .5F;
      half.y += lift * .5F;
      const auto enter =
          segmentBoxEntry( yawed( origin - center, -shape.m_rotation.y ),
                           yawed( delta, -shape.m_rotation.y ), half + radius );
      if ( enter && ( !result || *enter < result->m_fraction ) )
      {
        auto point = origin + delta * ( *enter );
        point.y = std::min( point.y, top - body.position().y );
        result = Contact{ .m_fraction = *enter, .m_localPoint = point };
      }
    };
    if ( body.collisionShapes().empty() )
      test( { .m_dimensions = body.naturalDimensions() } );
    else
      for ( const auto& shape : body.collisionShapes() ) test( shape );
    return result;
  }

  auto Breakable::sever() -> void
  {
    m_severed = true;
    if ( !collisionShapes().empty() )
      setCollisionShapes( {} );
  }

  auto Breakable::shatter( glm::vec3 point, Debris& debris ) -> bool
  {
    if ( m_severed )
      return false;
    sever();
    setVisible( false );
    debris.burst( m_kind, position(), naturalDimensions(), rotation().y, point,
                  m_shards );
    return true;
  }

  auto Breakable::cut( Contact hit, glm::vec3, std::uint64_t, Debris& debris )
      -> void
  {
    shatter( position() + yawed( hit.m_localPoint, rotation().y ), debris );
  }
}  // namespace chaingore
