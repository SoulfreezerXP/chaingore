#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <glm/vec3.hpp>

#include "engine/ObjectId.h"
#include "engine/SpatialGrid.h"

namespace engine
{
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

class GameLevel;
class LevelRegistry;

enum class CollisionQuery : std::uint8_t { Movement, Damage };

// The level and registry remain the only sources of object identity and
// spatial membership. World-space colliders exist only during a query.
class CollisionHandler
{
public:
  CollisionHandler( const GameLevel& level, const LevelRegistry& registry )
      : m_level( level ), m_registry( registry ) {}
  [[nodiscard]] static auto bounds( const CompoundCollider& collider ) -> SpatialBounds;
  [[nodiscard]] auto colliders( ObjectId id, CollisionQuery query ) const
      -> std::vector<CompoundCollider>;
  [[nodiscard]] auto find( ObjectId id, CollisionQuery query ) const
      -> std::optional<CompoundCollider>;
  [[nodiscard]] auto nearby( glm::vec3 minimum, glm::vec3 maximum, CollisionQuery query ) const
      -> std::vector<ObjectId>;
  [[nodiscard]] auto checkOverlap( const CompoundCollider& source, CollisionQuery query ) const
      -> std::vector<CollisionHit>;
  [[nodiscard]] auto checkMovement( const CompoundCollider& source, glm::vec3 target,
                                    CollisionQuery query ) const -> CollisionResult;

private:
  const GameLevel& m_level;
  const LevelRegistry& m_registry;
};

// Short-lived non-owning interface to collision queries for effects.
class CollisionView
{
public:
  CollisionView() = default;
  explicit CollisionView( const CollisionHandler& handler, CollisionQuery query )
      : m_handler( &handler ), m_query( query ) {}
  [[nodiscard]] auto cast( const CompoundCollider& source, glm::vec3 target ) const -> CollisionResult
  {
    if ( !m_handler ) return { .allowedPosition = target, .contacts = {} };
    return m_handler->checkMovement( source, target, m_query );
  }
  [[nodiscard]] auto overlap( const CompoundCollider& source ) const -> std::vector<CollisionHit>
  {
    if ( !m_handler ) return {};
    return m_handler->checkOverlap( source, m_query );
  }
  [[nodiscard]] auto find( ObjectId id ) const -> std::optional<CompoundCollider>
  {
    if ( !m_handler ) return {};
    return m_handler->find( id, m_query );
  }
  [[nodiscard]] auto nearby( glm::vec3 minimum, glm::vec3 maximum ) const -> std::vector<ObjectId>
  {
    if ( !m_handler ) return {};
    return m_handler->nearby( minimum, maximum, m_query );
  }

private:
  const CollisionHandler* m_handler{};
  CollisionQuery m_query{ CollisionQuery::Damage };
};
}  // namespace engine
