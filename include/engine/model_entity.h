#pragma once

#include "engine/entity.h"

namespace engine
{
  class Model3D;
  class Renderer;

  class ModelEntity : public Entity
  {
  public:
    explicit ModelEntity( const Model3D& model );

    auto update( double deltaTime ) -> void override;
    auto draw( Renderer& renderer ) const -> void override;

  private:
    const Model3D* m_model;
  };
}  // namespace engine
