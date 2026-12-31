#pragma once

#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <string_view>
#include <vector>

#include "combat.h"
#include "engine/game_ext/entity.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/trigger_message.h"
#include "trigger_context_registry.h"

namespace engine::game
{
  class AssetManagerInterface;
  struct Material;
}  // namespace engine::game

namespace chaingore
{
  // One section between two openings. The local +Z surface faces outside.
  class Wall final : public engine::game_ext::Entity
  {
  public:
    Wall( engine::game::AssetManagerInterface& assets,
          engine::game_ext::TransformState transform, glm::vec3 size,
          std::string_view outside, std::string_view inside,
          TriggerContextRegistry& contexts, Feedback& feedback,
          EntityId fade = {}, glm::vec2 fullSize = {}, glm::vec2 offset = {} );

  private:
    struct Surface
    {
      std::shared_ptr< const engine::game::Model > m_model;
      engine::game_ext::TransformState m_transform;
    };

  protected:
    auto update( double dt, const engine::game_ext::Level& level,
                 const engine::game_ext::EntityState& oldState,
                 engine::game_ext::UpdateState& newState ) -> void override;
    auto onTrigger(
        const std::vector< engine::game_ext::TriggerMessage >& messages,
        engine::game_ext::TriggerState newState ) -> void override;
    auto draw( engine::game_ext::SceneRenderer& renderer,
               const engine::game_ext::RenderStates& states ) const
        -> void override;

  private:
    Wall( engine::game::AssetManagerInterface& assets,
          const engine::game_ext::EntityState& state, std::string_view outside,
          std::string_view inside, TriggerContextRegistry& contexts,
          Feedback& feedback, EntityId fade, glm::vec2 fullSize,
          glm::vec2 offset );
    auto rebuild( const engine::game_ext::TransformState& transform,
                  const engine::game_ext::GeometryState& geometry ) -> void;

    engine::game::AssetManagerInterface& m_assets;
    TriggerContextRegistry& m_contexts;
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
