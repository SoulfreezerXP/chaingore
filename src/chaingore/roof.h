#pragma once

#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <vector>

#include "engine/game_ext/entity.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/trigger_message.h"

namespace engine::game
{
  struct Model;
}

namespace chaingore
{
  struct CameraInput;

  // A single, non-solid interior sensor controls all panels of this roof.
  class Roof final : public engine::game_ext::Entity
  {
  public:
    struct Panel
    {
      std::shared_ptr< const engine::game::Model > m_model;
      engine::game_ext::TransformState m_transform;
      mutable engine::game_ext::AppearanceState m_previous{}, m_current{};
    };
    Roof( engine::game_ext::EntityId player, glm::vec3 centre, glm::vec3 size,
          std::vector< Panel > panels, const CameraInput& camera, float yaw = 0,
          float entry = 0, float porch = 0 );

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
    engine::game_ext::EntityId m_player;
    std::vector< Panel > m_panels;
    const CameraInput& m_camera;
    float m_insideOpacity{};
    bool m_firstTick{ true };
  };
}  // namespace chaingore
