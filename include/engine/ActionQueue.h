#pragma once

#include <cstddef>
#include <cstdint>
#include <queue>

#include <glm/vec2.hpp>

namespace engine
{
struct Command
{
  std::size_t objectId{};
  std::uint32_t action{};
  glm::dvec2 value{};
};

using ActionQueue = std::queue<Command>;
}  // namespace engine
