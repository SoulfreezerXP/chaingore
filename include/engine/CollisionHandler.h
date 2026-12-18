#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

#include <glm/vec3.hpp>

namespace engine
{
using ObjectId = std::uint32_t;
enum class CollisionType : std::uint8_t { Blocking, NonBlocking, IgnoredByMovement };

struct CollisionShape
{
  glm::vec3 offset{};
  glm::vec3 halfExtent{.5F};
  glm::vec3 rotation{}; // yaw, pitch, roll, radians
  CollisionType type{CollisionType::Blocking};
};

struct CompoundCollider
{
  ObjectId id{};
  glm::vec3 position{};
  std::vector<CollisionShape> shapes;
};

struct CollisionHit
{
  ObjectId objectId{};
  std::size_t sourceShape{};
  std::size_t targetShape{};
  CollisionType type{};
  float fraction{};
  glm::vec3 normal{};
};

struct CollisionResult
{
  glm::vec3 allowedPosition{};
  std::vector<CollisionHit> contacts;
  std::size_t candidates{};
  std::size_t shapeTests{};
};

class WorldRegistry
{
public:
  auto clear() -> void;
  auto insert(CompoundCollider collider) -> void;
  auto erase(ObjectId id) -> void;
  auto replaceGroup( ObjectId owner, std::vector<CompoundCollider> colliders ) -> void;
  auto eraseGroup( ObjectId owner ) -> void;
  auto translateGroup( ObjectId owner, glm::vec3 delta ) -> void;
  auto move(ObjectId id,glm::vec3 position) -> void;
  [[nodiscard]] auto objects() const -> const std::map<ObjectId,CompoundCollider>& { return m_objects; }
  [[nodiscard]] auto candidates(glm::vec3 minimum,glm::vec3 maximum) const -> std::vector<ObjectId>;
private:
  using Cell = std::array<int,3>;
  static auto cells(glm::vec3 minimum,glm::vec3 maximum) -> std::vector<Cell>;
  std::map<ObjectId,CompoundCollider> m_objects;
  std::map<Cell,std::vector<ObjectId>> m_cells;
  std::map<ObjectId,std::vector<Cell>> m_memberships;
  std::map<ObjectId,std::vector<ObjectId>> m_groups;
};

class CollisionHandler
{
public:
  [[nodiscard]] static auto checkOverlap(const WorldRegistry& registry,const CompoundCollider& source) -> std::vector<CollisionHit>;
  // All shapes translate together; orientation is fixed for the duration of a cast.
  [[nodiscard]] static auto checkMovement(const WorldRegistry& registry,ObjectId id,glm::vec3 target) -> CollisionResult;
  [[nodiscard]] static auto checkMovement(const WorldRegistry& registry,const CompoundCollider& source,glm::vec3 target) -> CollisionResult;
};
// A read-only view over engine-owned query geometry. Valid until the active
// level changes. The spatial acceleration structure remains private.
class CollisionView
{
public:
  CollisionView() = default;
  explicit CollisionView( const WorldRegistry& registry ) : m_registry( &registry ) {}
  [[nodiscard]] auto cast( const CompoundCollider& source, glm::vec3 target ) const -> CollisionResult
  {
    if ( !m_registry ) return { .allowedPosition = target, .contacts = {} };
    return CollisionHandler::checkMovement( *m_registry, source, target );
  }
  [[nodiscard]] auto overlap( const CompoundCollider& source ) const -> std::vector<CollisionHit>
  {
    if ( !m_registry ) return {};
    return CollisionHandler::checkOverlap( *m_registry, source );
  }
  [[nodiscard]] auto find( ObjectId id ) const -> const CompoundCollider*
  {
    if ( !m_registry ) return nullptr;
    const auto found = m_registry->objects().find( id );
    return found == m_registry->objects().end() ? nullptr : &found->second;
  }
  [[nodiscard]] auto nearby( glm::vec3 minimum, glm::vec3 maximum ) const -> std::vector<ObjectId>
  {
    if ( !m_registry ) return {};
    return m_registry->candidates( minimum, maximum );
  }

private:
  const WorldRegistry* m_registry{};
};
} // namespace engine
