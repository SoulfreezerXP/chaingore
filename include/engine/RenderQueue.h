#pragma once

#include <array>
#include <cstdint>
#include <cstddef>
#include <glm/vec3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>
#include <map>
#include <memory>
#include <vector>

#include "engine/Camera3D.h"
#include "engine/Model3D.h"

namespace engine
{
enum class Mesh : std::uint8_t { Box, Sphere, Quad, Particle };
using ModelID = std::size_t;

struct Instance
{
  glm::vec3 position{};
  glm::vec3 scale{1.0F};
  glm::vec3 rotation{}; // yaw, pitch, roll
  MaterialID material{};
  glm::vec4 color{1.0F};        // RGB and emission
  glm::mat4 world{0.F}; // Affine instance when world[3].w is one
  std::shared_ptr<const std::vector<glm::mat4>> skinPose{};
};

inline constexpr std::size_t maxPointLights=12;

struct Light
{
  glm::vec4 positionRadius{};
  glm::vec4 colorStrength{};
};

using PrimitiveBatches = std::map<MaterialID, std::vector<Instance>>;

struct OpaqueInstances
{
  std::vector<std::vector<Instance>> models;
  PrimitiveBatches boxes;
  PrimitiveBatches spheres;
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
      opaque().boxes[ instance.material ].push_back( instance );
    }
    else if ( mesh == Mesh::Sphere )
    {
      opaque().spheres[ instance.material ].push_back( instance );
    }
    else if ( mesh == Mesh::Particle )
    {
      if ( !m_shadowOnly ) m_particles[ instance.material ].push_back( instance );
    }
    else
    {
      if ( !m_shadowOnly ) m_quads.push_back( instance );
    }
  }

  auto addModel( ModelID model, const Instance& instance ) -> void
  {
    auto& models = opaque().models;
    if ( model >= models.size() ) models.resize( model + 1U );
    models.at( model ).push_back( instance );
  }
  [[nodiscard]] auto models( ModelID model ) const -> const std::vector<Instance>&
  {
    static const std::vector<Instance> empty;
    return model < m_visible.models.size() ? m_visible.models.at( model ) : empty;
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
  [[nodiscard]] auto particles() const -> const PrimitiveBatches&
  {
    return m_particles;
  }
  [[nodiscard]] auto particleCount() const -> std::size_t
  {
    std::size_t count = 0;
    for ( const auto& entry : m_particles ) count += entry.second.size();
    return count;
  }
  auto setCamera( const Camera3D& camera ) -> void { m_camera = camera; }
  auto setNormalMapping( bool enabled ) -> void { m_normalMapping=enabled; }
  [[nodiscard]] auto normalMapping() const -> bool { return m_normalMapping; }
  auto setAlpha( float alpha ) -> void { m_alpha = alpha; }
  [[nodiscard]] auto alpha() const -> float { return m_alpha; }
  [[nodiscard]] auto camera() const -> const Camera3D& { return m_camera; }
  [[nodiscard]] auto boxes() const -> const PrimitiveBatches&
  {
    return m_visible.boxes;
  }
  [[nodiscard]] auto spheres() const -> const PrimitiveBatches&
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
      for ( auto& entry : batch->boxes ) entry.second.clear();
      for ( auto& entry : batch->spheres ) entry.second.clear();
      for ( auto& instances : batch->models ) instances.clear();
    }
    m_shadowOnly = false;
    m_quads.clear();
    for ( auto& entry : m_particles ) entry.second.clear();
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
  PrimitiveBatches m_particles;
  std::array<Light, maxPointLights> m_lights{};
  std::vector<Instance> m_transparent;
  glm::vec3 m_ambient{.34F,.36F,.39F};
  std::size_t m_lightCount{};
  Camera3D m_camera;
  int m_width{ 1024 };
  int m_height{ 768 };
  float m_alpha{};
  bool m_normalMapping{true};
};
} // namespace engine
