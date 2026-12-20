#pragma once

#include <cstdint>

namespace engine
{
  struct CollisionShape;

  enum class DestructionType : std::uint8_t
  {
    Contour,
    Compound,
    Skeletal,
    Shatter,
    Component
  };

  class Destructible
  {
  public:
    virtual ~Destructible() = 0;

    [[nodiscard]] virtual auto destructionType() const
        -> DestructionType = 0;

    // The box center (m_offset) and rotation are in world coordinates.
    // Returns true if the object's destruction state changed.
    virtual auto destroy( const CollisionShape& worldArea ) -> bool = 0;
  };
}  // namespace engine
