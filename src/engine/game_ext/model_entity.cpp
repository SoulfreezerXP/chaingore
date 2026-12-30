#include "engine/game_ext/model_entity.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/ext/matrix_float3x3.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/quaternion_geometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/matrix.hpp>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/euler_angles.hpp>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include "engine/game/animation.h"
#include "engine/game/bone.h"
#include "engine/game/collision_mesh.h"
#include "engine/game/collision_shape.h"
#include "engine/game/mesh.h"
#include "engine/game/model.h"
#include "engine/game_ext/entity.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/level.h"
#include "engine/game_ext/scene_renderer.h"

namespace engine::game_ext
{
  namespace
  {
    using game::AnimationInterpolation;
    using game::AnimationPath;
    using game::AnimationTrack;
    using game::Bone;
    using game::BonePose;
    using game::Model;

    auto rotation( glm::vec4 value ) -> glm::quat
    {
      return glm::normalize( glm::quat{ value.w, value.x, value.y, value.z } );
    }

    auto sample( const AnimationTrack& track, float time ) -> glm::vec4
    {
      const auto& times = track.m_times;
      const auto value = [ &track ]( std::size_t i ) -> glm::vec4
      {
        return glm::make_vec4( track.m_values.at( i ).data() );
      };
      const bool cubic =
          track.m_interpolation == AnimationInterpolation::CubicSpline;
      if ( time <= times.front() )
        return value( cubic ? 1 : 0 );
      if ( time >= times.back() )
        return value( track.m_values.size() - ( cubic ? 2U : 1U ) );

      const auto next = static_cast< std::size_t >(
          std::ranges::upper_bound( times, time ) - times.begin() );
      const auto i = next - 1;
      if ( track.m_interpolation == AnimationInterpolation::Step )
        return value( i );

      const float interval = times[ next ] - times[ i ];
      const float t = ( time - times[ i ] ) / interval;
      if ( cubic )
      {
        // Hermite tangents are derivatives per second, stored as in/value/out.
        const float u = 1.0F - t;
        return u * u * ( 1.0F + 2.0F * t ) * value( 3 * i + 1 ) +
               t * u * u * interval * value( 3 * i + 2 ) +
               t * t * ( 3.0F - 2.0F * t ) * value( 3 * next + 1 ) -
               t * t * u * interval * value( 3 * next );
      }

      if ( track.m_path == AnimationPath::Rotation )
      {
        const auto q =
            glm::slerp( rotation( value( i ) ), rotation( value( next ) ), t );
        return { q.x, q.y, q.z, q.w };
      }
      return glm::mix( value( i ), value( next ), t );
    }

    auto localPose( const Bone& bone ) -> BonePose
    {
      return { .m_translation = glm::make_vec3( bone.m_translation.data() ),
               .m_rotation = glm::make_quat( bone.m_rotation.data() ),
               .m_scale = glm::make_vec3( bone.m_scale.data() ) };
    }

    auto samplePose( const Model& model, AnimationState& animation ) -> void
    {
      const auto& data = model.data();
      const auto& clip = data.m_animations.at( animation.m_clipIndex );
      auto& pose = animation.m_pose;
      pose.clear();
      pose.reserve( data.m_bones.size() );
      for ( const auto& bone : data.m_bones )
        pose.push_back( localPose( bone ) );
      for ( const auto& track : clip.m_tracks )
      {
        const auto value = sample( track, animation.m_timeSeconds );
        auto& joint = pose.at( track.m_boneIndex );
        switch ( track.m_path )
        {
          case AnimationPath::Translation:
            joint.m_translation = glm::vec3{ value };
            break;
          case AnimationPath::Rotation:
            joint.m_rotation = rotation( value );
            break;
          case AnimationPath::Scale:
            joint.m_scale = glm::vec3{ value };
            break;
        }
      }
    }

    // Transform bone-local points into model space before inverse binding.
    auto updateJointMatrices( const Model& model,
                              std::span< const BonePose > pose,
                              std::vector< glm::mat4 >& matrices ) -> void
    {
      const auto& bones = model.data().m_bones;
      matrices.resize( bones.size() );
      for ( const auto i : model.boneOrder() )
      {
        const auto local = pose.empty() ? localPose( bones[ i ] ) : pose[ i ];
        auto matrix =
            glm::scale( glm::mat4_cast( local.m_rotation ), local.m_scale );
        matrix[ 3 ] = glm::vec4{ local.m_translation, 1.0F };
        if ( bones[ i ].m_parentIndex >= 0 )
          matrix = matrices[ static_cast< std::size_t >(
                       bones[ i ].m_parentIndex ) ] *
                   matrix;
        matrices[ i ] = matrix;
      }
    }

    // Evaluate the visible bounds with the same joints as the collision mesh.
    // Inverse binding applies to vertices only, after the bone-local boxes.
    auto poseDimensions( const Model& model,
                         std::vector< glm::mat4 >& matrices ) -> glm::vec3
    {
      const auto& bones = model.data().m_bones;
      for ( std::size_t i = 0; i < bones.size(); ++i )
        matrices[ i ] *= glm::make_mat4( bones[ i ].m_inverseBind.data() );

      const auto center = model.localCenter();
      glm::vec3 half{ 0.0F };
      for ( const auto& part : model.data().m_parts )
        for ( const auto& vertex : part.mesh().m_vertices )
        {
          const glm::vec4 point{ vertex.m_position, 1.0F };
          glm::vec4 skinned{ 0.0F };
          for ( std::size_t i = 0; i < vertex.m_weights.size(); ++i )
            if ( vertex.m_weights[ i ] > 0.0F )
              skinned += vertex.m_weights[ i ] *
                         ( matrices[ vertex.m_joints[ i ] ] * point );
          if ( skinned.w == 0.0F )
            skinned = part.boneIndex() < 0
                          ? point
                          : matrices[ static_cast< std::size_t >(
                                part.boneIndex() ) ] *
                                point;
          half = glm::max(
              half, glm::abs( glm::vec3{ skinned } / skinned.w - center ) );
        }
      return 2.0F * half;
    }

    auto syncGeometry( const Model& model, EntityState& state ) -> void
    {
      auto& geometry = state.m_geometry;
      const auto& boxes = model.data().m_collisionMesh;
      geometry.m_dimensions = model.naturalDimensions();
      if ( boxes.empty() && !state.m_animation )
        return;

      std::span< const BonePose > pose;
      if ( state.m_animation )
      {
        samplePose( model, *state.m_animation );
        pose = state.m_animation->m_pose;
      }
      std::vector< glm::mat4 > matrices;
      updateJointMatrices( model, pose, matrices );
      const auto& bones = model.data().m_bones;
      for ( std::size_t i = 0; i < geometry.m_collisionMesh.size(); ++i )
      {
        auto& shape = geometry.m_collisionMesh[ i ];
        if ( i >= boxes.size() || shape.m_name != boxes[ i ].m_name )
          continue;
        const auto& box = boxes[ i ];
        glm::mat4 joint{ 1.F };
        auto orientation = box.m_rotation;
        if ( box.m_boneIndex >= 0 )
        {
          joint = matrices.at( static_cast< std::size_t >( box.m_boneIndex ) );
          auto ancestor = box.m_boneIndex;
          while ( ancestor >= 0 )
          {
            const auto index = static_cast< std::size_t >( ancestor );
            const auto local =
                pose.empty() ? localPose( bones[ index ] ) : pose[ index ];
            orientation = local.m_rotation * orientation;
            ancestor = bones[ index ].m_parentIndex;
          }
        }
        const auto axes = glm::mat4_cast( glm::normalize( orientation ) );
        // Project all three scaled edges onto the rigid axes. This also
        // encloses shear produced by a non-uniformly scaled parent and a
        // rotated child.
        const auto edges = glm::transpose( glm::mat3{ axes } ) *
                           glm::mat3{ joint } *
                           glm::mat3_cast( box.m_rotation );
        const auto size = glm::abs( edges[ 0 ] ) * box.m_size.x +
                          glm::abs( edges[ 1 ] ) * box.m_size.y +
                          glm::abs( edges[ 2 ] ) * box.m_size.z;
        glm::vec3 angles{};
        glm::extractEulerAngleYXZ( axes, angles.y, angles.x, angles.z );
        shape.m_position = glm::vec3{ joint * glm::vec4{ box.m_center, 1.F } } -
                           model.localCenter();
        shape.m_dimensions = size;
        shape.m_rotation = angles;
      }
      if ( state.m_animation )
        geometry.m_dimensions = poseDimensions( model, matrices );
    }

    auto initialState( const std::shared_ptr< const Model >& model,
                       const TransformState& transform,
                       const std::optional< AnimationState >& animation,
                       const PhysicsState& physics, AppearanceState appearance )
        -> EntityState
    {
      if ( !model )
        throw std::invalid_argument( "ModelEntity requires a model" );
      EntityState state;
      state.m_transform = transform;
      state.m_physics = physics;
      state.m_appearance = appearance;
      state.m_animation = animation;
      const auto& volumes = model->data().m_collisionMesh;
      auto& shapes = state.m_geometry.m_collisionMesh;
      shapes.reserve( volumes.size() );
      for ( const auto& volume : volumes )
        shapes.push_back( { .m_name = volume.m_name } );
      syncGeometry( *model, state );
      return state;
    }
  }  // namespace

  ModelEntity::ModelEntity( std::shared_ptr< const game::Model > model,
                            TransformState transform,
                            const std::optional< AnimationState >& animation,
                            PhysicsState physics, AppearanceState appearance )
      : Entity{
            initialState( model, transform, animation, physics, appearance ) },
        m_model{ std::move( model ) }
  {
  }

  auto ModelEntity::update( double deltaTime, const Level& level,
                            EntityState& next ) -> void
  {
    const auto& before = level.state( id() ).m_animation;
    if ( next.m_animation )
    {
      auto& playback = *next.m_animation;
      const auto duration =
          m_model->data().m_animations.at( playback.m_clipIndex ).m_duration;
      auto& time = playback.m_timeSeconds;
      time += static_cast< float >( deltaTime ) * playback.m_speed;
      if ( playback.m_repeat && duration > 0.F )
      {
        time = std::fmod( time, duration );
        if ( time < 0.F )
          time += duration;
      }
      else
        time = std::clamp( time, 0.F, duration );
      if ( before && before->m_clipIndex == playback.m_clipIndex &&
           before->m_timeSeconds == time &&
           playback.m_pose.size() == m_model->data().m_bones.size() )
        return;
    }
    else if ( !before )
      return;
    syncGeometry( *m_model, next );
  }

  auto ModelEntity::draw( SceneRenderer& renderer,
                          const RenderStates& states ) const -> void
  {
    renderer.submitModel( *m_model, states );
    renderer.submitDebug( states.m_current, m_model.get() );
  }
}  // namespace engine::game_ext
