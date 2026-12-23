#pragma once

#include <filesystem>
#include <string_view>

#include "engine/game/material.h"
#include "engine/game/model.h"
#include "engine/game/texture.h"

namespace engine::game
{
  class AssetManager;
}

namespace engine::assets
{
  class AssetSerializer
  {
  public:
    explicit AssetSerializer( std::filesystem::path rootDirectory );

    [[nodiscard]] auto hasModel( std::string_view id ) const -> bool;
    [[nodiscard]] auto hasMaterial( std::string_view id ) const -> bool;
    [[nodiscard]] auto hasTexture( std::string_view id ) const -> bool;

    [[nodiscard]] auto loadModel( std::string_view id, game::AssetManager& assets ) const
        -> game::Model::Data;
    auto saveModel( const game::Model& model ) const -> void;

    [[nodiscard]] auto loadMaterial( std::string_view id, game::AssetManager& assets ) const
        -> game::Material::Data;
    [[nodiscard]] auto loadTexture( std::string_view id ) const
        -> game::Texture::Data;
    auto saveMaterial( const game::Material& material ) const -> void;
    auto saveTexture( const game::Texture& texture ) const -> void;

  private:
    std::filesystem::path m_rootDirectory;
  };
}  // namespace engine::assets
