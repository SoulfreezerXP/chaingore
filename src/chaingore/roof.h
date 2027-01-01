#pragma once

#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <vector>

#include "engine/game/collision_mesh.h"
#include "engine/game/entity.h"
#include "engine/game/entity_state.h"
#include "engine/game/trigger_message.h"

namespace engine::game
{
  struct Model;
}

namespace chaingore
{
  struct CameraInput;

  // Interior contacts and an obstructed camera both hide the roof.
  class Roof final : public engine::game::Entity
  {
  public:
    struct Panel
    {
      std::shared_ptr< const engine::game::Model > m_model;
      engine::game::TransformState m_transform;
      mutable engine::game::AppearanceState m_previous{}, m_current{};
      engine::game::OrientedBox m_bounds{};
    };
    Roof( engine::game::EntityId player, glm::vec3 centre, glm::vec3 size,
          std::vector< Panel > panels, const CameraInput& camera, float yaw = 0,
          float entry = 0, float porch = 0 );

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
    [[nodiscard]] auto obscuresPlayer( const engine::game::Level& level ) const
        -> bool;
    engine::game::EntityId m_player;
    std::vector< Panel > m_panels;
    const CameraInput& m_camera;
    float m_insideOpacity{};
    bool m_firstTick{ true };
  };
}  // namespace chaingore
