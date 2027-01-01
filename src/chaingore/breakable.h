#pragma once
#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <vector>

#include "combat.h"
#include "engine/game/entity.h"
#include "engine/game/entity_state.h"
#include "engine/game/model_entity.h"
#include "engine/game/trigger_message.h"
#include "trigger_context.h"

namespace chaingore
{
  class Breakable final : public engine::game::ModelEntity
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
               engine::game::EntityState state, Kind kind,
               TriggerContexts& contexts, Feedback& feedback,
               EntityId fade = {} );

  protected:
    auto update( double dt, const engine::game::Level& level,
                 const engine::game::EntityState& oldState,
                 engine::game::UpdateState& newState ) -> void override;
    auto onTrigger( const std::vector< engine::game::TriggerMessage >& messages,
                    engine::game::TriggerState newState ) -> void override;

  private:
    Kind m_kind;
    EntityId m_fade;
    TriggerContexts& m_contexts;
    Feedback& m_feedback;
    int m_health;
    float m_fall{};
    glm::vec3 m_axis{};
    engine::game::TransformState m_upright;
  };
}  // namespace chaingore
