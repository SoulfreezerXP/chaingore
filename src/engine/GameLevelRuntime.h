#pragma once

#include <cstddef>
#include <functional>
#include <glm/vec3.hpp>
#include <map>
#include <memory>
#include <set>
#include <vector>

#include "engine/Camera3D.h"
#include "engine/CollisionHandler.h"
#include "engine/ObjectId.h"
#include "engine/Engine.h"
#include "engine/GameLevel.h"
#include "engine/GameObject.h"
#include "engine/LevelRegistry.h"
#include "engine/LightRegistry.h"
#include "engine/Model3D.h"
#include "engine/RenderQueue.h"
#include "engine/SceneIndex.h"

namespace engine
{
class GameLevelRuntime
{
public:
  explicit GameLevelRuntime( std::shared_ptr<GameLevel> level );
  ~GameLevelRuntime();
  GameLevelRuntime( const GameLevelRuntime& ) = delete;
  auto operator=( const GameLevelRuntime& ) -> GameLevelRuntime& = delete;
  GameLevelRuntime( GameLevelRuntime&& ) = delete;
  auto operator=( GameLevelRuntime&& ) -> GameLevelRuntime& = delete;

  [[nodiscard]] static auto available( const GameLevel& level ) -> bool
  {
    return level.m_runtime == nullptr;
  }
  [[nodiscard]] auto level() const -> const GameLevel* { return m_level.get(); }
  auto add( GameObject& object ) -> void;
  auto remove( GameObject& object ) -> void;
  [[nodiscard]] auto moveObject( GameObject& object, glm::vec3 displacement ) -> Engine::MovementResult;
  [[nodiscard]] auto findFreePosition( GameObject& object, glm::vec3 step, int attempts ) -> bool;
  [[nodiscard]] auto damageSurfaces() -> CollisionView;
  [[nodiscard]] auto activeObjects( const Camera3D& camera, float aspect ) -> std::vector<ObjectId>;
  auto submitLevel( RenderQueue& queue, const std::function<void( const GameObject& )>& submit )
      -> Engine::SceneCounts;
  [[nodiscard]] auto submitLights( RenderQueue& queue ) -> std::size_t;
  auto submitCollisionDebug( RenderQueue& queue, ObjectId contact, MaterialID material ) -> void;

private:
  struct Entry
  {
    std::shared_ptr<GameObject::ChangeState> changes;
    glm::vec3 position{};
    std::vector<ObjectId> lights;
    bool childColliders{};
    bool dynamicLights{};
    bool initialized{};
  };

  auto flushChanges() -> void;
  auto sync( Entry& entry, GameObject& object, unsigned flags ) -> void;
  auto syncLights( const GameObject& object, float alpha ) -> void;
  auto clearLights( Entry& entry ) -> void;
  auto registerBounds( Entry& entry, const GameObject& object ) -> void;
  auto syncVisual( const GameObject& object ) -> void;

  std::shared_ptr<GameLevel> m_level;
  std::map<ObjectId, Entry> m_entries;
  std::vector<ObjectId> m_pending;
  std::set<ObjectId> m_lightOwners;
  LevelRegistry m_registry;
  CollisionHandler m_collision;
  SceneIndex m_scene;
  LightRegistry m_lights;
};
}  // namespace engine
