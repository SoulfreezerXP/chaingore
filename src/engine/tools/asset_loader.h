#pragma once

#include <filesystem>
#include <string_view>

#include "engine/game/material.h"
#include "engine/game/model.h"
#include "engine/game/texture.h"

namespace engine::game
{
  class AssetManagerInterface;
}

namespace engine::tools
{
  class AssetManager;

  class AssetLoader
  {
  public:
    [[nodiscard]] auto soundPath( std::string_view id ) const -> std::filesystem::path;
    [[nodiscard]] auto hasModel( std::string_view id ) const -> bool;
    [[nodiscard]] auto hasMaterial( std::string_view id ) const -> bool;
    [[nodiscard]] auto hasTexture( std::string_view id ) const -> bool;

    [[nodiscard]] auto loadModel(
        std::string_view id, game::AssetManagerInterface& assets ) const
        -> game::Model::Data;

    [[nodiscard]] auto loadMaterial(
        std::string_view id, game::AssetManagerInterface& assets ) const
        -> game::Material::Data;
    [[nodiscard]] auto loadTexture( std::string_view id ) const
        -> game::Texture::Data;

  private:
    friend class AssetManager;
    explicit AssetLoader( std::filesystem::path rootDirectory );

    std::filesystem::path m_rootDirectory;
  };
}  // namespace engine::tools
