#pragma once

#include <cstddef>
#include <cstdint>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <set>
#include <vector>

#include "engine/EventQueue.h"
#include "engine/CollisionHandler.h"
#include "engine/GameInterface.h"

namespace game
{
class Game final : public engine::GameInterface
{
public:
  auto initialize(engine::Engine& engine) -> void override;
  auto update(double deltaTime,engine::EventQueue& eventQueue) -> void override;
  auto draw(engine::RenderQueue& renderQueue) -> void override;
  auto terminate() -> void override;

private:
  struct Block
  {
    glm::vec3 position{};
    glm::vec3 scale{};
    bool alive{true};
  };

  struct Wall
  {
    std::size_t first{};
    std::size_t count{};
  };

  struct BloodMark
  {
    glm::vec2 position{};
    float size{};
    float angle{};
    float layer{};
  };

  struct Particle
  {
    glm::vec3 position{};
    glm::vec3 previous{};
    glm::vec3 velocity{};
    float lifetime{};
    float size{};
    float spin{};
    bool spark{};
    bool blood{};
  };

  struct Enemy
  {
    glm::vec2 position{};
    glm::vec2 previous{};
    float facing{};
    glm::vec2 patrol{};
    engine::ObjectId id{};
    float phase{};
    float bleedTime{};
    float bleedClock{};
    bool alive{true};
  };

  auto reset() -> void;
  auto addWall(glm::vec2 start,glm::vec2 end) -> void;
  auto drawWalls(engine::RenderQueue& queue) const -> void;
  auto random() -> float;
  auto burst(glm::vec3 position,int count,bool sparks,bool blood=false) -> void;
  auto registerColliders() -> void;
  auto moveActor(engine::ObjectId id,glm::vec2 step) -> glm::vec2;
  engine::WorldRegistry m_registry;
  engine::ObjectId m_contact{};
  std::size_t m_shapeTests{};
  bool m_showColliders{};
  auto cut(float angle) -> void;

  engine::Engine* m_engine{};
  std::set<engine::Key> m_pressed;
  std::vector<engine::Key> m_pressOrder;
  float m_targetFacing{};
  bool m_normalMapping{true};
  bool m_surfaceDetails{true};
  std::vector<Block> m_blocks;
  std::vector<Wall> m_walls;
  std::vector<BloodMark> m_bloodMarks;
  std::vector<Particle> m_particles;
  std::vector<Enemy> m_enemies;
  int m_remaining{};
  glm::vec2 m_position{};
  glm::vec2 m_previous{};
  float m_facing{};
  float m_previousFacing{};
  float m_sawAngle{};
  float m_previousSawAngle{};
  float m_sawHeight{.63F};
  float m_previousSawHeight{.63F};
  float m_deploy{};
  float m_previousDeploy{};
  int m_attacks{};
  float m_time{};
  float m_walk{};
  float m_previousWalk{};
  float m_sawLength{1.8F};
  int m_destroyed{};
  int m_reportTicks{};
  std::uint32_t m_seed{725719U};
  bool m_cutting{};
};
} // namespace game
