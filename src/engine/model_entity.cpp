#include "engine/model_entity.h"

#include <glm/common.hpp>
#include <memory>
#include <stdexcept>
#include <utility>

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

    // Compute once per instance, never scan meshes during spatial queries.
    // TODO: Extend imported bounds to cover skeletal animation.
    bool first = true;
    for ( const auto& part : m_model->m_parts )
      for ( const auto& vertex : part.mesh().m_vertices )
      {
        if ( first )
        {
          m_localBounds = { .m_minimum = vertex.m_position,
                            .m_maximum = vertex.m_position };
          first = false;
        }
        else
        {
          m_localBounds.m_minimum =
              glm::min( m_localBounds.m_minimum, vertex.m_position );
          m_localBounds.m_maximum =
              glm::max( m_localBounds.m_maximum, vertex.m_position );
        }
      }
  }

  auto ModelEntity::visualBounds() const -> SpatialBounds
  {
    return worldBounds( m_localBounds );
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
