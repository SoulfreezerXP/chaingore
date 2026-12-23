#pragma once

namespace engine::game
{
  struct Event;

  // Game code can consume events, but cannot modify or swap engine queues.
  class EventReader
  {
  public:
    virtual ~EventReader() = default;
    virtual auto pop( Event& event ) -> bool = 0;
  };
}  // namespace engine::game
