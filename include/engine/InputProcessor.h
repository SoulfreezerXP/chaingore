#pragma once

#include <queue>

#include "engine/EventQueue.h"

namespace engine
{
using InputQueue = std::queue<Event>;

class InputProcessor
{
public:
  auto process( InputQueue& input, EventQueue& events ) const -> void;
};
}  // namespace engine
