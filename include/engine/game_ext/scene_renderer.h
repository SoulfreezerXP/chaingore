#pragma once

#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>
#include <span>

#include "engine/game/bone.h"
#include "engine/game/collision_mesh.h"
#include "engine/game_ext/entity_state.h"

namespace engine::game
{
  struct Model;
}

namespace engine::game_ext
{
  struct LightSettings;

  // Read-only views of the two published buffers, valid until the next tick.
  struct RenderState
  {
    const TransformState& m_transform;
    const AppearanceState& m_appearance;
    const GeometryState& m_geometry;
    std::span< const game::BonePose > m_bones;
  };

  [[nodiscard]] auto renderState( const EntityState& state ) -> RenderState;

  [[nodiscard]] auto currentDimensions( const game::Model& model,
                                        const RenderState& state ) -> glm::vec3;

  // Use the same oriented box as the collision solver at the published pose.
  [[nodiscard]] auto worldOrientedBox( const RenderState& state,
                                       const CollisionShape& shape )
      -> game::OrientedBox;

  struct RenderStates
  {
    RenderState m_previous;
    RenderState m_current;
  };

  class SceneRenderer
  {
  public:
    virtual ~SceneRenderer() = default;
    virtual auto submitModel( const game::Model& model,
                              const RenderStates& states ) -> void = 0;
    virtual auto submitCamera( const glm::mat4& squareProjection,
                               const RenderStates& states ) -> void = 0;
    virtual auto submitLight( const LightSettings& light,
                              const RenderStates& states ) -> void = 0;
    virtual auto submitDebug( const RenderState& current,
                              const game::Model* model ) -> void = 0;
  };
}  // namespace engine::game_ext
