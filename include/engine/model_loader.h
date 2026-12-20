#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

#include "engine/material.h"
#include "engine/model.h"
#include "engine/texture.h"

namespace engine
{
  class ModelLoader
  {
  public:
    explicit ModelLoader( std::filesystem::path rootDirectory );

    [[nodiscard]] auto load( std::string_view id ) -> Model;
    auto save( const Model& model ) const -> void;

    [[nodiscard]] auto loadMaterial( std::string_view id )
        -> std::shared_ptr< const Material >;
    [[nodiscard]] auto loadTexture( std::string_view id )
        -> std::shared_ptr< const Texture >;
    auto saveMaterial( const Material& material ) const -> void;
    auto saveTexture( const Texture& texture ) const -> void;

  private:
    std::filesystem::path m_rootDirectory;
    std::unordered_map< std::string, std::weak_ptr< const Material > >
        m_materials;
    std::unordered_map< std::string, std::weak_ptr< const Texture > >
        m_textures;
  };
}  // namespace engine
