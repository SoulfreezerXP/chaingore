#include "engine/game/model_entity.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/quaternion_geometric.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/game/animation.h"
#include "engine/game/bone.h"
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
      {
        const auto& b = bones[ i ];
        pose[ i ] = { .m_translation = glm::make_vec3( b.m_translation.data() ),
                      .m_rotation = glm::make_quat( b.m_rotation.data() ),
                      .m_scale = glm::make_vec3( b.m_scale.data() ) };
      }

      for ( const auto& track : animation.m_tracks )
      {
        const auto value = sample( track, clip.m_time );
        auto& bone = pose[ track.m_bone ];
        switch ( track.m_path )
        {
          case AnimationPath::Translation:
            bone.m_translation = glm::vec3{ value };
            break;
          case AnimationPath::Rotation:
            bone.m_rotation = rotation( value );
            break;
          case AnimationPath::Scale:
            bone.m_scale = glm::vec3{ value };
            break;
        }
      }
    }
  }  // namespace

  struct ModelEntity::Playback
  {
    Clip m_current;
    Clip m_outgoing;
    std::vector< BonePose > m_pose;
    std::vector< BonePose > m_from;
    float m_elapsed{};
    float m_blendSeconds{};
  };

  ModelEntity::~ModelEntity() = default;

  ModelEntity::ModelEntity( std::shared_ptr< const Model > model )
      : m_model{ std::move( model ) }
  {
    if ( !m_model )
      throw std::invalid_argument( "Model entity requires a model" );

    // Keep the entity's centre and extents stable while its skeleton moves.
    setDimensions( m_model->naturalDimensions() );
    setCastsShadow( true );
  }

  auto ModelEntity::model() const -> const Model&
  {
    return *m_model;
  }

  auto ModelEntity::materialOverride() const -> const Material*
  {
    return m_materialOverride.get();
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

    if ( m_playback && m_playback->m_current.m_animation &&
         m_playback->m_current.m_animation->m_name == name )
    {
      m_playback->m_current.m_repeat = repeat;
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
    // On interruption, start from the actual mixed pose, not either endpoint.
    p.m_outgoing = p.m_elapsed < p.m_blendSeconds ? Clip{} : p.m_current;
    p.m_blendSeconds = p.m_pose.empty() ? 0.0F : blendSeconds;
    p.m_elapsed = 0.0F;
    p.m_current = { .m_animation = &*clip,
                    .m_speed = p.m_current.m_speed,
                    .m_repeat = repeat };
    if ( p.m_blendSeconds > 0.0F )
      p.m_from = p.m_pose;
    else
      advance( p.m_current, 0.0F, model().data().m_bones, p.m_pose );
  }

  auto ModelEntity::setAnimationSpeed( float speed ) -> void
  {
    if ( !std::isfinite( speed ) || speed < 0.0F )
      throw std::invalid_argument(
          "Animation speed must be finite and non-negative" );
    if ( !m_playback )
      m_playback = std::make_unique< Playback >();
    m_playback->m_current.m_speed = speed;
  }

  auto ModelEntity::stopAnimation() -> void
  {
    m_playback.reset();
  }

  auto ModelEntity::bonePose() const -> std::span< const BonePose >
  {
    if ( !m_playback )
      return {};
    return m_playback->m_pose;
  }

  auto ModelEntity::update( double deltaTime ) -> void
  {
    if ( !m_playback || !m_playback->m_current.m_animation || deltaTime <= 0.0 )
      return;

    const auto dt = static_cast< float >( deltaTime );
    const auto& bones = model().data().m_bones;
    auto& p = *m_playback;
    advance( p.m_current, dt, bones, p.m_pose );
    if ( p.m_elapsed >= p.m_blendSeconds )
      return;

    p.m_elapsed += dt;
    if ( p.m_outgoing.m_animation )
      advance( p.m_outgoing, dt, bones, p.m_from );
    const float t = glm::smoothstep( 0.0F, p.m_blendSeconds, p.m_elapsed );
    for ( std::size_t i = 0; i < bones.size(); ++i )
      p.m_pose[ i ] = interpolate( p.m_from[ i ], p.m_pose[ i ], t );
  }

  auto ModelEntity::draw( RenderSubmissionInterface& renderer ) const -> void
  {
    renderer.pushModel( this );
  }
}  // namespace engine::game
