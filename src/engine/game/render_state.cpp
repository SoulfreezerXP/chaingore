#include "engine/game/render_state.h"

#include <glm/common.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/vector_float3.hpp>
#include <span>

#include "box_sweep.h"
#include "engine/game/bone.h"
#include "engine/game/collision_mesh.h"
#include "engine/game/entity_state.h"

namespace engine::game
{
  auto samplePath( std::span< const TransformStep > path, float time,
                   glm::vec3 rootPosition ) -> TransformState
  {
    const auto interpolateRotation =
        [ time ]( const TransformStep& step ) -> glm::quat
    {
      const auto& from = step.m_from.m_rotation;
      const auto& to = step.m_to.m_rotation;
      return from == to ? to : glm::slerp( from, to, time );
    };
    const auto& root = path.front();
    TransformState result{
        .m_position = rootPosition,
        .m_rotation = interpolateRotation( root ),
        .m_scale = glm::mix( root.m_from.m_scale, root.m_to.m_scale, time ),
        .m_pivot = glm::mix( root.m_from.m_pivot, root.m_to.m_pivot, time ) };
    for ( const auto& step : path.subspan( 1 ) )
    {
      const auto& [ from, to ] = step;
      const auto offset = glm::mix( from.m_position, to.m_position, time );
      result.m_position +=
          result.m_rotation * ( result.m_scale * ( offset - result.m_pivot ) );
      result.m_rotation *= interpolateRotation( step );
      result.m_scale *= glm::mix( from.m_scale, to.m_scale, time );
      result.m_pivot = glm::mix( from.m_pivot, to.m_pivot, time );
    }
    return result;
  }

  auto renderState( const EntityState& state ) -> RenderState
  {
    std::span< const BonePose > bones;
    if ( state.m_animation )
      bones = state.m_animation->m_pose;
    return { .m_transform = state.m_transform,
             .m_appearance = state.m_appearance,
             .m_geometry = state.m_geometry,
             .m_bones = bones };
  }

  auto worldOrientedBox( const RenderState& state, const CollisionShape& shape )
      -> OrientedBox
  {
    const auto& pose = state.m_transform;
    return boxAt(
        { .m_from = pose, .m_to = pose, .m_start = shape, .m_end = shape }, 1.F,
        pose.m_position );
  }
}  // namespace engine::game
