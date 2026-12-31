#pragma once

#include <glm/ext/vector_float3.hpp>
#include <memory>

#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/model_entity.h"
#include "engine/game_ext/scene_renderer.h"
#include "trigger_context_registry.h"

namespace chaingore
{
  struct Interaction
  {
    EntityId m_actor{};
    EntityId m_target{};
  };

  class Pickup final : public engine::game_ext::ModelEntity
  {
  public:
    Pickup( const std::shared_ptr< const engine::game::Model >& model,
            glm::vec3 position, const Interaction& interaction,
            TriggerContextRegistry& contexts, TriggerContext item );
    [[nodiscard]] auto inReach( const engine::game_ext::Level& level ) const
        -> bool;

  protected:
    auto draw( engine::game_ext::SceneRenderer& renderer,
               const engine::game_ext::RenderStates& states ) const
        -> void override;
    auto update( double dt, const engine::game_ext::Level& level,
                 const engine::game_ext::EntityState& oldState,
                 engine::game_ext::UpdateState& newState ) -> void override;

  private:
    const Interaction& m_interaction;
    TriggerContextRegistry& m_contexts;
    TriggerContext m_item;
    engine::game_ext::TransformState m_beacon;
  };
}  // namespace chaingore
