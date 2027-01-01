#pragma once

#include <glm/ext/vector_float3.hpp>
#include <span>

#include "engine/game/bone.h"
#include "engine/game/collision_mesh.h"
#include "engine/game/entity_state.h"

namespace engine::game
{
  struct Model;
  // Read-only views of the two published buffers, valid until the next tick.
  struct RenderState
  {
    const TransformState& m_transform;
    const AppearanceState& m_appearance;
    const GeometryState& m_geometry;
    std::span< const BonePose > m_bones;
  };

  [[nodiscard]] auto renderState( const EntityState& state ) -> RenderState;

  [[nodiscard]] auto currentDimensions( const Model& model,
                                        const RenderState& state ) -> glm::vec3;

  // Use the same oriented box as the collision solver at the published pose.
  [[nodiscard]] auto worldOrientedBox( const RenderState& state,
                                       const CollisionShape& shape )
      -> OrientedBox;

  // Root, optional bone chain and child. Sample each local rotation before
  // composition, so a moving grip and a rotating blade describe distinct arcs.
  struct TransformStep
  {
    TransformState m_from, m_to;
  };

  [[nodiscard]] auto samplePath( std::span< const TransformStep > path,
                                 float time, glm::vec3 rootPosition )
      -> TransformState;

  struct RenderStates
  {
    RenderState m_previous;
    RenderState m_current;
    std::span< const TransformStep > m_path{};
  };

}  // namespace engine::game
