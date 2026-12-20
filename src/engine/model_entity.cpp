#include "engine/model_entity.h"

#include "engine/renderer.h"

namespace engine
{
  ModelEntity::ModelEntity( const Model3D& model ) : m_model{ &model }
  {
  }

  auto ModelEntity::update( double ) -> void
  {
  }

  auto ModelEntity::draw( Renderer& renderer ) const -> void
  {
    renderer.pushModel( *m_model, position(), rotation(), dimensions() );
  }
}  // namespace engine
