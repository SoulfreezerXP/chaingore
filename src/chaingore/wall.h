#pragma once

#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <string_view>
#include <vector>

#include "combat.h"
#include "engine/game/entity.h"
#include "engine/game/entity_state.h"
#include "engine/game/trigger_message.h"
#include "trigger_context.h"

namespace engine::game
{
  class AssetManagerInterface;
  struct Material;
}  // namespace engine::game

namespace chaingore
{
  // One section between two openings. The local +Z surface faces outside.
  class Wall final : public engine::game::Entity
  {
  public:
    Wall( engine::game::AssetManagerInterface& assets,
          engine::game::TransformState transform, glm::vec3 size,
          std::string_view outside, std::string_view inside,
          TriggerContexts& contexts, Feedback& feedback, EntityId fade = {},
          glm::vec2 fullSize = {}, glm::vec2 offset = {},
          bool destructible = true );

  private:
    struct Surface
    {
      std::shared_ptr< const engine::game::Model > m_model;
      engine::game::TransformState m_transform;
    };

  protected:
    auto update( double dt, const engine::game::Level& level,
                 const engine::game::EntityState& oldState,
                 engine::game::UpdateState& newState ) -> void override;
    auto onTrigger( const std::vector< engine::game::TriggerMessage >& messages,
                    engine::game::TriggerState newState ) -> void override;
    auto draw( engine::game::DrawInterface& renderer,
               const engine::game::RenderStates& states ) const
        -> void override;

  private:
    Wall( engine::game::AssetManagerInterface& assets,
          const engine::game::EntityState& state, std::string_view outside,
          std::string_view inside, TriggerContexts& contexts,
          Feedback& feedback, EntityId fade, glm::vec2 fullSize,
          glm::vec2 offset );
    auto rebuild( const engine::game::TransformState& transform,
                  const engine::game::GeometryState& geometry ) -> void;

    engine::game::AssetManagerInterface& m_assets;
    TriggerContexts& m_contexts;
    Feedback& m_feedback;
    EntityId m_fade;
    glm::vec2 m_fullSize, m_offset;
    std::shared_ptr< const engine::game::Material > m_outside, m_inside;
    std::vector< Surface > m_surfaces;
    struct Fracture
    {
      glm::vec2 m_point;
      float m_reach{};
    };
    std::vector< Fracture > m_cuts;
    unsigned m_revision{};
  };
}  // namespace chaingore
