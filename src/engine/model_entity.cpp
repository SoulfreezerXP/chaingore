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
  }

  auto ModelEntity::draw( Renderer& renderer ) const -> void
  {
    renderer.pushModel( *m_model, position(), rotation(), dimensions(),
                        m_materialOverride.get() );
  }
}  // namespace engine
