#pragma once
#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <vector>

#include "combat.h"
#include "engine/game_ext/entity.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/model_entity.h"
#include "engine/game_ext/trigger_message.h"
#include "trigger_context_registry.h"

namespace chaingore
{
  class Breakable final : public engine::game_ext::ModelEntity
  {
  public:
    enum class Kind : std::uint8_t
    {
      Timber,
      Foliage,
      Planks,
      Metal,
      Glass
    };
    Breakable( std::shared_ptr< const engine::game::Model > model,
               engine::game_ext::EntityState state, Kind kind,
               TriggerContextRegistry& contexts, Feedback& feedback,
               EntityId fade = {} );

  protected:
    auto update( double dt, const engine::game_ext::Level& level,
                 const engine::game_ext::EntityState& oldState,
                 engine::game_ext::UpdateState& newState ) -> void override;
    auto onTrigger(
        const std::vector< engine::game_ext::TriggerMessage >& messages,
        engine::game_ext::TriggerState newState ) -> void override;

  private:
    Kind m_kind;
    EntityId m_fade;
    TriggerContextRegistry& m_contexts;
    Feedback& m_feedback;
    int m_health;
    float m_fall{};
    glm::vec3 m_axis{};
    engine::game_ext::TransformState m_upright;
  };
}  // namespace chaingore
