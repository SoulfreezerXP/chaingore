#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "engine/CollisionHandler.h"
#include "engine/RenderQueue.h"

namespace game
{
// The owner supplies its pose. An attachment has no owning pointer.
class Attachment
{
public:
  explicit Attachment(glm::vec3 offset={}) : m_offset(offset) {}
  [[nodiscard]] auto worldPosition(glm::vec3 origin,float yaw) const -> glm::vec3;
private:
  glm::vec3 m_offset{};
};

enum class ParticleType : std::uint8_t
{
  Debris,
  Bone,
  Spark,
  Blood,
  Smoke
};

class ParticleSystem
{
public:
  auto clear() -> void;
  auto emit( ParticleType type, glm::vec3 position, int count, engine::MaterialID material = 1U,
             engine::ObjectId owner = 0 ) -> void;
  auto update(const engine::WorldRegistry& surfaces,float dt) -> void;
  auto draw( engine::RenderQueue& queue, const engine::WorldRegistry& surfaces,
             float alpha, engine::ObjectId hiddenOwner = 0 ) const -> void;
  auto removeUnsupported(const engine::WorldRegistry& surfaces,engine::ObjectId support) -> void;
  [[nodiscard]] auto particleCount() const -> std::size_t { return m_particles.size(); }
  [[nodiscard]] auto decalCount() const -> std::size_t
  {
    return m_decalCount;
  }
  [[nodiscard]] auto surfaceDecalCount() const -> std::size_t
  {
    return m_surfaceCount;
  }

private:
  struct Particle
  {
    glm::vec3 position{};
    glm::vec3 previous{};
    glm::vec3 velocity{};
    float lifetime{};
    float duration{};
    float size{};
    float spin{};
    engine::MaterialID material{};
    ParticleType type{};
    engine::ObjectId owner{};
  };
  struct Decal
  {
    // Surface-local position/normal if attached, world-space otherwise.
    glm::vec3 position{};
    glm::vec3 normal{0,0,1};
    float size{};
    float angle{};
    engine::MaterialID material{};
  };
  auto random() -> float;
  auto addDecal(const engine::WorldRegistry& surfaces,glm::vec3 position,glm::vec3 normal,
    engine::ObjectId support,float size,float spin) -> void;
  std::vector<Particle> m_particles;
  std::map<std::pair<int, int>, std::vector<Decal>> m_floor;
  std::map<engine::ObjectId, std::vector<Decal>> m_attached;
  std::size_t m_decalCount{};
  std::size_t m_surfaceCount{};
  std::uint32_t m_seed{468027U};
};

// Particles survive the emitter. Owners may attach, move or stop emitters independently.
class ParticleEmitter
{
public:
  explicit ParticleEmitter(ParticleType type=ParticleType::Debris,float rate=0.0F,float duration=-1.0F,
    glm::vec3 position={}) : m_type(type),m_position(position),m_rate(rate),m_remaining(duration) {}
  auto setOffset(glm::vec3 offset) -> void { m_attachment=Attachment{offset}; }
  auto setPose(glm::vec3 origin,float yaw) -> void;
  auto setOwner( engine::ObjectId owner ) -> void { m_owner = owner; }
  auto advance(ParticleSystem& system,float dt) -> void;
  [[nodiscard]] auto expired() const -> bool { return m_remaining==0.0F; }
private:
  ParticleType m_type{ParticleType::Debris};
  Attachment m_attachment{};
  glm::vec3 m_position{};
  float m_rate{};
  float m_remaining{-1.0F};
  float m_carry{};
  engine::ObjectId m_owner{};
};

// Separate sparse spatial index over light influence bounds, not movement colliders.
class LightRegistry
{
public:
  auto clear() -> void;
  auto set(engine::ObjectId id,glm::vec3 position,float radius,glm::vec4 colorStrength) -> void;
  auto erase(engine::ObjectId id) -> void;
  [[nodiscard]] auto contains( engine::ObjectId id ) const -> bool
  {
    return m_lights.contains( id );
  }
  [[nodiscard]] auto submit(engine::RenderQueue& queue,glm::vec3 cameraCenter) const -> std::size_t;

private:
  engine::WorldRegistry m_index;
  std::map<engine::ObjectId,engine::Light> m_lights;
};
} // namespace game
