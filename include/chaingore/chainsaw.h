#pragma once

#include <memory>

#include "engine/game/model_entity.h"

namespace engine::game
{
  struct Model;
  class SoundManagerInterface;
}

namespace chaingore
{
  class Player;

  class Chainsaw final : public engine::game::ModelEntity
  {
  public:
    Chainsaw( std::shared_ptr< const engine::game::Model > model,
              engine::game::SoundManagerInterface& sounds );

    auto toggleExtension() -> void;
    auto playSwingSound() -> void;
    auto updateMotor( double deltaTime, const Player& player ) -> void;

  private:
    engine::game::SoundManagerInterface& m_sounds;
    bool m_extended{};
    bool m_motorRunning{};
    float m_chainSpeed{};
  };
}  // namespace chaingore
