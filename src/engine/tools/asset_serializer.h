#pragma once

#include <filesystem>
#include <memory>
#include <string_view>

#include "engine/game/material.h"
#include "engine/game/model.h"
#include "engine/game/texture.h"

namespace engine::game
{
  class AssetManager;
}

namespace engine::tools
{
  class AssetSerializer
  {
  public:
    explicit AssetSerializer( std::filesystem::path rootDirectory );

    [[nodiscard]] auto loadModel( std::string_view id, game::AssetManager& assets ) const -> game::Model;
    auto saveModel( const game::Model& model ) const -> void;

    [[nodiscard]] auto loadMaterial( std::string_view id, game::AssetManager& assets ) const
        -> std::shared_ptr< const game::Material >;
    [[nodiscard]] auto loadTexture( std::string_view id ) const
        -> std::shared_ptr< const game::Texture >;
    auto saveMaterial( const game::Material& material ) const -> void;
    auto saveTexture( const game::Texture& texture ) const -> void;

  private:
    std::filesystem::path m_rootDirectory;
  };
}  // namespace engine::tools
