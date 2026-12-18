#pragma once

#include <glm/vec3.hpp>
#include <map>
#include <memory>

#include "engine/CollisionHandler.h"
#include "engine/GameObject.h"

namespace engine
{
class GameLevelRuntime;

// Authored world and shared object lifetimes. No spatial or renderer internals.
class GameLevel
{
public:
  GameLevel() = default;
  ~GameLevel();
  GameLevel( const GameLevel& ) = delete;
  auto operator=( const GameLevel& ) -> GameLevel& = delete;
  GameLevel( GameLevel&& ) = delete;
  auto operator=( GameLevel&& ) -> GameLevel& = delete;

  auto addGameObject( const std::shared_ptr<GameObject>& object ) -> bool;
  auto removeGameObject( const GameObject& object ) -> bool;
  [[nodiscard]] auto object( ObjectId id ) -> GameObject&;
  [[nodiscard]] auto object( ObjectId id ) const -> const GameObject&;
  auto setAmbientLight( glm::vec3 color ) -> void { m_ambient = color; }
  [[nodiscard]] auto ambientLight() const -> glm::vec3 { return m_ambient; }

private:
  friend class GameLevelRuntime;
  std::map<ObjectId, std::shared_ptr<GameObject>> m_objects;
  glm::vec3 m_ambient{ .20F, .23F, .29F };
  GameLevelRuntime* m_runtime{};
  ObjectId m_nextId{ 1U };
};
}  // namespace engine
