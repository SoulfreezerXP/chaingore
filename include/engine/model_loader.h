#pragma once

#include <filesystem>
#include <string_view>

#include "engine/model.h"

namespace engine
{
  class ModelLoader
  {
  public:
    explicit ModelLoader( std::filesystem::path rootDirectory );

    [[nodiscard]] auto load( std::string_view id ) const -> Model;
    auto save( const Model& model ) const -> void;

  private:
    std::filesystem::path m_rootDirectory;
  };
}  // namespace engine
