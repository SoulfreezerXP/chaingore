#pragma once

#include <cstdint>
#include <queue>

namespace engine
{
enum class Event : std::uint8_t
{
  Escape
};

class EventQueue
{
public:
  auto push( Event event ) -> void;
  auto pop( Event& event ) -> bool;
  auto beginTick() -> void;

private:
  std::queue<Event> m_current;
  std::queue<Event> m_pending;
};
}  // namespace engine
