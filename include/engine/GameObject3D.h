#pragma once
#include <cstddef>
#include <glm/ext/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <optional>
#include <vector>

#include "engine/CollisionHandler.h"
#include "engine/Model3D.h"

namespace engine
{
class DestructionLayer3D
{
public:
  explicit DestructionLayer3D( std::size_t fragments ) : m_alive( fragments, true ) {}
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
struct GameObject3D
{
  ObjectId id{};
  glm::vec3 position{};
  glm::vec3 rotation{};  // yaw, pitch, roll, radians
  glm::vec3 scale{ 1.0F };
  ModelRef model;
  std::optional<CompoundCollider> collision;
  std::optional<DestructionLayer3D> destruction;
  std::optional<LightProperties3D> light;
  std::vector<GameObject3D> attachments;

  [[nodiscard]] auto localTransform() const -> glm::mat4
  {
    auto transform = glm::translate( glm::mat4{ 1.0F }, position );
    transform = glm::rotate( transform, rotation.x, glm::vec3{ 0, 0, 1 } );
    transform = glm::rotate( transform, rotation.y, glm::vec3{ 0, 1, 0 } );
    transform = glm::rotate( transform, rotation.z, glm::vec3{ 1, 0, 0 } );
    return glm::scale( transform, scale );
  }
  [[nodiscard]] auto worldTransform( const glm::mat4& parent ) const -> glm::mat4
  {
    return parent * localTransform();
  }
  [[nodiscard]] auto damaged() const -> bool
  {
    return destruction.has_value();
  }
  [[nodiscard]] auto fragmentAlive( std::size_t index ) const -> bool
  {
    return !destruction || destruction->contains( index );
  }
  auto destroyFragment( std::size_t count, std::size_t index ) -> bool
  {
    if ( !destruction ) destruction.emplace( count );
    return destruction->remove( index );
  }
};
}  // namespace engine
