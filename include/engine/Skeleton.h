#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <optional>
#include <utility>
#include <string>
#include <string_view>
#include <vector>

namespace engine
{
// Engine-space immutable rig and clips. Node indices are not joint indices.
struct NodePose
{
  glm::vec3 translation{};
  glm::quat rotation{ 1.F, 0.F, 0.F, 0.F };
  glm::vec3 scale{ 1.F };
};
struct SkeletonNode
{
  std::string name;
  std::optional<std::size_t> parent{};
  NodePose bind{};
};
struct SkinJoint
{
  std::size_t node{};
  glm::mat4 inverseBind{ 1.F };
};
enum class TrackPath : std::uint8_t { Translation, Rotation, Scale };
struct AnimationTrack
{
  std::size_t node{};
  TrackPath path{};
  bool step{};
  std::vector<float> times;
  std::vector<glm::vec4> values;
};
struct AnimationClip
{
  std::string name;
  float duration{};
  std::vector<AnimationTrack> tracks;
};
struct Skeleton
{
  std::vector<SkeletonNode> nodes;
  std::vector<std::size_t> parentFirst;
  std::vector<SkinJoint> joints;
  std::vector<AnimationClip> clips;

  [[nodiscard]] auto findClip( std::string_view name ) const
      -> std::optional<std::size_t>
  {
    for ( std::size_t i = 0; i < clips.size(); ++i )
      if ( clips.at( i ).name == name ) return i;
    return {};
  }
};

[[nodiscard]] inline auto trackQuaternion( const glm::vec4& value ) -> glm::quat
{
  return glm::normalize( glm::quat{ value.w, value.x, value.y, value.z } );
}

[[nodiscard]] inline auto sampleTrack( const AnimationTrack& track, float time )
    -> glm::vec4
{
  if ( time <= track.times.front() ) return track.values.front();
  if ( time >= track.times.back() ) return track.values.back();
  const auto upper = std::upper_bound( track.times.begin(), track.times.end(), time );
  const auto next = static_cast<std::size_t>( upper - track.times.begin() );
  const auto previous = next - 1U;
  const auto& a = track.values.at( previous );
  const auto& b = track.values.at( next );
  if ( track.step ) return a;
  const auto alpha = ( time - track.times.at( previous ) ) /
                     ( track.times.at( next ) - track.times.at( previous ) );
  if ( track.path == TrackPath::Rotation )
  {
    const auto q = glm::normalize( glm::slerp( trackQuaternion( a ),
                                               trackQuaternion( b ), alpha ) );
    return { q.x, q.y, q.z, q.w };
  }
  return glm::mix( a, b, alpha );
}

enum class AnimationMode : std::uint8_t { Loop, Once };

// Sample local TRS before hierarchical composition or skinning.
[[nodiscard]] inline auto sampleLocalPose( const Skeleton& skeleton,
                                          std::optional<std::size_t> clipIndex,
                                          float seconds,
                                          AnimationMode mode = AnimationMode::Loop )
    -> std::vector<NodePose>
{
  std::vector<NodePose> pose;
  pose.reserve( skeleton.nodes.size() );
  for ( const auto& node : skeleton.nodes ) pose.push_back( node.bind );
  if ( clipIndex && *clipIndex < skeleton.clips.size() )
  {
    const auto& clip = skeleton.clips.at( *clipIndex );
    const auto time = clip.duration > 0.F && std::isfinite( seconds )
        ? ( mode == AnimationMode::Loop
                ? std::fmod( std::max( seconds, 0.F ), clip.duration )
                : std::clamp( seconds, 0.F, clip.duration ) )
        : 0.F;
    for ( const auto& track : clip.tracks )
    {
      const auto value = sampleTrack( track, time );
      auto& node = pose.at( track.node );
      switch ( track.path )
      {
        case TrackPath::Translation: node.translation = glm::vec3{ value }; break;
        case TrackPath::Rotation: node.rotation = trackQuaternion( value ); break;
        case TrackPath::Scale: node.scale = glm::vec3{ value }; break;
      }
    }
  }
  return pose;
}

inline auto blendLocalPose( std::vector<NodePose>& target,
                            const std::vector<NodePose>& source, float weight ) -> void
{
  if ( weight <= 0.F )
  {
    target = source;
    return;
  }
  if ( weight >= 1.F ) return;
  for ( std::size_t i = 0; i < target.size(); ++i )
  {
    auto& node = target.at( i );
    const auto& from = source.at( i );
    node.translation = glm::mix( from.translation, node.translation, weight );
    node.rotation = glm::normalize( glm::slerp( from.rotation, node.rotation, weight ) );
    node.scale = glm::mix( from.scale, node.scale, weight );
  }
}

// Compose the hierarchy once, after local-pose blending.
[[nodiscard]] inline auto skinMatrices( const Skeleton& skeleton,
                                        const std::vector<NodePose>& pose )
    -> std::vector<glm::mat4>
{
  std::vector<glm::mat4> world( pose.size(), glm::mat4{ 1.F } );
  for ( const auto index : skeleton.parentFirst )
  {
    const auto& local = pose.at( index );
    const auto matrix = glm::scale(
        glm::translate( glm::mat4{ 1.F }, local.translation ) *
            glm::mat4_cast( local.rotation ), local.scale );
    const auto parent = skeleton.nodes.at( index ).parent;
    world.at( index ) = parent ? world.at( *parent ) * matrix : matrix;
  }
  std::vector<glm::mat4> result;
  result.reserve( skeleton.joints.size() );
  for ( const auto& joint : skeleton.joints )
    result.push_back( world.at( joint.node ) * joint.inverseBind );
  return result;
}
[[nodiscard]] inline auto sampleSkin( const Skeleton& skeleton,
                                     std::optional<std::size_t> clipIndex,
                                     float seconds,
                                     AnimationMode mode = AnimationMode::Loop )
    -> std::vector<glm::mat4>
{
  return skinMatrices( skeleton, sampleLocalPose( skeleton, clipIndex, seconds, mode ) );
}

// Playback speed affects clip time, not the real-time transition duration.
// Restart is an explicit one-shot request; mode changes select a new playback.
struct AnimationOptions
{
  float speed{ 1.F };
  AnimationMode mode{ AnimationMode::Loop };
  bool restart{};
};

// Instance-owned clip playback. Both clocks and blend weight are sampled at
// the same presentation alpha as the owning GameObject's transform.
class AnimationPlayback
{
public:
  auto snapshot() -> void
  {
    m_previousTime = m_time;
    if ( m_transition && m_transition->elapsed >= m_transition->duration )
      m_transition.reset();
    if ( m_transition )
    {
      m_transition->previousElapsed = m_transition->elapsed;
      m_transition->previousSourceTime = m_transition->sourceTime;
    }
  }

  auto advance( const Skeleton& skeleton, std::size_t clip, float seconds,
                float fadeSeconds, AnimationOptions options = {} ) -> void
  {
    if ( clip >= skeleton.clips.size() || !std::isfinite( seconds ) ||
         !std::isfinite( options.speed ) || options.speed < 0.F ) return;
    const auto dt = std::max( seconds, 0.F );
    const auto clipStep = dt * options.speed;
    if ( !std::isfinite( clipStep ) ) return;
    if ( !std::isfinite( fadeSeconds ) || fadeSeconds <= 0.F ) m_transition.reset();
    if ( m_clip != clip || m_mode != options.mode || options.restart )
    {
      if ( m_clip && std::isfinite( fadeSeconds ) && fadeSeconds > 0.F )
      {
        Transition transition;
        transition.duration = fadeSeconds;
        transition.source = *m_clip;
        transition.sourceMode = m_mode;
        transition.sourceSpeed = m_speed;
        transition.sourceTime = m_time;
        transition.previousSourceTime = m_time;
        // Interrupted fades start from the actual current blended pose.
        if ( m_transition && m_transition->elapsed < m_transition->duration )
          transition.frozenSource = localPose( skeleton, 1.F );
        m_transition = std::move( transition );
      }
      else
        m_transition.reset();
      m_clip = clip;
      m_time = 0.F;
      m_previousTime = 0.F;
    }
    m_mode = options.mode;
    m_speed = options.speed;
    m_time += clipStep;
    if ( m_mode == AnimationMode::Once )
      m_time = std::min( m_time, skeleton.clips.at( clip ).duration );
    if ( m_transition )
    {
      m_transition->sourceTime += dt * m_transition->sourceSpeed;
      if ( m_transition->sourceMode == AnimationMode::Once )
        m_transition->sourceTime = std::min(
            m_transition->sourceTime, skeleton.clips.at( m_transition->source ).duration );
      m_transition->elapsed += dt;
    }
  }

  [[nodiscard]] auto finished( const Skeleton& skeleton ) const -> bool
  {
    return m_clip && m_mode == AnimationMode::Once &&
           m_time >= skeleton.clips.at( *m_clip ).duration;
  }

  [[nodiscard]] auto localPose( const Skeleton& skeleton, float alpha ) const
      -> std::vector<NodePose>
  {
    const auto time = std::lerp( m_previousTime, m_time, alpha );
    auto target = sampleLocalPose( skeleton, m_clip, time, m_mode );
    if ( m_transition )
    {
      const auto elapsed = std::lerp( m_transition->previousElapsed,
                                      m_transition->elapsed, alpha );
      const auto progress = std::clamp( elapsed / m_transition->duration, 0.F, 1.F );
      const auto weight = progress * progress * ( 3.F - 2.F * progress );
      if ( weight < 1.F )
      {
        const auto sourceTime = std::lerp( m_transition->previousSourceTime,
                                           m_transition->sourceTime, alpha );
        if ( m_transition->frozenSource.empty() )
          blendLocalPose( target, sampleLocalPose( skeleton, m_transition->source,
                                                 sourceTime, m_transition->sourceMode ), weight );
        else
          blendLocalPose( target, m_transition->frozenSource, weight );
      }
    }
    return target;
  }

  [[nodiscard]] auto skin( const Skeleton& skeleton, float alpha ) const
      -> std::vector<glm::mat4>
  {
    return skinMatrices( skeleton, localPose( skeleton, alpha ) );
  }

private:
  struct Transition
  {
    std::size_t source{};
    AnimationMode sourceMode{ AnimationMode::Loop };
    float sourceSpeed{ 1.F };
    float sourceTime{};
    float previousSourceTime{};
    float elapsed{};
    float previousElapsed{};
    float duration{};
    std::vector<NodePose> frozenSource;
  };
  std::optional<std::size_t> m_clip;
  AnimationMode m_mode{ AnimationMode::Loop };
  float m_speed{ 1.F };
  float m_time{};
  float m_previousTime{};
  std::optional<Transition> m_transition;
};
}  // namespace engine
