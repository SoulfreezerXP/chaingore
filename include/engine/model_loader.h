#pragma once

#include <string_view>

#include "engine/model.h"

namespace engine
{
  class ModelLoader
  {
  public:
    [[nodiscard]] static auto load( std::string_view directory ) -> Model;
  };
}  // namespace engine
