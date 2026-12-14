#pragma once

#include <cstddef>

#include <glm/vec3.hpp>

#include "engine/RenderQueue.h"

namespace engine
{
struct Command;

class GameObject
{
public:
  virtual ~GameObject() = default;
  auto getId() const -> std::size_t
  {
    return m_id;
  }

  virtual auto initialize() -> void = 0;
  virtual auto addCommand( const Command& command ) -> void = 0;
  virtual auto update( double deltaTime ) -> void = 0;
  virtual auto draw( RenderQueue& renderQueue ) -> void = 0;

protected:
  explicit GameObject( std::size_t id ) : m_id( id )
  {
  }

  glm::dvec3 m_position{};
  double m_width{};
  double m_height{};
  double m_rotation{};
  RenderLayerID m_renderLayerID{ RenderLayerID::World };

private:
  std::size_t m_id;
};
}  // namespace engine
