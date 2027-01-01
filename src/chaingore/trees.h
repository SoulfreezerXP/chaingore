#pragma once

#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <vector>

#include "combat.h"
#include "trigger_context.h"

namespace engine::game
{
  class AssetManagerInterface;
  class Level;
  struct Material;
  struct Model;
}  // namespace engine::game

namespace chaingore
{
  // Trees request a split during their update. Only the level owner can
  // add the resulting entities, between ticks.
  class Trees
  {
  public:
    Trees( engine::game::AssetManagerInterface& assets,
           TriggerContexts& contexts, Feedback& feedback );
    auto plant( engine::game::Level& level,
                const std::shared_ptr< const engine::game::Model >& model,
                glm::vec3 base, float yaw,
                const std::shared_ptr< const engine::game::Material >& bark,
                int health = 40 ) -> EntityId;
    auto addFallenWood( engine::game::Level& level ) -> void;

  private:
    class Tree;
    TriggerContexts& m_contexts;
    Feedback& m_feedback;
    std::shared_ptr< const engine::game::Model > m_log, m_bough;
    std::vector< EntityId > m_felled;
  };
}  // namespace chaingore
