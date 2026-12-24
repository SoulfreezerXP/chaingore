#include "engine/game/collidable_model_entity.h"

#include <cmath>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#include "engine/game/collision_shape.h"
#include "engine/game/model_entity.h"

namespace engine::game
{
  CollidableModelEntity::CollidableModelEntity( std::shared_ptr< const Model > model )
      : ModelEntity{ std::move( model ) }
  {
  }

  auto CollidableModelEntity::collisionShapes() const -> const std::vector< CollisionShape >&
  {
    return m_collisionShapes;
  }

  auto CollidableModelEntity::setCollisionShapes( std::vector< CollisionShape > shapes ) -> void
  {
    for ( const auto& shape : shapes )
      for ( int axis = 0; axis < 3; ++axis )
        if ( !std::isfinite( shape.m_position[ axis ] ) ||
             !std::isfinite( shape.m_rotation[ axis ] ) ||
             !std::isfinite( shape.m_dimensions[ axis ] ) ||
             shape.m_dimensions[ axis ] <= 0.0F )
          throw std::invalid_argument( "Collision shapes require finite positive dimensions" );

    m_collisionShapes = std::move( shapes );
    updateCollisionState();
  }
}  // namespace engine::game
