#include "engine/game/model_entity.h"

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
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/game/animation.h"
#include "engine/game/asset_id.h"
#include "engine/game/bone.h"
#include "engine/game/collision_mesh.h"
#include "engine/game/collision_shape.h"
#include "engine/game/material.h"
#include "engine/game/mesh.h"
#include "engine/game/model.h"
#include "engine/game/render_submission_interface.h"

namespace engine::game
{
  namespace
  {
    auto rotation( glm::vec4 value ) -> glm::quat
    {
      return glm::normalize( glm::quat{ value.w, value.x, value.y, value.z } );
    }

    auto sample( const AnimationTrack& track, float time ) -> glm::vec4
    {
      const auto& times = track.m_times;
      const auto value = [ &track ]( std::size_t i ) -> glm::vec4
      {
        return glm::make_vec4( track.m_values[ i ].data() );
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

    struct Clip
    {
      const Animation* m_animation{};
      float m_time{};
      float m_speed{ 1.0F };
      bool m_repeat{ true };
    };

    auto applyTracks( const Animation& animation, float time,
                      std::span< BonePose > pose, float weight ) -> void
    {
      for ( const auto& track : animation.m_tracks )
      {
        const auto value = sample( track, time );
        auto& bone = pose[ track.m_boneIndex ];
        switch ( track.m_path )
        {
          case AnimationPath::Translation:
            bone.m_translation = weight == 1.0F ? glm::vec3{ value }
                : glm::mix( bone.m_translation, glm::vec3{ value }, weight );
            break;
          case AnimationPath::Rotation:
            bone.m_rotation = weight == 1.0F ? rotation( value )
                : glm::slerp( bone.m_rotation, rotation( value ), weight );
            break;
          case AnimationPath::Scale:
            bone.m_scale = weight == 1.0F ? glm::vec3{ value }
                : glm::mix( bone.m_scale, glm::vec3{ value }, weight );
            break;
        }
      }
    }

    auto localPose( const Bone& bone ) -> BonePose
    {
      return { .m_translation = glm::make_vec3( bone.m_translation.data() ),
               .m_rotation = glm::make_quat( bone.m_rotation.data() ),
               .m_scale = glm::make_vec3( bone.m_scale.data() ) };
    }

    auto advance( Clip& clip, float dt, const std::vector< Bone >& bones,
                  std::vector< BonePose >& pose ) -> void
    {
      const auto& animation = *clip.m_animation;
      clip.m_time += dt * clip.m_speed;
      if ( clip.m_time >= animation.m_duration )
        clip.m_time = clip.m_repeat && animation.m_duration > 0.0F
                          ? std::fmod( clip.m_time, animation.m_duration )
                          : animation.m_duration;

      // Tracks may omit individual channels or entire bones.
      pose.resize( bones.size() );
      for ( std::size_t i = 0; i < bones.size(); ++i )
        pose[ i ] = localPose( bones[ i ] );

      applyTracks( animation, clip.m_time, pose, 1.0F );
    }

    // Transform bone-local points into model space before inverse binding.
    auto updateJointMatrices( const Model& model, std::span< const BonePose > pose,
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
          matrix =
              matrices[ static_cast< std::size_t >( bones[ i ].m_parentIndex ) ] *
              matrix;
        matrices[ i ] = matrix;
      }
    }

    // Match the renderer's skinning at the simulation pose, before entity
    // rotation.
    auto poseDimensions( const Model& model, std::span< const BonePose > pose )
        -> glm::vec3
    {
      const auto& bones = model.data().m_bones;
      std::vector< glm::mat4 > matrices;
      updateJointMatrices( model, pose, matrices );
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
  }  // namespace

  struct ModelEntity::Playback
  {
    std::optional< glm::vec3 > m_cachedPoseDimensions;
    std::vector< glm::mat4 > m_collisionJoints;
    Clip m_currentClip;
    Clip m_outgoingClip;
    const Animation* m_overlayAnimation{};
    double m_overlayTime{};
    float m_overlayFadeSeconds{};
    std::vector< BonePose > m_composedPose;
    std::vector< BonePose > m_basePose;
    std::vector< BonePose > m_outgoingPose;
    float m_blendElapsedSeconds{};
    float m_blendSeconds{};
  };

  ModelEntity::~ModelEntity() = default;

  ModelEntity::ModelEntity( std::shared_ptr< const Model > model, CollisionMode mode )
      : Entity{ mode }, m_model{ std::move( model ) }
  {
    if ( !m_model )
      throw std::invalid_argument( "Model entity requires a model" );

    if ( mode != CollisionMode::QueryOnly &&
         m_model->data().m_collisionMeshTemplate.empty() )
      throw std::invalid_argument( "Model has no collision mesh" );
    setDimensions( m_model->naturalDimensions() );
    setCastsShadow( true );
  }

  auto ModelEntity::dimensions() const -> glm::vec3
  {
    const auto pose = bonePose();
    if ( pose.empty() )
      return Entity::dimensions();

    auto& cached = m_playback->m_cachedPoseDimensions;
    if ( !cached )
      cached = poseDimensions( model(), pose );
    return *cached;
  }

  auto ModelEntity::maxDimensions() const -> glm::vec3
  {
    // A user-supplied reference size remains centred on the entity pivot.
    const auto reference =
        Entity::maxDimensions() + 2.F * glm::abs( maxDimensionsOffset() );
    return glm::max( reference, m_model->maxDimensions() );
  }

  auto ModelEntity::maxDimensionsOffset() const -> glm::vec3
  {
    return m_model->maxDimensionsOffset();
  }

  auto ModelEntity::model() const -> const Model&
  {
    return *m_model;
  }

  auto ModelEntity::naturalDimensions() const -> glm::vec3
  {
    return m_model->naturalDimensions();
  }

  auto ModelEntity::modelId() const -> AssetId
  {
    return m_model->id();
  }

  auto ModelEntity::materialOverrideId() const -> AssetId
  {
    return m_materialOverride ? m_materialOverride->id() : AssetId::None;
  }

  auto ModelEntity::setMaterialOverride(
      std::shared_ptr< const Material > material ) -> void
  {
    m_materialOverride = std::move( material );
  }

  auto ModelEntity::setAnimation( std::string_view name, float blendSeconds,
                                  bool repeat ) -> void
  {
    if ( !std::isfinite( blendSeconds ) || blendSeconds < 0.0F )
      throw std::invalid_argument(
          "Blend duration must be finite and non-negative" );

    if ( m_playback && m_playback->m_currentClip.m_animation &&
         m_playback->m_currentClip.m_animation->m_name == name )
    {
      m_playback->m_currentClip.m_repeat = repeat;
      return;
    }

    const auto& clips = model().data().m_animations;
    const auto clip = std::ranges::find( clips, name, &Animation::m_name );
    if ( clip == clips.end() )
      throw std::invalid_argument( "Unknown animation: " +
                                   std::string{ name } );

    if ( !m_playback )
      m_playback = std::make_unique< Playback >();

    auto& p = *m_playback;
    // Two changes before the first tick still share the same outgoing clip.
    // Once blending has begun, interrupt from the actual mixed pose.
    if ( p.m_blendElapsedSeconds >= p.m_blendSeconds )
      p.m_outgoingClip = p.m_currentClip;
    else if ( p.m_blendElapsedSeconds > 0.0F )
      p.m_outgoingClip = {};
    p.m_blendSeconds = p.m_basePose.empty() ? 0.0F : blendSeconds;
    p.m_blendElapsedSeconds = 0.0F;
    p.m_currentClip = { .m_animation = &*clip,
                        .m_speed = p.m_currentClip.m_speed,
                        .m_repeat = repeat };
    if ( p.m_blendSeconds > 0.0F )
      p.m_outgoingPose = p.m_basePose;
    else
      advance( p.m_currentClip, 0.0F, model().data().m_bones, p.m_basePose );
    poseChanged();
  }

  auto ModelEntity::setAnimationSpeed( float speed ) -> void
  {
    if ( !std::isfinite( speed ) || speed < 0.0F )
      throw std::invalid_argument(
          "Animation speed must be finite and non-negative" );
    if ( !m_playback )
      m_playback = std::make_unique< Playback >();
    m_playback->m_currentClip.m_speed = speed;
  }

  auto ModelEntity::playOverlay( std::string_view name, float blendSeconds,
                                 std::string_view synchronizedLoop ) -> void
  {
    if ( !m_playback || !m_playback->m_currentClip.m_animation )
      throw std::logic_error( "An overlay requires a base animation" );
    if ( !std::isfinite( blendSeconds ) || blendSeconds < 0.0F )
      throw std::invalid_argument( "Invalid overlay fade" );

    const auto& clips = model().data().m_animations;
    const auto action = std::ranges::find( clips, name, &Animation::m_name );
    if ( action == clips.end() || !( action->m_duration > 0.0F ) )
      throw std::invalid_argument( "Expected a non-empty overlay clip" );

    auto& p = *m_playback;
    if ( !synchronizedLoop.empty() )
    {
      const auto duration = p.m_currentClip.m_animation->m_duration;
      const auto elapsed = p.m_currentClip.m_time;
      setAnimation( synchronizedLoop, blendSeconds );
      if ( duration > 0.0F )
        p.m_currentClip.m_time =
            elapsed * ( p.m_currentClip.m_animation->m_duration / duration );
    }
    p.m_overlayAnimation = &*action;
    p.m_overlayTime = 0.0;
    p.m_overlayFadeSeconds =
        std::min( blendSeconds, 0.5F * action->m_duration );
    p.m_composedPose = p.m_basePose;
    poseChanged();
  }

  auto ModelEntity::activeOverlayName() const -> std::string_view
  {
    if ( !m_playback || !m_playback->m_overlayAnimation )
      return {};
    return m_playback->m_overlayAnimation->m_name;
  }

  auto ModelEntity::stopAnimation() -> void
  {
    m_playback.reset();
    poseChanged();
  }

  auto ModelEntity::bonePose() const -> std::span< const BonePose >
  {
    if ( !m_playback )
      return {};
    return m_playback->m_overlayAnimation ? m_playback->m_composedPose
                                          : m_playback->m_basePose;
  }

  auto ModelEntity::poseChanged() -> void
  {
    if ( m_playback )
      m_playback->m_cachedPoseDimensions.reset();

    auto* cache = collisionMeshCache();
    if ( !cache || model().data().m_collisionMeshTemplate.empty() )
      return;

    cache->clear();
    if ( collisionMode() != CollisionMode::QueryOnly )
      updateContacts();
  }

  auto ModelEntity::collisionMesh() const -> const std::vector< CollisionShape >&
  {
    auto* cache = collisionMeshCache();
    if ( !cache || model().data().m_collisionMeshTemplate.empty() )
      return Entity::collisionMesh();

    if ( cache->empty() )
      buildCollisionMesh( *cache );
    return *cache;
  }

  auto ModelEntity::buildCollisionMesh( std::vector< CollisionShape >& shapes ) const -> void
  {
    const auto& meshTemplate = model().data().m_collisionMeshTemplate;
    const auto pose = bonePose();
    std::vector< glm::mat4 > restJoints;
    auto& matrices = m_playback ? m_playback->m_collisionJoints : restJoints;
    updateJointMatrices( model(), pose, matrices );
    const auto& bones = model().data().m_bones;
    shapes.reserve( meshTemplate.size() );
    for ( const auto& shapeTemplate : meshTemplate )
    {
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
      // Project all three scaled edges onto the rigid axes. This also encloses
      // shear produced by a non-uniformly scaled parent and a rotated child.
      const auto edges = glm::transpose( glm::mat3{ axes } ) *
                         glm::mat3{ joint } *
                         glm::mat3_cast( shapeTemplate.m_rotation );
      const auto size = glm::abs( edges[ 0 ] ) * shapeTemplate.m_size.x +
                        glm::abs( edges[ 1 ] ) * shapeTemplate.m_size.y +
                        glm::abs( edges[ 2 ] ) * shapeTemplate.m_size.z;
      glm::vec3 angles{};
      glm::extractEulerAngleYXZ( axes, angles.y, angles.x, angles.z );
      shapes.push_back(
          { .m_position =
                glm::vec3{ joint * glm::vec4{ shapeTemplate.m_center, 1.F } } -
                model().localCenter(),
            .m_dimensions = size,
            .m_rotation = angles,
            .m_name = shapeTemplate.m_name } );
    }
  }

  auto ModelEntity::boneIndex( std::string_view name ) const -> std::size_t
  {
    const auto& bones = model().data().m_bones;
    const auto it = std::ranges::find( bones, name, &Bone::m_name );
    if ( it == bones.end() )
      throw std::invalid_argument( "Unknown bone: " + std::string{ name } );
    return static_cast< std::size_t >( it - bones.begin() );
  }

  auto ModelEntity::placeAtBone( const ModelEntity& parent, std::size_t boneIndex ) -> void
  {
    const auto pose = parent.bonePose();
    if ( boneIndex >= parent.model().data().m_bones.size() )
      throw std::out_of_range( "Expected a bone in the current pose" );

    const auto& bones = parent.model().data().m_bones;
    auto bone =
        pose.empty() ? localPose( bones[ boneIndex ] ) : pose[ boneIndex ];
    auto ancestor = bones[ boneIndex ].m_parentIndex;
    while ( ancestor >= 0 )
    {
      const auto index = static_cast< std::size_t >( ancestor );
      const auto joint =
          pose.empty() ? localPose( bones[ index ] ) : pose[ index ];
      bone.m_translation = joint.m_translation +
                           joint.m_rotation * ( joint.m_scale * bone.m_translation );
      bone.m_rotation = joint.m_rotation * bone.m_rotation;
      ancestor = bones[ index ].m_parentIndex;
    }
    const auto angles = parent.rotation();
    const auto body = glm::eulerAngleYXZ( angles.y, angles.x, angles.z );
    const auto orientationMatrix = body * glm::mat4_cast( bone.m_rotation );
    const auto offset = bone.m_translation - parent.model().localCenter();
    setPosition( parent.position() + glm::mat3{ body } * offset +
                 glm::mat3{ orientationMatrix } * model().localCenter() );
    glm::vec3 orientation{};
    glm::extractEulerAngleYXZ( orientationMatrix, orientation.y, orientation.x,
                               orientation.z );
    setRotation( orientation );
  }

  auto ModelEntity::update( double deltaTime ) -> void
  {
    if ( !m_playback || !m_playback->m_currentClip.m_animation ||
         deltaTime <= 0.0 )
      return;

    advancePose( deltaTime );
    poseChanged();
  }

  auto ModelEntity::advancePose( double deltaTime ) -> void
  {
    const auto dt = static_cast< float >( deltaTime );
    const auto& bones = model().data().m_bones;
    auto& p = *m_playback;
    advance( p.m_currentClip, dt, bones, p.m_basePose );
    if ( p.m_blendElapsedSeconds < p.m_blendSeconds )
    {
      p.m_blendElapsedSeconds += dt;
      if ( p.m_outgoingClip.m_animation )
        advance( p.m_outgoingClip, dt, bones, p.m_outgoingPose );
      const float t =
          glm::smoothstep( 0.0F, p.m_blendSeconds, p.m_blendElapsedSeconds );
      for ( std::size_t i = 0; i < bones.size(); ++i )
        p.m_basePose[ i ] =
            interpolate( p.m_outgoingPose[ i ], p.m_basePose[ i ], t );
    }
    if ( !p.m_overlayAnimation )
      return;

    // Never feed an overlay back into the next locomotion crossfade.
    p.m_overlayTime += deltaTime;
    const auto time = static_cast< float >( p.m_overlayTime );
    const float remaining = p.m_overlayAnimation->m_duration - time;
    if ( remaining <= 0.0F )
    {
      p.m_overlayAnimation = nullptr;
      return;
    }
    const float weight = p.m_overlayFadeSeconds > 0.0F
                             ? glm::smoothstep( 0.0F, p.m_overlayFadeSeconds,
                                                std::min( time, remaining ) )
                             : 1.0F;
    p.m_composedPose = p.m_basePose;
    applyTracks( *p.m_overlayAnimation, time, p.m_composedPose, weight );
  }

  auto ModelEntity::draw( RenderSubmissionInterface& renderer ) const -> void
  {
    renderer.pushModelEntity( this );
  }
}  // namespace engine::game
