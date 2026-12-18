#pragma once

#include <algorithm>
#include <exception>
#include <glm/vec3.hpp>
#include <memory>
#include <utility>
#include <vector>

#include "engine/CollisionHandler.h"
#include "engine/GameLevel.h"
#include "engine/GameObject.h"
#include "engine/LevelRegistry.h"
#include "engine/ObjectId.h"

namespace test
{
// Exercise the production collision handler on real GameObjects, rather
// than a second registry of synthetic world-space collision snapshots.
class CollisionFixture
{
public:
  auto insert( engine::CompoundCollider collider ) -> void
  {
    const auto id = collider.id;
    const auto bounds = engine::CollisionHandler::bounds( collider );
    auto object = std::make_shared<engine::GameObject>();
    object->setId( id );
    object->setPosition( collider.position );
    object->setCollision( std::move( collider.shapes ) );
    object->setDamageQueryable( true );
    if ( !m_level.addGameObject( object ) ) std::terminate();
    m_registry.set( id, bounds );
    m_ids.push_back( id );
  }

  auto erase( engine::ObjectId id ) -> void
  {
    if ( !m_level.removeGameObject( m_level.object( id ) ) ) std::terminate();
    m_registry.erase( id );
    std::erase( m_ids, id );
  }

  auto move( engine::ObjectId id, glm::vec3 position ) -> void
  {
    auto& object = m_level.object( id );
    const auto delta = position - object.position();
    object.setPosition( position );
    m_registry.translate( id, delta );
  }

  auto clear() -> void
  {
    while ( !m_ids.empty() ) erase( m_ids.back() );
  }

  [[nodiscard]] auto empty() const -> bool { return m_registry.size() == 0; }
  [[nodiscard]] auto view( engine::CollisionQuery query ) const -> engine::CollisionView
  {
    return engine::CollisionView{ m_handler, query };
  }

private:
  engine::GameLevel m_level;
  engine::LevelRegistry m_registry;
  engine::CollisionHandler m_handler{ m_level, m_registry };
  std::vector<engine::ObjectId> m_ids;
};
}  // namespace test
