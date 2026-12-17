#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/quaternion_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <numbers>
#include <optional>
#include <utility>
#include <vector>

#include "engine/CollisionHandler.h"
#include "engine/Model3D.h"

namespace engine
{
struct Fragment
{
  CollisionShape collider{};
  ModelRef model{};
  float material{};
};
class DestructionLayer3D
{
public:
  explicit DestructionLayer3D( std::size_t fragments )
      : m_alive( fragments, true )
  {
  }
  [[nodiscard]] auto contains( std::size_t index ) const -> bool
  {
    return m_alive.at( index );
  }
  auto remove( std::size_t index ) -> bool
  {
    if ( !contains( index ) ) return false;
    m_alive.at( index ) = false;
    return true;
  }

private:
  std::vector<bool> m_alive;
};

struct LightProperties3D
{
  float radius{};
  glm::vec4 colorStrength{};
};

// Local pose; the owner supplies the parent transform. No parent pointer,
// no duplicate update registration, and no renderer dependencies.
class GameObject
{
public:
  [[nodiscard]] auto id() const -> ObjectId
  {
    return m_id;
  }
  auto setId( ObjectId value ) -> void
  {
    m_id = value;
  }
  [[nodiscard]] auto position() const -> const glm::vec3&
  {
    return m_position;
  }
  auto setPosition( const glm::vec3& value ) -> void
  {
    m_position = value;
  }
  [[nodiscard]] auto rotation() const -> const glm::vec3&
  {
    return m_rotation;
  }
  auto setRotation( const glm::vec3& value ) -> void
  {
    m_rotation = value;
  }
  [[nodiscard]] auto scale() const -> const glm::vec3&
  {
    return m_scale;
  }
  auto setScale( const glm::vec3& value ) -> void
  {
    m_scale = value;
  }
  [[nodiscard]] auto model() const -> const ModelRef&
  {
    return m_model;
  }
  [[nodiscard]] auto tint() const -> glm::vec4
  {
    return m_tint;
  }
  auto setTint( glm::vec4 tint ) -> void
  {
    m_tint = tint;
  }
  auto setBox( std::size_t material ) -> void
  {
    m_box = material;
    m_model.reset();
  }
  [[nodiscard]] auto boxMaterial() const -> const std::optional<std::size_t>&
  {
    return m_box;
  }
  auto setModel( ModelRef value ) -> void
  {
    m_box.reset();
    m_model = std::move( value );
  }
  // Shapes are local. Only the spatial registry holds a world-space copy.
  auto setCollision( std::vector<CollisionShape> shapes ) -> void
  {
    m_shapes = std::move( shapes );
  }
  [[nodiscard]] auto collisionInWorld( const glm::mat4& world ) const
      -> std::optional<CompoundCollider>
  {
    CompoundCollider result{
        .id = m_id, .position = glm::vec3{ world[ 3 ] }, .shapes = {} };
    for ( const auto& shape : m_shapes )
    {
      const auto angles = shape.rotation;
      const auto basis = world * glm::mat4_cast( glm::quat{ glm::vec3{
                                     angles.z, angles.y, angles.x } } );
      const glm::vec3 x{ basis[ 0 ] }, y{ basis[ 1 ] }, z{ basis[ 2 ] };
      const glm::vec3 lengths{ glm::length( x ), glm::length( y ),
                               glm::length( z ) };
      if ( !( lengths.x > 0 && lengths.y > 0 && lengths.z > 0 ) ) return {};
      auto u = x / lengths.x;
      const auto v = y / lengths.y, w = z / lengths.z;
      // A sheared parallelepiped cannot be represented by an oriented box.
      if ( std::max( { std::abs( glm::dot( u, v ) ),
                       std::abs( glm::dot( u, w ) ),
                       std::abs( glm::dot( v, w ) ) } ) > .0001F )
        return {};
      if ( glm::dot( glm::cross( u, v ), w ) < 0 ) u = -u;
      const auto pitch = std::asin( std::clamp( -u.z, -1.F, 1.F ) );
      const bool vertical = std::abs( u.z ) > .999999F;
      const auto yaw =
          vertical ? std::atan2( -v.x, v.y ) : std::atan2( u.y, u.x );
      const auto roll = vertical ? 0.F : std::atan2( v.z, w.z );
      result.shapes.push_back(
          { .offset = glm::vec3{ world * glm::vec4{ shape.offset, 0.F } },
            .halfExtent = shape.halfExtent * lengths,
            .rotation = { yaw, pitch, roll },
            .type = shape.type } );
    }
    return result;
  }
  [[nodiscard]] auto light() const -> const std::optional<LightProperties3D>&
  {
    return m_light;
  }
  auto setLight( const LightProperties3D& value ) -> void
  {
    m_light = value;
  }
  [[nodiscard]] auto attachments() const -> const std::vector<GameObject>&
  {
    return m_attachments;
  }
  auto attach( GameObject child ) -> void
  {
    child.snapshot();
    m_attachments.push_back( std::move( child ) );
  }
  auto clearAttachments() -> void
  {
    m_attachments.clear();
  }

  auto snapshot() -> void
  {
    std::vector<GameObject*> pending;
    auto* node = this;
    while ( true )
    {
      node->m_previousPosition = node->m_position;
      node->m_previousRotation = node->m_rotation;
      node->m_previousScale = node->m_scale;
      node->m_snapshot = true;
      for ( auto& child : node->m_attachments ) pending.push_back( &child );
      if ( pending.empty() ) break;
      node = pending.back();
      pending.pop_back();
    }
  }
  [[nodiscard]] auto xy() const -> glm::vec2
  {
    return glm::vec2{ m_position };
  }
  [[nodiscard]] auto interpolatedPosition( float alpha ) const -> glm::vec3
  {
    return m_snapshot ? glm::mix( m_previousPosition, m_position, alpha )
                      : m_position;
  }
  [[nodiscard]] auto yaw( float alpha = 1.F ) const -> float
  {
    if ( !m_snapshot || alpha == 1.F ) return m_rotation.x;
    return m_previousRotation.x +
           alpha * std::remainder( m_rotation.x - m_previousRotation.x,
                                   2.F * std::numbers::pi_v<float> );
  }
  [[nodiscard]] auto localTransform( float alpha = 1.F ) const -> glm::mat4
  {
    const auto orientation = []( glm::vec3 angles ) -> glm::quat
    {
      return glm::quat{ glm::vec3{ angles.z, angles.y, angles.x } };
    };
    auto rotation = orientation( m_rotation );
    if ( m_snapshot && alpha != 1.F )
      rotation =
          glm::slerp( orientation( m_previousRotation ), rotation, alpha );
    const auto scale =
        m_snapshot ? glm::mix( m_previousScale, m_scale, alpha ) : m_scale;
    return glm::scale(
        glm::translate( glm::mat4{ 1.F }, interpolatedPosition( alpha ) ) *
            m_basis * glm::mat4_cast( rotation ),
        scale );
  }
  [[nodiscard]] auto worldTransform( const glm::mat4& parent,
                                     float alpha = 1.F ) const -> glm::mat4
  {
    return parent * localTransform( alpha );
  }
  auto detach( ObjectId childId, const glm::mat4& parent = glm::mat4{ 1.F } )
      -> std::optional<GameObject>
  {
    for ( auto it = m_attachments.begin(); it != m_attachments.end(); ++it )
    {
      if ( it->id() != childId ) continue;
      auto child = std::move( *it );
      m_attachments.erase( it );
      const auto pose = child.worldTransform( worldTransform( parent ) );
      child.m_position = glm::vec3{ pose[ 3 ] };
      // Retain the complete linear basis, including shear after nonuniform
      // scaling.
      child.m_basis = pose;
      child.m_basis[ 3 ] = glm::vec4{ 0, 0, 0, 1 };
      child.m_rotation = {};
      child.m_scale = glm::vec3{ 1.F };
      child.snapshot();
      return child;
    }
    return {};
  }
  auto setChildPose( std::size_t index, glm::vec3 position, glm::vec3 rotation,
                     glm::vec3 scale ) -> void
  {
    auto& child = m_attachments.at( index );
    child.setPosition( position );
    child.setRotation( rotation );
    child.setScale( scale );
  }
  template <class Visitor>
  auto visit( const glm::mat4& parent, float alpha,
              const Visitor& visitor ) const -> void
  {
    struct Entry
    {
      const GameObject* node;
      glm::mat4 pose;
    };
    std::vector<Entry> pending;
    Entry current{ .node = this, .pose = worldTransform( parent, alpha ) };
    while ( true )
    {
      visitor( *current.node, current.pose );
      for ( const auto& child : current.node->m_attachments )
        pending.push_back(
            { .node = &child,
              .pose = child.worldTransform( current.pose, alpha ) } );
      if ( pending.empty() ) break;
      current = pending.back();
      pending.pop_back();
    }
  }
  auto reserveFragments( std::size_t count ) -> void
  {
    m_fragments.reserve( count );
  }
  auto addFragment( Fragment part ) -> void
  {
    if ( !m_destruction ) m_fragments.push_back( std::move( part ) );
  }
  [[nodiscard]] auto fragments() const -> const std::vector<Fragment>&
  {
    return m_fragments;
  }
  [[nodiscard]] auto survivingCollider( CollisionType type ) const
      -> CompoundCollider
  {
    CompoundCollider result{ .id = m_id, .position = m_position, .shapes = {} };
    result.shapes.reserve( m_fragments.size() );
    for ( std::size_t i = 0; i < m_fragments.size(); ++i )
    {
      if ( !fragmentAlive( i ) ) continue;
      auto shape = m_fragments.at( i ).collider;
      shape.type = type;
      result.shapes.push_back( shape );
    }
    return result;
  }
  [[nodiscard]] auto damaged() const -> bool
  {
    return m_destruction.has_value();
  }
  [[nodiscard]] auto fragmentAlive( std::size_t index ) const -> bool
  {
    return index < m_fragments.size() &&
           ( !m_destruction || m_destruction->contains( index ) );
  }
  auto destroyFragment( std::size_t index ) -> bool
  {
    const auto count = m_fragments.size();
    if ( index >= count ) return false;
    if ( !m_destruction ) m_destruction.emplace( count );
    return m_destruction->remove( index );
  }

private:
  bool m_snapshot{};
  glm::vec3 m_previousPosition{};
  glm::vec3 m_previousRotation{};
  glm::vec3 m_previousScale{ 1.F };
  glm::mat4 m_basis{ 1.F };
  ObjectId m_id{};
  glm::vec3 m_position{};
  glm::vec3 m_rotation{};
  glm::vec3 m_scale{ 1.0F };
  glm::vec4 m_tint{ 1, 1, 1, 0 };
  std::optional<std::size_t> m_box;
  ModelRef m_model;
  std::vector<CollisionShape> m_shapes;
  std::vector<Fragment> m_fragments;
  std::optional<DestructionLayer3D> m_destruction;
  std::optional<LightProperties3D> m_light;
  std::vector<GameObject> m_attachments;
};
}  // namespace engine
