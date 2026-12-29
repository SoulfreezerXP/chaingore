#pragma once

#include <array>
#include <cstddef>
#include <memory>

#include "engine/game/collision_mesh.h"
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

    [[nodiscard]] auto blade() const
        -> std::array< engine::game::CollisionBox, 2 >;
    auto updateMotor( double deltaTime, const Player& player,
                      const LevelSounds& levelSounds ) -> void;

  private:
    std::size_t m_barShapeIndex{};
    std::size_t m_tipShapeIndex{};
    bool m_motorRunning{};
    float m_chainSpeed{};
  };
}  // namespace chaingore
