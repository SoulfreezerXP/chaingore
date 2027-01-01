#pragma once

#include <iosfwd>
#include <string_view>

#include "level_definition.h"

namespace chaingore
{
  [[nodiscard]] auto readLevel( std::istream& source ) -> LevelDefinition;
  [[nodiscard]] auto loadLevel( std::string_view name ) -> LevelDefinition;
}  // namespace chaingore
