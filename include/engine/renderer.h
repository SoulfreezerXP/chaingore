#pragma once

#include <glm/ext/vector_float3.hpp>

namespace engine
{
  class Light;
  class ParticleBatch;
  class Decal;
  struct Model;

  class Renderer
  {
  public:
    virtual ~Renderer();

    virtual auto pushBox( glm::vec3 position, glm::vec3 rotation,
                          glm::vec3 dimensions, glm::vec3 color ) -> void = 0;
    virtual auto pushLight( const Light& light ) -> void = 0;
    virtual auto pushParticles( const ParticleBatch& particleBatch ) -> void = 0;
    virtual auto pushDecal( const Decal& decal ) -> void = 0;
    virtual auto pushModel( const Model& model, glm::vec3 position,
                            glm::vec3 rotation,
                            glm::vec3 dimensions ) -> void = 0;
  };
}  // namespace engine
