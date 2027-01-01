#include "engine/game/particle_batch.h"

#include <cstdint>
#include <span>

#include "engine/game/draw_interface.h"

namespace engine::game
{
  auto ParticleBatch::setInstances( std::span< const Instance > instances )
      -> void
  {
    m_instances = instances;
  }

  auto ParticleBatch::instances() const -> std::span< const Instance >
  {
    return m_instances;
  }

  ParticleBatch::ParticleBatch()
  {
    static std::uint64_t nextId = 1;
    m_id = nextId++;
  }

  auto ParticleBatch::draw( DrawInterface& renderer ) const -> void
  {
    renderer.pushParticleBatch( *this );
  }
}  // namespace engine::game
