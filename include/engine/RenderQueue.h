#pragma once

#include <array>
#include <cstdint>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <string_view>
#include <vector>

namespace engine
{
using FrameID = std::string_view;
enum class RenderLayerID : std::uint8_t { World, Overlay };
enum class Mesh : std::uint8_t { Box, Sphere, Quad, Cutout };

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
    else if ( mesh == Mesh::Cutout )
    {
      m_cutouts.push_back( instance );
    }
    else
    {
      m_quads.push_back( instance );
    }
  }

  auto setCamera( glm::vec3 target ) -> void { m_camera = target; }
  auto setNormalMapping( bool enabled ) -> void { m_normalMapping = enabled; }
  [[nodiscard]] auto normalMapping() const -> bool { return m_normalMapping; }
  auto setAlpha( float alpha ) -> void { m_alpha = alpha; }
  [[nodiscard]] auto alpha() const -> float { return m_alpha; }
  [[nodiscard]] auto camera() const -> glm::vec3 { return m_camera; }
  [[nodiscard]] auto boxes() const -> const std::vector<Instance>& { return m_boxes; }
  [[nodiscard]] auto spheres() const -> const std::vector<Instance>& { return m_spheres; }
  [[nodiscard]] auto cutouts() const -> const std::vector<Instance>& { return m_cutouts; }
  [[nodiscard]] auto quads() const -> const std::vector<Instance>& { return m_quads; }
  [[nodiscard]] auto lights() -> std::array<Light, 4>& { return m_lights; }
  [[nodiscard]] auto lights() const -> const std::array<Light, 4>& { return m_lights; }

  auto clear() -> void
  {
    m_boxes.clear();
    m_spheres.clear();
    m_quads.clear();
    m_cutouts.clear();
    m_lights = {};
  }

private:
  std::vector<Instance> m_boxes;
  std::vector<Instance> m_spheres;
  std::vector<Instance> m_quads;
  std::vector<Instance> m_cutouts;
  bool m_normalMapping{true};
  std::array<Light, 4> m_lights{};
  glm::vec3 m_camera{};
  float m_alpha{};
};
} // namespace engine
