#pragma once

#include <array>
#include <cstdint>
#include <cstddef>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <string_view>
#include <vector>

namespace engine
{
using FrameID = std::string_view;
enum class RenderLayerID : std::uint8_t { World, Overlay };
enum class Mesh : std::uint8_t { Box, Sphere, Quad };
enum class Model : std::uint8_t { Tree, Stool, Couch, Bed, Cabinet, Table, Shrub, Grass, ActorTorso, ActorHead, ActorLeg, ActorBoot, ActorArm, ActorForearm, ActorHand, EnemyHead, SawHousing, SawBlade, SawTip, SawTooth, TableFragmentTop, TableFragmentLeg0, TableFragmentLeg1, TableFragmentLeg2, TableFragmentLeg3, CouchFragment0_0, CouchFragment0_1, CouchFragment0_2, CouchFragment0_3, CouchFragment1_0, CouchFragment2_0, CouchFragment2_1, CouchFragment3_0, CouchFragment3_1, CouchFragment4_0, CouchFragment4_1, BedFragment0_0, BedFragment0_1, BedFragment0_2, BedFragment0_3, BedFragment0_4, BedFragment0_5, BedFragment0_6, BedFragment1_0, BedFragment2_0, BedFragment2_1, CabinetFragment0_0, CabinetFragment0_1, CabinetFragment0_2, CabinetFragment0_3, CabinetFragment1_0, CabinetFragment1_1, CabinetFragment2_0, CabinetFragment2_1, StoolFragment0_0, StoolFragment0_1, StoolFragment0_2, StoolFragment0_3, StoolFragment0_4, StoolFragment0_5, StoolFragment0_6, Count };

struct Instance
{
  glm::vec3 position{};
  glm::vec3 scale{1.0F};
  glm::vec4 rotationMaterial{}; // yaw, pitch, roll, texture layer
  glm::vec4 color{1.0F};        // RGB and emission
};

inline constexpr std::size_t maxPointLights=12;

struct Light
{
  glm::vec4 positionRadius{};
  glm::vec4 colorStrength{};
};

class RenderQueue
{
public:
  auto add( Mesh mesh, const Instance& instance ) -> void
  {
    if ( mesh == Mesh::Box )
    {
      m_boxes.push_back( instance );
    }
    else if ( mesh == Mesh::Sphere )
    {
      m_spheres.push_back( instance );
    }
    else
    {
      m_quads.push_back( instance );
    }
  }

  auto addModel( Model model, const Instance& instance ) -> void
  {
    m_models.at(static_cast<std::size_t>(model)).push_back(instance);
  }
  [[nodiscard]] auto models( Model model ) const -> const std::vector<Instance>&
  {
    return m_models.at(static_cast<std::size_t>(model));
  }

  auto addTransparent(const Instance& instance) -> void { m_transparent.push_back(instance); }
  [[nodiscard]] auto transparent() const -> const std::vector<Instance>& { return m_transparent; }
  auto setAmbient(glm::vec3 color) -> void { m_ambient=color; }
  [[nodiscard]] auto ambient() const -> glm::vec3 { return m_ambient; }
  auto setLightCount(std::size_t count) -> void { m_lightCount=count; }
  [[nodiscard]] auto lightCount() const -> std::size_t { return m_lightCount; }
  auto setCamera( glm::vec3 target ) -> void { m_camera = target; }
  auto setNormalMapping( bool enabled ) -> void { m_normalMapping=enabled; }
  [[nodiscard]] auto normalMapping() const -> bool { return m_normalMapping; }
  auto setAlpha( float alpha ) -> void { m_alpha = alpha; }
  [[nodiscard]] auto alpha() const -> float { return m_alpha; }
  [[nodiscard]] auto camera() const -> glm::vec3 { return m_camera; }
  [[nodiscard]] auto boxes() const -> const std::vector<Instance>& { return m_boxes; }
  [[nodiscard]] auto spheres() const -> const std::vector<Instance>& { return m_spheres; }
  [[nodiscard]] auto quads() const -> const std::vector<Instance>& { return m_quads; }
  [[nodiscard]] auto lights() -> std::array<Light, maxPointLights>& { return m_lights; }
  [[nodiscard]] auto lights() const -> const std::array<Light, maxPointLights>& { return m_lights; }

  auto clear() -> void
  {
    m_boxes.clear();
    m_spheres.clear();
    m_quads.clear();
    m_transparent.clear();
    m_lightCount=0;
    for (auto& instances : m_models) instances.clear();
    m_lights = {};
  }

private:
  std::array<std::vector<Instance>, static_cast<std::size_t>(Model::Count)> m_models;
  std::vector<Instance> m_boxes;
  std::vector<Instance> m_spheres;
  std::vector<Instance> m_quads;
  std::array<Light, maxPointLights> m_lights{};
  std::vector<Instance> m_transparent;
  glm::vec3 m_ambient{.34F,.36F,.39F};
  std::size_t m_lightCount{};
  glm::vec3 m_camera{};
  float m_alpha{};
  bool m_normalMapping{true};
};
} // namespace engine
