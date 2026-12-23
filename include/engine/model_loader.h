#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

#include "engine/game/material.h"
#include "engine/game/model.h"
#include "engine/game/texture.h"

namespace engine
{
  class ModelLoader
  {
  public:
    explicit ModelLoader( std::filesystem::path rootDirectory );

    [[nodiscard]] auto load( std::string_view id ) -> game::Model;
    auto save( const game::Model& model ) const -> void;

    [[nodiscard]] auto loadMaterial( std::string_view id )
        -> std::shared_ptr< const game::Material >;
    [[nodiscard]] auto loadTexture( std::string_view id )
        -> std::shared_ptr< const game::Texture >;
    auto saveMaterial( const game::Material& material ) const -> void;
    auto saveTexture( const game::Texture& texture ) const -> void;

  private:
    std::filesystem::path m_rootDirectory;
    std::unordered_map< std::string, std::weak_ptr< const game::Material > >
        m_materials;
    std::unordered_map< std::string, std::weak_ptr< const game::Texture > >
        m_textures;
  };
}  // namespace engine
