#pragma once

#include <map>
#include <queue>

#include "engine/EventQueue.h"

namespace engine
{
using InputQueue = std::queue<Event>;

class InputProcessor
{
public:
  auto process( InputQueue& input, EventQueue& events ) -> void;

private:
  std::map<Key, bool> m_realKeyStates;
  std::map<Key, bool> m_virtualKeyStates;
};
}  // namespace engine
