#pragma once

#include <cstdint>

namespace engine
{
  class Entity;

  enum class TriggerReason : std::uint8_t
  {
    Contact,
    Signal
  };

  struct TriggerEvent
  {
    // Non-null source, owned by the same level as the recipient.
    const Entity* m_source{};
    TriggerReason m_reason{ TriggerReason::Signal };
  };
}  // namespace engine
