#pragma once

#include <cstdint>

namespace engine::game
{
  class Entity;

  enum class TriggerType : std::uint8_t
  {
    Contact, // Blocking shapes touch; movement does not enter the obstacle.
    Signal,  // Explicit notification independent of collision shapes.
    Enter,   // Non-blocking shapes begin to overlap in volume.
    Exit     // Non-blocking shapes cease to overlap in volume.
  };

  // Non-owning source reference, valid during trigger delivery.
  struct Trigger
  {
    Entity* m_source;
    TriggerType m_type;
  };
}  // namespace engine::game
