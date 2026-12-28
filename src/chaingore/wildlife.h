#pragma once

#include <glm/ext/vector_float3.hpp>
#include <memory>

#include "engine/game/model_entity.h"

namespace engine::game
{
  struct Model;
}
namespace chaingore
{
  class LevelSounds;
  class Player;

  class Raven final : public engine::game::ModelEntity
  {
  public:
    Raven( std::shared_ptr< const engine::game::Model > model,
           const Player& player, const LevelSounds& sounds, glm::vec3 roost,
           int index );
    auto update( double deltaTime ) -> void override;

  private:
    const Player& m_player;
    const LevelSounds& m_sounds;
    glm::vec3 m_roost;
    int m_index;
    float m_time;
    bool m_startled{};
  };

  class Bat final : public engine::game::ModelEntity
  {
  public:
    Bat( std::shared_ptr< const engine::game::Model > model, glm::vec3 tree,
         int index );
    auto update( double deltaTime ) -> void override;

  private:
    glm::vec3 m_center;
    float m_phase;
    float m_speed;
    auto orbit() -> void;
  };
}  // namespace chaingore
