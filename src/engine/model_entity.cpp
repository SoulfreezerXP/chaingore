#include "engine/model_entity.h"

#include <memory>
#include <utility>

#include "engine/renderer.h"

namespace engine
{
  ModelEntity::ModelEntity( const Model& model ) : m_model{ &model }
  {
  }

  auto ModelEntity::setMaterialOverride(
      std::shared_ptr< const Material > material ) -> void
  {
    m_materialOverride = std::move( material );
  }

  auto ModelEntity::update( double ) -> void
  {
    // TODO: Decide per-instance animation playback and pose state ownership.
    // Shared Model data stays immutable; renderer handles visual presentation.
  }

  auto ModelEntity::draw( Renderer& renderer ) const -> void
  {
    // TODO: Extend submission with stable instance identity and pose information
    // so the renderer can interpolate and instance compatible models.
    renderer.pushModel( *m_model, position(), rotation(), dimensions(),
                        m_materialOverride.get() );
  }
}  // namespace engine
