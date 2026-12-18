#pragma once

#include <cstddef>
#include <cstdint>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <map>
#include <memory>
#include <set>
#include <span>
#include <vector>

#include "engine/Camera3D.h"
#include "engine/ObjectId.h"
#include "engine/EventQueue.h"
#include "engine/GameInterface.h"
#include "engine/GameObject.h"
#include "engine/GameLevel.h"
#include "engine/Model3D.h"
#include "engine/RenderQueue.h"
#include "engine/TextureStore.h"
#include "game/Models.h"
#include "game/SceneEffects.h"

namespace game
{
class Game final : public engine::GameInterface
{
public:
  Game() = default;
  explicit Game( std::span<const engine::ModelRef> models )
      : m_models( models.begin(), models.end() )
  {
  }

  [[nodiscard]] auto loadAssets() -> bool;
  [[nodiscard]] auto textures() const -> const engine::TextureStore& { return m_textures; }
  [[nodiscard]] auto models() const -> const std::vector<engine::ModelRef>& { return m_models; }
  [[nodiscard]] auto surfaces() const -> const std::vector<engine::Material>& { return m_surfaces; }
  auto initialize( engine::Engine& engine ) -> void override;
  auto update( double deltaTime, engine::EventQueue& eventQueue )
      -> void override;
  auto draw( engine::RenderQueue& renderQueue ) -> void override;
  auto terminate() -> void override;

private:
  enum class DamageKind : std::uint8_t { Furniture, Wall, Glass, Lamp };
  struct DamageRules
  {
    DamageKind kind{ DamageKind::Furniture };
    std::size_t dependentStart{ static_cast<std::size_t>( -1 ) };
  };
  struct EnemyState
  {
    glm::vec2 patrol{};
    float phase{};
    bool alive{ true };
  };

  [[nodiscard]] auto player() -> engine::GameObject&;
  [[nodiscard]] auto player() const -> const engine::GameObject&;
  auto addDamageObject( engine::GameObject body, DamageRules rules,
                        glm::vec3 visualCenter, glm::vec3 visualExtent ) -> void;
  auto addPane( glm::vec3 position, glm::vec3 size ) -> void;
  auto reset() -> void;
  auto addWall( glm::vec2 start, glm::vec2 end, float bottom = 0.0F,
                float height = 2.8F ) -> void;
  auto addWindow() -> void;
  auto addLamp( engine::ObjectId id, glm::vec2 position ) -> void;
  auto drawOwner( engine::RenderQueue& queue, const engine::GameObject& body,
                  glm::vec2 camera ) const -> void;
  auto populateOutskirts( engine::ObjectId& nextId ) -> void;
  auto addTree( engine::ObjectId id, glm::vec2 position ) -> void;
  auto addShrub( engine::ObjectId id, glm::vec2 position ) -> void;
  auto addHouse( engine::ObjectId id, glm::vec2 center ) -> void;
  auto addLight( engine::ObjectId id, glm::vec3 position, float radius,
                 glm::vec4 color ) -> void;
  auto selectLights( engine::RenderQueue& queue ) -> void;
  auto createObject( engine::ObjectId id ) -> engine::GameObject&;
  std::shared_ptr<engine::GameLevel> m_level;
  engine::Camera3D m_camera;
  std::vector<engine::ObjectId> m_active;
  int m_lamps{};
  int m_enemyLights{};
  auto addFurniture( engine::ObjectId id, glm::vec2 pos, Model model,
                     float yaw ) -> void;
  auto random() -> float;
  auto registerColliders() -> void;
  auto moveActor( engine::ObjectId id, glm::vec2 step ) -> void;
  engine::ObjectId m_contact{};
  std::size_t m_shapeTests{};
  bool m_showColliders{};
  bool m_animationBlending{ true };
  auto cut( float angle ) -> void;

  auto loadSurfaces() -> bool;
  engine::TextureStore m_textures;
  std::vector<engine::ModelRef> m_models;
  std::vector<engine::Material> m_surfaces;
  engine::Engine* m_engine{};
  std::set<engine::Key> m_pressed;
  std::vector<engine::Key> m_pressOrder;
  float m_targetFacing{};
  bool m_normalMapping{ true };
  bool m_surfaceDetails{ true };
  std::map<engine::ObjectId, DamageRules> m_damageRules;
  std::map<Model, engine::FragmentLayoutRef> m_furnitureLayouts;
  ParticleSystem m_effects;
  ParticleEmitter m_sawEmitter;
  ParticleEmitter m_chimneyEmitter;
  ParticleEmitter m_campfireSmoke;
  std::vector<ParticleEmitter> m_bleeding;
  std::size_t m_selectedLights{};
  int m_furnitureDestroyed{};
  std::vector<EnemyState> m_enemies;
  int m_remaining{};
  float m_sawAngle{};
  float m_previousSawAngle{};
  float m_sawHeight{ .63F };
  float m_deploy{};
  int m_attacks{};
  float m_time{};
  float m_walk{};
  float m_sawLength{ 1.8F };
  int m_destroyed{};
  int m_reportTicks{};
  std::uint32_t m_seed{ 725719U };
  bool m_cutting{};
};
}  // namespace game
