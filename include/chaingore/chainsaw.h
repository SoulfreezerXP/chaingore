#pragma once

#include <cstddef>
#include <glm/ext/vector_float3.hpp>
#include <memory>

#include "engine/game/model_entity.h"

namespace engine::game
{
  struct Model;
}  // namespace engine::game

namespace chaingore
{
  class LevelSounds;
  class Player;

  class Chainsaw final : public engine::game::ModelEntity
  {
  public:
    explicit Chainsaw( std::shared_ptr< const engine::game::Model > model );

    struct Blade
    {
      glm::vec3 m_base;
      glm::vec3 m_tip;
    };

    [[nodiscard]] auto blade() const -> Blade;
    auto toggleExtension() -> void;
    auto updateMotor( double deltaTime, const Player& player,
                      const LevelSounds& levelSounds ) -> void;

  private:
    std::size_t m_barTipBoneIndex{};
    bool m_extended{};
    bool m_motorRunning{};
    float m_chainSpeed{};
  };
}  // namespace chaingore
