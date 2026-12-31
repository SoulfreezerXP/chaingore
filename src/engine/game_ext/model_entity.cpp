#include "engine/game_ext/model_entity.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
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
#include <string_view>
#include <utility>
#include <vector>

#include "engine/game/animation.h"
#include "engine/game/bone.h"
#include "engine/game/collision_mesh.h"
#include "engine/game/mesh.h"
#include "engine/game/model.h"
#include "engine/game_ext/entity.h"
#include "engine/game_ext/entity_state.h"
#include "engine/game_ext/level.h"
#include "engine/game_ext/scene_renderer.h"
#include "engine/game_ext/trigger_message.h"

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

      const auto nextKeyframe = static_cast< std::size_t >(
          std::ranges::upper_bound( times, time ) - times.begin() );
      const auto i = nextKeyframe - 1;
      if ( track.m_interpolation == AnimationInterpolation::Step )
        return value( i );

      const float interval = times[ nextKeyframe ] - times[ i ];
      const float t = ( time - times[ i ] ) / interval;
      if ( cubic )
      {
        // Hermite tangents are derivatives per second, stored as in/value/out.
        const float u = 1.0F - t;
        return u * u * ( 1.0F + 2.0F * t ) * value( 3 * i + 1 ) +
               t * u * u * interval * value( 3 * i + 2 ) +
               t * t * ( 3.0F - 2.0F * t ) * value( 3 * nextKeyframe + 1 ) -
               t * t * u * interval * value( 3 * nextKeyframe );
      }

      if ( track.m_path == AnimationPath::Rotation )
      {
        const auto q = glm::slerp( rotation( value( i ) ),
                                   rotation( value( nextKeyframe ) ), t );
        return { q.x, q.y, q.z, q.w };
      }
      return glm::mix( value( i ), value( nextKeyframe ), t );
    }

    auto localPose( const Bone& bone ) -> BonePose
    {
      return { .m_translation = glm::make_vec3( bone.m_translation.data() ),
               .m_rotation = glm::make_quat( bone.m_rotation.data() ),
               .m_scale = glm::make_vec3( bone.m_scale.data() ) };
    }

    auto applyTracks( const game::Animation& clip, float time,
                      std::vector< BonePose >& pose, float weight = 1.F )
        -> void
    {
      for ( const auto& track : clip.m_tracks )
      {
        const auto value = sample( track, time );
        auto& joint = pose.at( track.m_boneIndex );
        switch ( track.m_path )
        {
          case AnimationPath::Translation:
            joint.m_translation =
                glm::mix( joint.m_translation, glm::vec3{ value }, weight );
            break;
          case AnimationPath::Rotation:
            joint.m_rotation =
                weight == 1.F
                    ? rotation( value )
                    : glm::slerp( joint.m_rotation, rotation( value ), weight );
            break;
          case AnimationPath::Scale:
            joint.m_scale =
                glm::mix( joint.m_scale, glm::vec3{ value }, weight );
            break;
        }
      }
    }

    auto sampleBase( const Model& model, AnimationState& animation ) -> void
    {
      const auto& data = model.data();
      auto& pose = animation.m_pose;
      pose.clear();
      pose.reserve( data.m_bones.size() );
      for ( const auto& bone : data.m_bones )
        pose.push_back( localPose( bone ) );
      applyTracks( data.m_animations.at( animation.m_clipIndex ),
                   animation.m_timeSeconds, pose );
      if ( !animation.m_blendFrom.empty() )
      {
        const auto alpha = glm::smoothstep( 0.F, animation.m_blendDuration,
                                            animation.m_blendElapsed );
        for ( std::size_t i = 0; i < pose.size(); ++i )
          pose[ i ] =
              game::interpolate( animation.m_blendFrom[ i ], pose[ i ], alpha );
      }
    }

    auto samplePose( const Model& model, AnimationState& animation ) -> void
    {
      sampleBase( model, animation );
      if ( const auto& overlay = animation.m_overlay )
      {
        const auto& clip = model.data().m_animations.at( overlay->m_clipIndex );
        const auto t = overlay->m_timeSeconds;
        const auto weight =
            overlay->m_fadeSeconds > 0.F
                ? glm::smoothstep( 0.F, overlay->m_fadeSeconds,
                                   std::min( t, clip.m_duration - t ) )
                : 1.F;
        applyTracks( clip, t, animation.m_pose, weight );
      }
    }

    auto advance( const Model& model, AnimationState& animation, float dt )
        -> void
    {
      const auto seconds =
          model.data().m_animations.at( animation.m_clipIndex ).m_duration;
      auto& time = animation.m_timeSeconds;
      time += dt * animation.m_speed;
      if ( animation.m_repeat && seconds > 0.F )
      {
        time = std::fmod( time, seconds );
        if ( time < 0.F )
          time += seconds;
      }
      else
        time = std::clamp( time, 0.F, seconds );
      if ( auto& overlay = animation.m_overlay )
      {
        overlay->m_timeSeconds += dt;
        if ( overlay->m_timeSeconds >=
             model.data().m_animations.at( overlay->m_clipIndex ).m_duration )
          overlay.reset();
      }
      if ( animation.m_blendFrom.empty() )
        return;
      animation.m_blendElapsed += dt;
      if ( animation.m_blendElapsed >= animation.m_blendDuration )
        animation.m_blendFrom.clear();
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
    // Only vertices need inverse binding. Shapes already use joint space.
    auto poseDimensions( const Model& model, std::span< const BonePose > pose )
        -> glm::vec3
    {
      std::vector< glm::mat4 > matrices;
      updateJointMatrices( model, pose, matrices );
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

    auto syncModel( const Model& model,
                    std::optional< AnimationState >& animation,
                    std::span< CollisionShape > shapes ) -> void
    {
      const auto& meshTemplate = model.data().m_collisionMeshTemplate;
      if ( meshTemplate.empty() && !animation )
        return;

      std::span< const BonePose > pose;
      if ( animation )
      {
        samplePose( model, *animation );
        pose = animation->m_pose;
      }
      std::vector< glm::mat4 > matrices;
      updateJointMatrices( model, pose, matrices );
      const auto& bones = model.data().m_bones;
      for ( auto& shape : shapes )
      {
        if ( !shape.m_templateIndex )
          continue;
        const auto& shapeTemplate = meshTemplate.at( *shape.m_templateIndex );
        glm::mat4 joint{ 1.F };
        auto orientation = shapeTemplate.m_rotation;
        if ( shapeTemplate.m_boneIndex >= 0 )
        {
          joint = matrices.at(
              static_cast< std::size_t >( shapeTemplate.m_boneIndex ) );
          auto ancestor = shapeTemplate.m_boneIndex;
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
                           glm::mat3_cast( shapeTemplate.m_rotation );
        const auto size = glm::abs( edges[ 0 ] ) * shapeTemplate.m_size.x +
                          glm::abs( edges[ 1 ] ) * shapeTemplate.m_size.y +
                          glm::abs( edges[ 2 ] ) * shapeTemplate.m_size.z;
        glm::vec3 angles{};
        glm::extractEulerAngleYXZ( axes, angles.y, angles.x, angles.z );
        shape.m_position =
            glm::vec3{ joint * glm::vec4{ shapeTemplate.m_center, 1.F } } -
            model.localCenter();
        shape.m_dimensions = size;
        shape.m_rotation = angles;
      }
    }

    auto syncGeometry( const Model& model, EntityState& state ) -> void
    {
      auto& geometry = state.m_geometry;
      geometry.m_dimensions = model.naturalDimensions();
      const auto count = geometry.m_attachments.empty()
                             ? geometry.m_collisionMesh.size()
                             : geometry.m_attachments.front().m_firstShape;
      syncModel( model, state.m_animation,
                 std::span{ geometry.m_collisionMesh }.first( count ) );
    }

    auto syncAttachment( const Model& owner, EntityState& state,
                         AttachmentState& attachment ) -> void
    {
      state.m_dirty = true;
      // Accumulate the bone chain in owner space. Child model origins are
      // authored at the socket, while entity positions refer to model centres.
      auto& local = attachment.m_local;
      local = {};
      const auto& model = *attachment.m_model;
      local.m_position = model.localCenter();
      for ( auto index = static_cast< std::int32_t >( attachment.m_bone );
            index >= 0; )
      {
        const auto i = static_cast< std::size_t >( index );
        const auto& bone = owner.data().m_bones.at( i );
        const auto pose = state.m_animation ? state.m_animation->m_pose.at( i )
                                            : localPose( bone );
        local.m_position =
            pose.m_translation +
            pose.m_rotation * ( pose.m_scale * local.m_position );
        local.m_rotation = pose.m_rotation * local.m_rotation;
        local.m_scale *= pose.m_scale;
        index = bone.m_parentIndex;
      }
      local.m_position -= owner.localCenter();

      auto shapes = std::span{ state.m_geometry.m_collisionMesh }.subspan(
          attachment.m_firstShape,
          model.data().m_collisionMeshTemplate.size() );
      syncModel( model, attachment.m_animation, shapes );
      for ( auto& shape : shapes )
      {
        shape.m_position =
            local.m_position +
            local.m_rotation * ( local.m_scale * shape.m_position );
        shape.m_dimensions *= local.m_scale;
        const auto angles = shape.m_rotation;
        const auto axes = glm::mat4_cast( local.m_rotation ) *
                          glm::eulerAngleYXZ( angles.y, angles.x, angles.z );
        glm::extractEulerAngleYXZ( axes, shape.m_rotation.y, shape.m_rotation.x,
                                   shape.m_rotation.z );
      }
    }

    auto compose( const TransformState& carrier, const TransformState& local )
        -> TransformState
    {
      return { .m_position =
                   carrier.m_position +
                   carrier.m_rotation * ( carrier.m_scale * local.m_position ),
               .m_rotation = carrier.m_rotation * local.m_rotation,
               .m_scale = carrier.m_scale * local.m_scale };
    }

    auto initialStateForModel( const std::shared_ptr< const Model >& model,
                               const TransformState& transform,
                               const std::optional< AnimationState >& animation,
                               const PhysicsState& physics,
                               AppearanceState appearance ) -> EntityState
    {
      if ( !model )
        throw std::invalid_argument( "ModelEntity requires a model" );
      auto state = ModelEntity::initialState( *model, animation );
      state.m_transform = transform;
      state.m_physics = physics;
      state.m_appearance = std::move( appearance );
      return state;
    }
  }  // namespace

  auto currentDimensions( const game::Model& model, const RenderState& state )
      -> glm::vec3
  {
    return state.m_bones.empty() ? state.m_geometry.m_dimensions
                                 : poseDimensions( model, state.m_bones );
  }

  auto ModelEntity::initialState(
      const game::Model& model,
      const std::optional< AnimationState >& animation ) -> EntityState
  {
    EntityState state;
    state.m_animation = animation;
    auto& shapes = state.m_geometry.m_collisionMesh;
    shapes.resize( model.data().m_collisionMeshTemplate.size() );
    for ( std::size_t i = 0; i < shapes.size(); ++i )
      shapes[ i ].m_templateIndex = static_cast< std::uint32_t >( i );
    syncGeometry( model, state );
    return state;
  }

  ModelEntity::ModelEntity( std::shared_ptr< const game::Model > model,
                            TransformState transform,
                            const std::optional< AnimationState >& animation,
                            PhysicsState physics, AppearanceState appearance )
      : Entity{ initialStateForModel( model, transform, animation, physics,
                                      std::move( appearance ) ) },
        m_model{ std::move( model ) }
  {
  }

  ModelEntity::ModelEntity( std::shared_ptr< const game::Model > model,
                            EntityState initial )
      : Entity{ std::move( initial ) }, m_model{ std::move( model ) }
  {
    if ( !m_model )
      throw std::invalid_argument( "ModelEntity requires a model" );
  }

  auto ModelEntity::getBoneIdByName( std::string_view name ) const
      -> std::uint32_t
  {
    return m_model->getBoneIdByName( name );
  }

  auto ModelEntity::getAnimationIdByName( std::string_view name ) const
      -> std::uint32_t
  {
    return m_model->getAnimationIdByName( name );
  }

  auto ModelEntity::getCollisionShapeIdByName( std::string_view name ) const
      -> CollisionShapeId
  {
    return m_model->getCollisionShapeIdByName( name );
  }

  auto ModelEntity::getCollisionShapeIdByName(
      const AttachmentState& attachment, std::string_view name )
      -> CollisionShapeId
  {
    return attachment.m_firstShape +
           attachment.m_model->getCollisionShapeIdByName( name );
  }

  auto ModelEntity::attachModel( UpdateState& newState, std::uint32_t bone,
                                 std::shared_ptr< const Model > model,
                                 CollisionShapeAttributes attributes,
                                 std::optional< AnimationState > animation )
      -> const AttachmentState&
  {
    if ( !model )
      throw std::invalid_argument( "Missing attachment model" );
    newState.registerSpatialChange();
    auto& geometry = newState.m_state.m_geometry;
    const auto base = geometry.m_collisionMesh.size();
    const auto count = model->data().m_collisionMeshTemplate.size();
    geometry.m_collisionMesh.resize( base + count );
    for ( std::size_t i = 0; i < count; ++i )
    {
      auto& shape = geometry.m_collisionMesh[ base + i ];
      shape.m_templateIndex = static_cast< std::uint32_t >( i );
      shape.m_attributes = attributes;
    }
    geometry.m_attachments.push_back(
        { .m_model = std::move( model ),
          .m_bone = bone,
          .m_firstShape = base,
          .m_animation = std::move( animation ) } );
    return geometry.m_attachments.back();
  }

  auto ModelEntity::animationDuration( std::uint32_t clip ) const -> float
  {
    return m_model->data().m_animations.at( clip ).m_duration;
  }

  auto ModelEntity::setAnimation( UpdateState& newState,
                                  std::uint32_t animationId, float speed,
                                  float blendSeconds ) const -> void
  {
    auto& state = newState.m_state;
    if ( animationId >= m_model->data().m_animations.size() )
      throw std::out_of_range( "Invalid animation ID" );
    if ( !state.m_animation || state.m_animation->m_clipIndex != animationId )
      newState.registerSpatialChange();
    if ( !state.m_animation )
      state.m_animation.emplace();
    auto& clip = *state.m_animation;
    if ( clip.m_clipIndex != animationId )
    {
      if ( blendSeconds > 0.F )
      {
        // The published pose contains the overlay. Rebuild the outgoing
        // base only on clip changes to avoid storing a second pose per tick.
        if ( clip.m_overlay )
          sampleBase( *m_model, clip );
        clip.m_blendFrom = clip.m_pose;
      }
      else
        clip.m_blendFrom.clear();
      clip.m_blendDuration = blendSeconds;
      clip.m_blendElapsed = 0.F;
      clip.m_clipIndex = animationId;
      clip.m_timeSeconds = 0.F;
    }
    if ( clip.m_speed != speed )
      state.m_dirty = true;
    clip.m_speed = speed;
  }

  auto ModelEntity::playOverlay( UpdateState& newState,
                                 std::uint32_t animationId,
                                 float fadeSeconds ) const -> void
  {
    auto& state = newState.m_state;
    if ( !state.m_animation )
      throw std::logic_error( "Missing base animation" );
    const auto duration = animationDuration( animationId );
    if ( !( duration > 0.F ) || fadeSeconds < 0.F ||
         !std::isfinite( fadeSeconds ) )
      throw std::invalid_argument( "Invalid overlay duration or fade" );
    newState.registerSpatialChange();
    state.m_animation->m_overlay = {
        .m_clipIndex = animationId,
        .m_fadeSeconds = std::min( fadeSeconds, duration * .5F ) };
  }

  auto ModelEntity::update( double deltaTime, const Level&,
                            const EntityState& oldState, UpdateState& newState )
      -> void
  {
    auto& state = newState.m_state;
    const auto dt = static_cast< float >( deltaTime );
    const auto& before = oldState.m_animation;
    if ( state.m_animation )
    {
      auto& playback = *state.m_animation;
      advance( *m_model, playback, dt );
      if ( !before || before->m_clipIndex != playback.m_clipIndex ||
           before->m_timeSeconds != playback.m_timeSeconds ||
           before->m_overlay || playback.m_overlay ||
           !before->m_blendFrom.empty() || !playback.m_blendFrom.empty() ||
           playback.m_pose.size() != m_model->data().m_bones.size() )
      {
        syncGeometry( *m_model, state );
        newState.registerSpatialChange();
      }
    }
    else if ( before )
    {
      syncGeometry( *m_model, state );
      newState.registerSpatialChange();
    }

    for ( auto& child : state.m_geometry.m_attachments )
    {
      if ( child.m_animation )
      {
        const auto time = child.m_animation->m_timeSeconds;
        advance( *child.m_model, *child.m_animation, dt );
        if ( time != child.m_animation->m_timeSeconds )
          newState.registerSpatialChange();
      }
      syncAttachment( *m_model, state, child );
    }
  }

  auto ModelEntity::draw( SceneRenderer& renderer,
                          const RenderStates& states ) const -> void
  {
    renderer.submitModel( *m_model, states );
    const auto& previous = states.m_previous.m_geometry.m_attachments;
    const auto& attachments = states.m_current.m_geometry.m_attachments;
    m_attachmentTransforms.resize( attachments.size() );
    for ( std::size_t i = 0; i < attachments.size(); ++i )
    {
      const auto& current = attachments[ i ];
      const auto& oldState =
          i < previous.size() && previous[ i ].m_model == current.m_model
              ? previous[ i ]
              : current;
      auto& [ from, to ] = m_attachmentTransforms[ i ];
      from = compose( states.m_previous.m_transform, oldState.m_local );
      to = compose( states.m_current.m_transform, current.m_local );
      const auto view = []( const RenderState& parent,
                            const TransformState& transform,
                            const AttachmentState& child ) -> RenderState
      {
        std::span< const BonePose > pose;
        if ( child.m_animation )
          pose = child.m_animation->m_pose;
        return { .m_transform = transform,
                 .m_appearance = parent.m_appearance,
                 .m_geometry = parent.m_geometry,
                 .m_bones = pose };
      };
      renderer.submitModel(
          *current.m_model,
          { .m_previous = view( states.m_previous, from, oldState ),
            .m_current = view( states.m_current, to, current ) } );
    }
    renderer.submitDebug( states.m_current, m_model.get() );
  }
}  // namespace engine::game_ext
