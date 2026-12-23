#pragma once

#include <cstdint>

namespace engine::game
{
  class Entity;

  enum class TriggerType : std::uint8_t
  {
    Contact,
    Signal
  };

  // Non-owning source reference, valid during trigger delivery.
  struct Trigger
  {
    Entity* m_source;
    TriggerType m_type;
  };
}  // namespace engine::game
