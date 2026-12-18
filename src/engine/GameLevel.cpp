#include "engine/GameLevel.h"

#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <utility>

#include "engine/CollisionHandler.h"
#include "engine/GameObject.h"
#include "LevelRuntime.h"

namespace engine
{
GameLevel::~GameLevel()
{
  for ( auto& entry : m_objects ) entry.second->m_level = nullptr;
}

auto GameLevel::addGameObject( std::shared_ptr<GameObject> object ) -> bool
{
  if ( !object || object->m_level || object->m_change ) return false;
  if ( object->id() == 0U )
  {
    while ( m_objects.contains( m_nextId ) ) ++m_nextId;
    object->setId( m_nextId++ );
  }
  const auto id = object->id();
  auto [ it, inserted ] = m_objects.try_emplace( id, std::move( object ) );
  if ( !inserted ) return false;
  auto& root = *it->second;
  root.m_level = this;
  if ( m_runtime ) m_runtime->add( root );
  return true;
}

auto GameLevel::removeGameObject( const GameObject& object ) -> bool
{
  const auto found = m_objects.find( object.id() );
  if ( found == m_objects.end() || found->second.get() != &object ) return false;
  if ( m_runtime ) m_runtime->remove( *found->second );
  found->second->m_level = nullptr;
  m_objects.erase( found );
  return true;
}

auto GameLevel::object( ObjectId id ) -> GameObject&
{
  return *m_objects.at( id );
}

auto GameLevel::object( ObjectId id ) const -> const GameObject&
{
  return *m_objects.at( id );
}
}  // namespace engine
