#pragma once

#include <string_view>

#include "engine/model.h"

namespace engine
{
  class GlbLoader
  {
  public:
    [[nodiscard]] static auto load( std::string_view path ) -> Model;
  };
}  // namespace engine
