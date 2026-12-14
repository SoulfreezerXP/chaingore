#pragma once

#include <set>

#include "engine/EventQueue.h"
#include "engine/GameInterface.h"

namespace game
{
class Game final : public engine::GameInterface
{
public:
  auto initialize( engine::Engine& engine ) -> void override;
  auto update( double deltaTime, engine::EventQueue& eventQueue )
      -> void override;
  auto draw( engine::RenderQueue& renderQueue ) -> void override;
  auto terminate() -> void override;

private:
  engine::Engine* m_engine{};
  std::set<engine::Key> m_pressedKeys;
};
}  // namespace game
