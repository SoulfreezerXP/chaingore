#include "engine/game_ext/scene_renderer.h"

#include <span>

#include "box_sweep.h"
#include "engine/game/bone.h"
#include "engine/game/collision_mesh.h"
#include "engine/game/collision_shape.h"
#include "engine/game_ext/entity_state.h"

namespace engine::game_ext
{
  auto renderState( const EntityState& state ) -> RenderState
  {
    std::span< const game::BonePose > bones;
    if ( state.m_animation )
      bones = state.m_animation->m_pose;
    return { .m_transform = state.m_transform,
             .m_appearance = state.m_appearance,
             .m_geometry = state.m_geometry,
             .m_bones = bones };
  }

  auto worldCollisionBox( const RenderState& state,
                          const game::CollisionShape& shape )
      -> game::CollisionBox
  {
    const auto& pose = state.m_transform;
    return boxAt(
        { .m_from = pose, .m_to = pose, .m_start = shape, .m_end = shape }, 1.F,
        pose.m_position );
  }
}  // namespace engine::game_ext
