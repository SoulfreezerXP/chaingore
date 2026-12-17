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
enum class Mesh : std::uint8_t { Box, Sphere, Quad, Particle };
enum class Model : std::uint8_t { Tree, Stool, Couch, Bed, Cabinet, Table, Shrub, Grass, ActorTorso, ActorHead, ActorLeg, ActorBoot, ActorArm, ActorForearm, ActorHand, EnemyHead, SawHousing, SawBlade, SawTip, SawTooth, TableFragmentTop, TableFragmentLeg0, TableFragmentLeg1, TableFragmentLeg2, TableFragmentLeg3, CouchFragment0_0, CouchFragment0_1, CouchFragment0_2, CouchFragment0_3, CouchFragment1_0, CouchFragment2_0, CouchFragment2_1, CouchFragment3_0, CouchFragment3_1, CouchFragment4_0, CouchFragment4_1, BedFragment0_0, BedFragment0_1, BedFragment0_2, BedFragment0_3, BedFragment0_4, BedFragment0_5, BedFragment0_6, BedFragment1_0, BedFragment2_0, BedFragment2_1, CabinetFragment0_0, CabinetFragment0_1, CabinetFragment0_2, CabinetFragment0_3, CabinetFragment1_0, CabinetFragment1_1, CabinetFragment2_0, CabinetFragment2_1, StoolFragment0_0, StoolFragment0_1, StoolFragment0_2, StoolFragment0_3, StoolFragment0_4, StoolFragment0_5, StoolFragment0_6, ImportedPlayer, ImportedSaw, Count };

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

struct OpaqueInstances
{
  std::array<std::vector<Instance>, static_cast<std::size_t>( Model::Count )>
      models;
  std::vector<Instance> boxes;
  std::vector<Instance> spheres;
};

class RenderQueue
{
public:
  auto setShadowOnly( bool enabled ) -> void
  {
    m_shadowOnly = enabled;
  }
  [[nodiscard]] auto visible() const -> const OpaqueInstances&
  {
    return m_visible;
  }
  [[nodiscard]] auto shadowCasters() const -> const OpaqueInstances&
  {
    return m_casters;
  }
  auto add( Mesh mesh, const Instance& instance ) -> void
  {
    if ( mesh == Mesh::Box )
    {
      opaque().boxes.push_back( instance );
    }
    else if ( mesh == Mesh::Sphere )
    {
      opaque().spheres.push_back( instance );
    }
    else if ( mesh == Mesh::Particle )
    {
      if ( !m_shadowOnly ) m_particles.push_back( instance );
    }
    else
    {
      if ( !m_shadowOnly ) m_quads.push_back( instance );
    }
  }

  auto addModel( Model model, const Instance& instance ) -> void
  {
    opaque()
        .models.at( static_cast<std::size_t>( model ) )
        .push_back( instance );
  }
  [[nodiscard]] auto models( Model model ) const -> const std::vector<Instance>&
  {
    return m_visible.models.at( static_cast<std::size_t>( model ) );
  }

  auto addTransparent( const Instance& instance ) -> void
  {
    if ( !m_shadowOnly ) m_transparent.push_back( instance );
  }
  [[nodiscard]] auto transparent() const -> const std::vector<Instance>& { return m_transparent; }
  auto setAmbient(glm::vec3 color) -> void { m_ambient=color; }
  [[nodiscard]] auto ambient() const -> glm::vec3 { return m_ambient; }
  auto setLightCount(std::size_t count) -> void { m_lightCount=count; }
  [[nodiscard]] auto lightCount() const -> std::size_t { return m_lightCount; }
  auto setViewport( int width, int height ) -> void
  {
    if ( width > 0 && height > 0 )
    {
      m_width = width;
      m_height = height;
    }
  }
  [[nodiscard]] auto width() const -> int
  {
    return m_width;
  }
  [[nodiscard]] auto height() const -> int
  {
    return m_height;
  }
  [[nodiscard]] auto aspectRatio() const -> float
  {
    return static_cast<float>( m_width ) / static_cast<float>( m_height );
  }
  [[nodiscard]] auto particles() const -> const std::vector<Instance>&
  {
    return m_particles;
  }
  auto setCamera( glm::vec3 target ) -> void { m_camera = target; }
  auto setNormalMapping( bool enabled ) -> void { m_normalMapping=enabled; }
  [[nodiscard]] auto normalMapping() const -> bool { return m_normalMapping; }
  auto setAlpha( float alpha ) -> void { m_alpha = alpha; }
  [[nodiscard]] auto alpha() const -> float { return m_alpha; }
  [[nodiscard]] auto camera() const -> glm::vec3 { return m_camera; }
  [[nodiscard]] auto boxes() const -> const std::vector<Instance>&
  {
    return m_visible.boxes;
  }
  [[nodiscard]] auto spheres() const -> const std::vector<Instance>&
  {
    return m_visible.spheres;
  }
  [[nodiscard]] auto quads() const -> const std::vector<Instance>& { return m_quads; }
  [[nodiscard]] auto lights() -> std::array<Light, maxPointLights>& { return m_lights; }
  [[nodiscard]] auto lights() const -> const std::array<Light, maxPointLights>& { return m_lights; }

  auto clear() -> void
  {
    for ( auto* batch : { &m_visible, &m_casters } )
    {
      batch->boxes.clear();
      batch->spheres.clear();
      for ( auto& instances : batch->models ) instances.clear();
    }
    m_shadowOnly = false;
    m_quads.clear();
    m_particles.clear();
    m_transparent.clear();
    m_lightCount=0;
    m_lights = {};
  }

private:
  auto opaque() -> OpaqueInstances&
  {
    return m_shadowOnly ? m_casters : m_visible;
  }
  OpaqueInstances m_visible;
  OpaqueInstances m_casters;
  bool m_shadowOnly{};
  std::vector<Instance> m_quads;
  std::vector<Instance> m_particles;
  std::array<Light, maxPointLights> m_lights{};
  std::vector<Instance> m_transparent;
  glm::vec3 m_ambient{.34F,.36F,.39F};
  std::size_t m_lightCount{};
  glm::vec3 m_camera{};
  int m_width{ 1024 };
  int m_height{ 768 };
  float m_alpha{};
  bool m_normalMapping{true};
};
} // namespace engine
