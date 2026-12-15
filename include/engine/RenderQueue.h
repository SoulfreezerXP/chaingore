#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <glm/vec3.hpp>
#include <span>
#include <string_view>
#include <vector>

namespace engine
{
using FrameID = std::string_view;

enum class RenderLayerID : std::uint8_t
{
  World,
  Overlay
};

enum class RenderType : std::uint8_t
{
  Opaque,
  Transparent,
  Translucent
};

struct RenderQuad
{
  glm::dvec3 position{};
  double width{};
  double height{};
  double rotation{};
  FrameID frameId{};
  RenderType renderType{ RenderType::Opaque };
};

class RenderQueue
{
public:
  auto addQuad( RenderQuad quad, RenderLayerID layer = RenderLayerID::World )
      -> void
  {
    m_layers[ static_cast<std::size_t>( layer ) ].push_back( quad );
  }

  [[nodiscard]] auto getQuads( RenderLayerID layer ) const
      -> std::span<const RenderQuad>
  {
    return m_layers[ static_cast<std::size_t>( layer ) ];
  }

  auto clear() -> void
  {
    for ( auto& layer : m_layers )
    {
      layer.clear();
    }
  }

private:
  std::array<std::vector<RenderQuad>, 2> m_layers;
};
}  // namespace engine
