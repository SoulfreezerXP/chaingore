#pragma once

#include <cstddef>
#include <glm/ext/vector_float3.hpp>
#include <memory>

#include "engine/game/model_entity.h"

namespace engine::game
{
  struct Model;
  class SoundManagerInterface;
}  // namespace engine::game

namespace chaingore
{
  class Player;

  class Chainsaw final : public engine::game::ModelEntity
  {
  public:
    Chainsaw( std::shared_ptr< const engine::game::Model > model,
              engine::game::SoundManagerInterface& soundManager );

    struct Blade
    {
      glm::vec3 m_base;
      glm::vec3 m_tip;
    };

    [[nodiscard]] auto blade() const -> Blade;
    auto toggleExtension() -> void;
    auto playSwingSound() -> void;
    auto updateMotor( double deltaTime, const Player& player ) -> void;

  private:
    engine::game::SoundManagerInterface& m_soundManager;
    std::size_t m_barTipBoneIndex{};
    bool m_extended{};
    bool m_motorRunning{};
    float m_chainSpeed{};
  };
}  // namespace chaingore
