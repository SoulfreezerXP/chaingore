#pragma once

#include <filesystem>
#include <string_view>

#include "engine/game/material.h"
#include "engine/game/model.h"
#include "engine/game/sound.h"
#include "engine/game/texture.h"

namespace engine::game
{
  class AssetManagerInterface;
}

namespace engine::tools
{
  class AssetLoader
  {
  public:
    explicit AssetLoader( std::filesystem::path rootDirectory );

    [[nodiscard]] auto hasModel( std::string_view name ) const -> bool;
    [[nodiscard]] auto hasMaterial( std::string_view name ) const -> bool;
    [[nodiscard]] auto hasTexture( std::string_view name ) const -> bool;

    [[nodiscard]] auto readModelData(
        std::string_view name, game::AssetManagerInterface& assetManager ) const
        -> game::Model::Data;

    [[nodiscard]] auto readMaterialData(
        std::string_view name, game::AssetManagerInterface& assetManager ) const
        -> game::Material::Data;
    [[nodiscard]] auto readTextureData( std::string_view name ) const
        -> game::Texture::Data;
    [[nodiscard]] auto readSoundData( std::string_view name ) const
        -> game::Sound::Data;

  private:
    std::filesystem::path m_rootDirectory;
  };
}  // namespace engine::tools
