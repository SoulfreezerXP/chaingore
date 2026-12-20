#include "engine/renderer.h"

#include <glm/ext/vector_float3.hpp>

namespace engine
{
  auto Renderer::pushBox( glm::vec3, glm::vec3, glm::vec3, glm::vec3 )
      -> void
  {
  }

  auto Renderer::pushLight( const Light& ) -> void
  {
  }

  auto Renderer::pushParticles( const ParticleBatch& ) -> void
  {
  }

  auto Renderer::pushDecal( const Decal& ) -> void
  {
  }

  auto Renderer::pushModel( const Model3D&, glm::vec3, glm::vec3,
                            glm::vec3 ) -> void
  {
  }
}  // namespace engine
