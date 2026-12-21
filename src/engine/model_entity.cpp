#include "engine/model_entity.h"

#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#include "engine/collision_shape.h"

#include "engine/model.h"
#include "engine/renderer.h"
#include "engine/spatial_bounds.h"

namespace engine
{
  ModelEntity::ModelEntity( std::shared_ptr< const Model > model )
      : m_model{ std::move( model ) }
  {
    if ( !m_model )
      throw std::invalid_argument( "Model entity requires a model" );
  }

  auto ModelEntity::visualBounds() const -> SpatialBounds
  {
    return worldBounds( m_model->visualBounds() );
  }

  auto ModelEntity::collisionShapes() const
      -> const std::vector< CollisionShape >&
  {
    return m_model->m_collisionShapes;
  }

  auto ModelEntity::setMaterialOverride(
      std::shared_ptr< const Material > material ) -> void
  {
    m_materialOverride = std::move( material );
  }

  auto ModelEntity::update( double ) -> void
  {
    // TODO: Advance clip time, sample keyframes and blend clip transitions at
    // fixed ticks. Keep previous/current local bone poses for presentation;
    // shared Model data stays immutable.
  }

  auto ModelEntity::draw( Renderer& renderer ) const -> void
  {
    // TODO: Submit both tick transforms/poses; the renderer interpolates them
    // for display.
    renderer.pushModel( *m_model, position(), rotation(), dimensions(),
                        m_materialOverride.get() );
  }
}  // namespace engine
