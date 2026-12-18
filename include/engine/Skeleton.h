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

// Evaluates a local clip independently for every object. The resulting matrices
// transform engine-space bind vertices to engine-space posed vertices.
[[nodiscard]] inline auto sampleSkin( const Skeleton& skeleton,
                                     std::optional<std::size_t> clipIndex,
                                     float seconds ) -> std::vector<glm::mat4>
{
  std::vector<NodePose> pose;
  pose.reserve( skeleton.nodes.size() );
  for ( const auto& node : skeleton.nodes ) pose.push_back( node.bind );
  if ( clipIndex && *clipIndex < skeleton.clips.size() )
  {
    const auto& clip = skeleton.clips.at( *clipIndex );
    const auto time = clip.duration > 0.F && std::isfinite( seconds )
        ? std::fmod( std::max( seconds, 0.F ), clip.duration ) : 0.F;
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
}  // namespace engine
