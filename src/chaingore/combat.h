#pragma once
#include <cstddef>
#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <span>
#include <stdexcept>
#include <vector>

#include "engine/game/entity_state.h"
#include "engine/game/trigger_message.h"
#include "trigger_context.h"

namespace engine::game
{
  struct Model;
}

namespace chaingore
{
  // Presentation events have no effect on simulation or contact delivery.
  enum class Effect : std::uint8_t
  {
    Ravens,
    PickUp,
    Swing,
    Impact,
    GroundImpact,
    Block,
    Wound,
    Flesh,
    Kill,
    Wood,
    Splinter,
    Metal,
    Leaves,
    Crash,
    Glass,
    Rewarded,
    Recover,
    Count
  };
  struct Cue
  {
    Effect m_effect;
    glm::vec3 m_position{};
    unsigned m_amount{};
    // The actor performing the action, or the victim for hit and kill sounds.
    EntityId m_actor{};
  };
  using Feedback = std::vector< Cue >;

  [[nodiscard]] auto standing( const engine::game::Model& model, glm::vec3 feet,
                               std::uint32_t clip, float mass )
      -> engine::game::EntityState;

  // Actors in combat and the saw each require an active animation.
  [[nodiscard]] inline auto playback( auto& state ) -> auto&
  {
    if ( !state.m_animation )
      throw std::logic_error( "Missing combat animation" );
    return *state.m_animation;
  }

  class Strike
  {
  public:
    auto finish( TriggerContexts& registry ) -> void;
    // The same context stays on every active shape for the entire hit window.
    auto update( TriggerContexts& registry, engine::game::UpdateState& newState,
                 std::span< const engine::game::CollisionShapeId > shapes,
                 bool active, const Attack& attack ) -> void;

  private:
    TriggerContextId m_id{};
  };

  [[nodiscard]] inline auto sourceHas(
      const engine::game::TriggerMessage& contact,
      engine::game::CollisionShapeAttribute attribute ) -> bool
  {
    return contact.m_sourceAttributes.at(
        static_cast< std::size_t >( attribute ) );
  }

  // Returns an attack only once per recipient, even across several ticks.
  [[nodiscard]] auto receiveAttack( TriggerContexts& registry,
                                    const engine::game::TriggerMessage& contact,
                                    const engine::game::TriggerState& body )
      -> const Attack*;
}  // namespace chaingore
