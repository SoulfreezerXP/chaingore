#pragma once

#include "engine/entity.h"

namespace engine
{
  struct Model;
  class Renderer;

  class ModelEntity : public Entity
  {
  public:
    explicit ModelEntity( const Model& model );

    auto update( double deltaTime ) -> void override;
    auto draw( Renderer& renderer ) const -> void override;

  private:
    const Model* m_model;
  };
}  // namespace engine
