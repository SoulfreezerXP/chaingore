#pragma once

#include <cstddef>
#include <functional>
#include <glm/vec3.hpp>
#include <memory>
#include <vector>

#include "engine/Camera3D.h"
#include "engine/CollisionHandler.h"
#include "engine/ObjectId.h"
#include "engine/EventQueue.h"
#include "engine/Model3D.h"
#include "engine/InputProcessor.h"
#include "engine/RenderQueue.h"
#include "engine/Renderer.h"

namespace engine
{
class GameInterface;
class GameLevel;
class GameObject;
class GameLevelRuntime;

class Engine
{
public:
  explicit Engine( std::unique_ptr<Renderer> renderer );
  ~Engine();
  auto activateLevel( std::shared_ptr<GameLevel> level ) -> bool;
  auto deactivateLevel() -> void;
  struct MovementResult
  {
    ObjectId contact{};
    std::size_t shapeTests{};
  };
  [[nodiscard]] auto moveObject( GameObject& object, glm::vec3 displacement ) -> MovementResult;
  [[nodiscard]] auto findFreePosition( GameObject& object, glm::vec3 step, int attempts ) -> bool;
  [[nodiscard]] auto damageSurfaces() -> CollisionView;
  [[nodiscard]] auto damageContacts( const CompoundCollider& probe, glm::vec3 target )
      -> std::vector<CollisionHit>;
  [[nodiscard]] auto activeObjects( const Camera3D& camera ) -> std::vector<ObjectId>;
  struct SceneCounts
  {
    std::size_t total{};
    std::size_t visible{};
    std::size_t shadowOnly{};
  };
  auto submitLevel( RenderQueue& queue, const std::function<void( const GameObject& )>& submit )
      -> SceneCounts;
  [[nodiscard]] auto submitLevelLights( RenderQueue& queue ) -> std::size_t;
  auto submitCollisionDebug( RenderQueue& queue, ObjectId contact, MaterialID material ) -> void;
  auto run( GameInterface& game ) -> void;
  auto terminate() -> void;
  auto setPaused( bool paused ) -> void;
  auto setViewport( int width, int height ) -> void
  {
    m_renderQueue.setViewport( width, height );
  }
  [[nodiscard]] auto aspectRatio() const -> float
  {
    return m_renderQueue.aspectRatio();
  }
  struct FrameResult
  {
    bool running;
    int ticks;
    double discardedMs{};
    double simulationMs{};
    double submissionMs{};
    double rendererMs{};
    RenderStats renderStats{};
  };
  auto loop( double time ) -> FrameResult;

private:
  auto shutdown() -> void;

  std::unique_ptr<Renderer> m_renderer;
  std::unique_ptr<GameLevelRuntime> m_gameLevelRuntime;
  GameInterface* m_game{};
  InputQueue m_inputQueue;
  InputProcessor m_inputProcessor;
  EventQueue m_eventQueue;
  RenderQueue m_renderQueue;
  bool m_terminationRequested{};
  bool m_paused{};
  double m_previousTime{ -1.0 };
  double m_accumulator{};
};
}  // namespace engine
