#pragma once

namespace engine::renderer
{
  struct CollisionDebug
  {
    bool m_maximum{};
    bool m_current{};
    bool m_natural{};
    bool m_mesh{};
  };

  [[nodiscard]] inline auto anyEnabled( const CollisionDebug& layers ) -> bool
  {
    return layers.m_maximum || layers.m_current || layers.m_natural ||
           layers.m_mesh;
  }
}  // namespace engine::renderer
