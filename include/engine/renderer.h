#pragma once

#include <glm/ext/vector_float3.hpp>

namespace engine
{
  class Light;
  class ParticleBatch;
  class Decal;
  class Model3D;

  class Renderer
  {
  public:
    auto pushBox( glm::vec3 position, glm::vec3 rotation,
                  glm::vec3 dimensions, glm::vec3 color ) -> void;
    auto pushLight( const Light& light ) -> void;
    auto pushParticles( const ParticleBatch& particleBatch ) -> void;
    auto pushDecal( const Decal& decal ) -> void;
    auto pushModel( const Model3D& model, glm::vec3 position,
                    glm::vec3 rotation, glm::vec3 dimensions ) -> void;
  };
}  // namespace engine
