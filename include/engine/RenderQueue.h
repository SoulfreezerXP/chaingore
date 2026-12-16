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
enum class Model : std::uint8_t { Tree, Stool, Couch, Bed, Cabinet, Table, Shrub, Grass, ActorTorso, ActorHead, ActorLeg, ActorBoot, ActorArm, ActorForearm, ActorHand, EnemyHead, SawHousing, SawBlade, SawTip, SawTooth, TableFragmentTop, TableFragmentLeg0, TableFragmentLeg1, TableFragmentLeg2, TableFragmentLeg3, CouchFragment0_0, CouchFragment0_1, CouchFragment0_2, CouchFragment0_3, CouchFragment1_0, CouchFragment2_0, CouchFragment2_1, CouchFragment3_0, CouchFragment3_1, CouchFragment4_0, CouchFragment4_1, Count };

struct Instance
{
  glm::vec3 position{};
  glm::vec3 scale{1.0F};
  glm::vec4 rotationMaterial{}; // yaw, pitch, roll, texture layer
  glm::vec4 color{1.0F};        // RGB and emission
};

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

  auto setCamera( glm::vec3 target ) -> void { m_camera = target; }
  auto setNormalMapping( bool enabled ) -> void { m_normalMapping=enabled; }
  [[nodiscard]] auto normalMapping() const -> bool { return m_normalMapping; }
  auto setAlpha( float alpha ) -> void { m_alpha = alpha; }
  [[nodiscard]] auto alpha() const -> float { return m_alpha; }
  [[nodiscard]] auto camera() const -> glm::vec3 { return m_camera; }
  [[nodiscard]] auto boxes() const -> const std::vector<Instance>& { return m_boxes; }
  [[nodiscard]] auto spheres() const -> const std::vector<Instance>& { return m_spheres; }
  [[nodiscard]] auto quads() const -> const std::vector<Instance>& { return m_quads; }
  [[nodiscard]] auto lights() -> std::array<Light, 4>& { return m_lights; }
  [[nodiscard]] auto lights() const -> const std::array<Light, 4>& { return m_lights; }

  auto clear() -> void
  {
    m_boxes.clear();
    m_spheres.clear();
    m_quads.clear();
    for (auto& instances : m_models) instances.clear();
    m_lights = {};
  }

private:
  std::array<std::vector<Instance>, static_cast<std::size_t>(Model::Count)> m_models;
  std::vector<Instance> m_boxes;
  std::vector<Instance> m_spheres;
  std::vector<Instance> m_quads;
  std::array<Light, 4> m_lights{};
  glm::vec3 m_camera{};
  float m_alpha{};
  bool m_normalMapping{true};
};
} // namespace engine
