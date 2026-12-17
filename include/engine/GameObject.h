#pragma once
#include <cstddef>
#include <glm/ext/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <optional>
#include <utility>
#include <vector>

#include "engine/CollisionHandler.h"
#include "engine/Model3D.h"

namespace engine
{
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
  auto setModel( ModelRef value ) -> void
  {
    m_model = std::move( value );
  }
  [[nodiscard]] auto collision() const -> const std::optional<CompoundCollider>&
  {
    return m_collision;
  }
  auto setCollision( CompoundCollider value ) -> void
  {
    m_collision = std::move( value );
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
    m_attachments.push_back( std::move( child ) );
  }
  auto clearAttachments() -> void
  {
    m_attachments.clear();
  }

  [[nodiscard]] auto localTransform() const -> glm::mat4
  {
    auto transform = glm::translate( glm::mat4{ 1.0F }, m_position );
    transform = glm::rotate( transform, m_rotation.x, glm::vec3{ 0, 0, 1 } );
    transform = glm::rotate( transform, m_rotation.y, glm::vec3{ 0, 1, 0 } );
    transform = glm::rotate( transform, m_rotation.z, glm::vec3{ 1, 0, 0 } );
    return glm::scale( transform, m_scale );
  }
  [[nodiscard]] auto worldTransform( const glm::mat4& parent ) const
      -> glm::mat4
  {
    return parent * localTransform();
  }
  [[nodiscard]] auto damaged() const -> bool
  {
    return m_destruction.has_value();
  }
  [[nodiscard]] auto fragmentAlive( std::size_t index ) const -> bool
  {
    return !m_destruction || m_destruction->contains( index );
  }
  auto destroyFragment( std::size_t count, std::size_t index ) -> bool
  {
    if ( !m_destruction ) m_destruction.emplace( count );
    return m_destruction->remove( index );
  }

private:
  ObjectId m_id{};
  glm::vec3 m_position{};
  glm::vec3 m_rotation{};
  glm::vec3 m_scale{ 1.0F };
  ModelRef m_model;
  std::optional<CompoundCollider> m_collision;
  std::optional<DestructionLayer3D> m_destruction;
  std::optional<LightProperties3D> m_light;
  std::vector<GameObject> m_attachments;
};
}  // namespace engine
