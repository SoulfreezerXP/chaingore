#include "breakable.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>
#include <utility>

#include "chaingore/debris.h"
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
                        FragmentKind kind )
      : CollidableModelEntity{ std::move( model ) }, m_kind{ kind }
  {
    setUpdatePolicy( engine::game::UpdatePolicy::Never );
  }

  auto Breakable::trace( glm::vec3 base, glm::vec3 tip, float radius ) const
      -> std::optional< Contact >
  {
    if ( m_severed )
      return std::nullopt;
    const auto origin = yawed( base - position(), -rotation().y );
    const auto delta = yawed( tip - base, -rotation().y );
    std::optional< Contact > result;
    const auto test = [ & ]( const engine::game::CollisionShape& shape ) -> void
    {
      // Carry the cut down through low furniture and felled logs. Only
      // expand upwards, never sideways through a gap or down from a lintel.
      const float top =
          position().y + shape.m_position.y + shape.m_dimensions.y * .5F;
      const float lift = std::max( 0.F, 1.36F - top );
      const auto center = shape.m_position + glm::vec3{ 0, lift * .5F, 0 };
      auto half = shape.m_dimensions * .5F;
      half.y += lift * .5F;
      const auto enter =
          segmentBoxEntry( yawed( origin - center, -shape.m_rotation.y ),
                           yawed( delta, -shape.m_rotation.y ), half + radius );
      if ( enter && ( !result || *enter < result->m_fraction ) )
      {
        auto point = origin + delta * ( *enter );
        point.y = std::min( point.y, top - position().y );
        result = Contact{ .m_fraction = *enter,
                          .m_localPoint = point,
                          .m_soft = m_kind == FragmentKind::Leaves };
      }
    };
    if ( collisionShapes().empty() )
      test( { .m_dimensions = naturalDimensions() } );
    else
      for ( const auto& shape : collisionShapes() ) test( shape );
    return result;
  }

  auto Breakable::sever() -> void
  {
    m_severed = true;
    if ( !collisionShapes().empty() )
      setCollisionShapes( {} );
  }

  auto Breakable::cut( Contact hit, glm::vec3, std::uint64_t, Debris& debris )
      -> void
  {
    const auto point = position() + yawed( hit.m_localPoint, rotation().y );
    sever();
    setVisible( false );
    debris.burst( m_kind, position(), naturalDimensions(), rotation().y,
                  point );
  }
}  // namespace chaingore
