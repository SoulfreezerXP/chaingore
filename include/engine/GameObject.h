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
  [[nodiscard]] auto getId() const -> std::size_t
  {
    return m_id;
  }

  virtual auto initialize() -> void = 0;
  virtual auto addCommand( const Command& command ) -> void = 0;
  virtual auto update( double deltaTime ) -> void = 0;
  virtual auto draw( RenderQueue& renderQueue, double alpha ) -> void = 0;

  auto savePreviousPosition() -> void
  {
    m_previousPosition = m_position;
  }

protected:
  explicit GameObject( std::size_t id ) : m_id( id )
  {
  }

  [[nodiscard]] auto getPosition() const -> const glm::dvec3&
  {
    return m_position;
  }

  [[nodiscard]] auto getRenderPosition( double alpha ) const -> glm::dvec3
  {
    return m_previousPosition + ( m_position - m_previousPosition ) * alpha;
  }

  auto setPosition( const glm::dvec3& position ) -> void
  {
    m_position = position;
  }

  [[nodiscard]] auto getWidth() const -> double
  {
    return m_width;
  }

  [[nodiscard]] auto getHeight() const -> double
  {
    return m_height;
  }

  auto setWidth( double width ) -> void
  {
    m_width = width;
  }

  auto setHeight( double height ) -> void
  {
    m_height = height;
  }

  [[nodiscard]] auto getRotation() const -> double
  {
    return m_rotation;
  }

  auto setRotation( double rotation ) -> void
  {
    m_rotation = rotation;
  }

  [[nodiscard]] auto getRenderLayerId() const -> RenderLayerID
  {
    return m_renderLayerID;
  }

private:
  glm::dvec3 m_position{};
  glm::dvec3 m_previousPosition{};
  double m_width{};
  double m_height{};
  double m_rotation{};
  RenderLayerID m_renderLayerID{ RenderLayerID::World };

  std::size_t m_id;
};
}  // namespace engine
