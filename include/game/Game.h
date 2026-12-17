#pragma once

#include <cstddef>
#include <cstdint>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <map>
#include <set>
#include <span>
#include <vector>

#include "engine/CollisionHandler.h"
#include "engine/EventQueue.h"
#include "engine/GameInterface.h"
#include "engine/GameObject3D.h"
#include "engine/Model3D.h"
#include "engine/RenderQueue.h"
#include "game/Models.h"
#include "game/SceneEffects.h"
#include "game/SceneIndex.h"

namespace game
{
class Game final : public engine::GameInterface
{
public:
  explicit Game( std::span<const engine::ModelRef> models ) : m_models( models ) {}
  auto initialize(engine::Engine& engine) -> void override;
  auto update(double deltaTime,engine::EventQueue& eventQueue) -> void override;
  auto draw(engine::RenderQueue& renderQueue) -> void override;
  auto terminate() -> void override;

private:
  struct DamageFragment
  {
    engine::CollisionShape collider{};
    engine::ModelRef model{};
    float material{29.0F};
  };
  struct Destructible : engine::GameObject3D
  {
    Model intact{Model::Count};
    glm::vec3 boundsSize{};
    std::vector<DamageFragment> fragments;
    bool glass{};
    bool lamp{};
    bool wall{};
    glm::vec4 color{.87F,.81F,.71F,0};
  };
  struct Enemy
  {
    glm::vec2 position{};
    glm::vec2 previous{};
    float facing{};
    glm::vec2 patrol{};
    engine::ObjectId id{};
    float phase{};
    bool alive{true};
  };

  auto reset() -> void;
  auto addWall(glm::vec2 start,glm::vec2 end,float bottom=0.0F,float height=2.8F) -> void;
  auto addWindow() -> void;
  auto addLamp( engine::ObjectId id, glm::vec2 position ) -> void;
  auto drawDestructible( engine::RenderQueue& queue,
                         const Destructible& object ) const -> void;
  auto drawOwner( engine::RenderQueue& queue, engine::ObjectId id,
                  glm::vec2 camera ) const -> void;
  auto drawEnemy( engine::RenderQueue& queue, const Enemy& enemy ) const
      -> void;
  auto populateOutskirts( engine::ObjectId& nextId ) -> void;
  auto addTree( engine::ObjectId id, glm::vec2 position ) -> void;
  auto addShrub( engine::ObjectId id, glm::vec2 position ) -> void;
  auto addHouse( engine::ObjectId id, glm::vec2 center ) -> void;
  auto selectLights( engine::RenderQueue& queue, glm::vec2 player, float facing,
                     float saw ) -> void;
  SceneIndex m_scene;
  std::map<engine::ObjectId, std::size_t> m_damageOwners;
  std::map<engine::ObjectId, glm::vec2> m_trees;
  std::map<engine::ObjectId, glm::vec2> m_shrubs;
  std::map<engine::ObjectId, glm::vec2> m_houses;
  std::vector<engine::ObjectId> m_active;
  int m_lamps{};
  int m_enemyLights{};
  auto rebuildCollider(Destructible& object) -> void;
  auto addFurniture(engine::ObjectId id,glm::vec2 pos,Model model,float yaw) -> void;
  auto random() -> float;
  auto registerColliders() -> void;
  auto moveActor(engine::ObjectId id,glm::vec2 step) -> glm::vec2;
  engine::WorldRegistry m_registry;
  engine::WorldRegistry m_damageRegistry;
  engine::ObjectId m_contact{};
  std::size_t m_shapeTests{};
  bool m_showColliders{};
  auto cut(float angle) -> void;

  std::span<const engine::ModelRef> m_models;
  engine::Engine* m_engine{};
  std::set<engine::Key> m_pressed;
  std::vector<engine::Key> m_pressOrder;
  float m_targetFacing{};
  bool m_normalMapping{true};
  bool m_surfaceDetails{true};
  std::vector<Destructible> m_destructibles;
  ParticleSystem m_effects;
  LightRegistry m_lights;
  ParticleEmitter m_sawEmitter;
  ParticleEmitter m_chimneyEmitter;
  ParticleEmitter m_campfireSmoke;
  std::vector<ParticleEmitter> m_bleeding;
  std::size_t m_selectedLights{};
  int m_furnitureDestroyed{};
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
