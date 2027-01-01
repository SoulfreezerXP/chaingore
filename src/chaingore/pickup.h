#pragma once

#include <glm/ext/vector_float3.hpp>
#include <memory>

#include "engine/game/draw_interface.h"
#include "engine/game/entity_state.h"
#include "engine/game/model_entity.h"
#include "engine/game/render_state.h"
#include "trigger_context.h"

namespace chaingore
{
  struct Interaction
  {
    EntityId m_actor{};
    EntityId m_target{};
  };

  [[nodiscard]] auto inReach( const engine::game::Level& level, EntityId actor,
                              EntityId item ) -> bool;

  class Pickup final : public engine::game::ModelEntity
  {
  public:
    Pickup( const std::shared_ptr< const engine::game::Model >& model,
            glm::vec3 position, const Interaction& interaction,
            TriggerContexts& contexts, TriggerContext item );
    [[nodiscard]] auto inReach( const engine::game::Level& level ) const
        -> bool;

  protected:
    auto draw( engine::game::DrawInterface& renderer,
               const engine::game::RenderStates& states ) const
        -> void override;
    auto update( double dt, const engine::game::Level& level,
                 const engine::game::EntityState& oldState,
                 engine::game::UpdateState& newState ) -> void override;

  private:
    const Interaction& m_interaction;
    TriggerContexts& m_contexts;
    TriggerContext m_item;
    engine::game::TransformState m_beacon;
  };
}  // namespace chaingore
