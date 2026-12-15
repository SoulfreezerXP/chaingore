#pragma once

#include <cstddef>
#include <cstdint>
#include <glm/vec2.hpp>
#include <queue>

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
