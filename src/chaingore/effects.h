#pragma once

#include <memory>
#include <vector>

#include "combat.h"
#include "debris.h"
#include "engine/game/decal_emitter.h"
#include "engine/game/particle_batch.h"
#include "engine/game/particle_emitter.h"
#include "soul_flow.h"
#include "trigger_context.h"

namespace engine::game
{
  class AssetManagerInterface;
}

namespace chaingore
{
  class GameLevel;

  // ChainGore chooses the effect for a cue. The level simulates and draws it.
  class Effects
  {
  public:
    explicit Effects( engine::game::AssetManagerInterface& assets );
    auto update( engine::game::Level& level, const GameLevel& game,
                 EntityId saw, float dt ) -> void;
    auto draw( engine::game::DrawInterface& renderer ) const -> void;

    [[nodiscard]] auto souls() const -> const SoulFlow&
    {
      return m_souls;
    }

  private:
    auto burst( engine::game::Level& level, const Cue& cue ) const -> void;

    Debris m_debris;
    SoulFlow m_souls;
    engine::game::DecalEmitter m_pool, m_splatter;
    engine::game::ParticleEmitter m_drops, m_clots, m_dust, m_sparks, m_glass,
        m_leaves, m_wood, m_glints;
    std::shared_ptr< const engine::game::Texture > m_heart, m_glint;
    float m_time{};
    engine::game::ParticleBatch m_markers;
    std::vector< engine::game::ParticleBatch::Instance > m_icons;
  };
}  // namespace chaingore
