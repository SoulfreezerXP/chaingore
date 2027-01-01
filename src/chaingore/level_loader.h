#pragma once

#include <iosfwd>
#include <string>
#include <string_view>
#include <vector>

#include "level_definition.h"

namespace chaingore
{
  struct LevelEntry
  {
    std::string m_folder, m_name, m_type;
  };
  [[nodiscard]] auto availableLevels() -> std::vector< LevelEntry >;
  [[nodiscard]] auto readLevel( std::istream& source ) -> LevelDefinition;
  [[nodiscard]] auto loadLevel( std::string_view name ) -> LevelDefinition;
}  // namespace chaingore
