#pragma once

#include <filesystem>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

#include "engine/game/material.h"
#include "engine/game/model.h"
#include "engine/game/model_shape.h"
#include "engine/game/texture.h"

namespace engine
{
  class Engine;
}

namespace engine::game
{
  // One manager per engine. A load reuses the live asset with that type and ID.
  class AssetManager
  {
  public:
    AssetManager( const AssetManager& ) = delete;
    auto operator=( const AssetManager& ) -> AssetManager& = delete;
    AssetManager( AssetManager&& ) = delete;
    auto operator=( AssetManager&& ) -> AssetManager& = delete;

    [[nodiscard]] auto loadModel( std::string_view id )
        -> std::shared_ptr< const Model >;
    [[nodiscard]] auto loadMaterial( std::string_view id )
        -> std::shared_ptr< const Material >;
    [[nodiscard]] auto loadTexture( std::string_view id )
        -> std::shared_ptr< const Texture >;

    // Creation rejects live IDs and IDs reserved by files, regardless of load order.
    [[nodiscard]] auto createModel( std::string_view id, ModelShape shape,
                                    glm::vec3 dimensions,
                                    std::shared_ptr< const Material > material )
        -> std::shared_ptr< const Model >;
    [[nodiscard]] auto createMaterial( std::string_view id, Material::Data data )
        -> std::shared_ptr< const Material >;
    [[nodiscard]] auto createTexture( std::string_view id, Texture::Data data )
        -> std::shared_ptr< const Texture >;

  private:
    friend class engine::Engine;
    explicit AssetManager( std::filesystem::path rootDirectory );
    ~AssetManager() = default;

    static auto buildModelData( ModelShape shape, glm::vec3 dimensions,
                                std::shared_ptr< const Material > material )
        -> Model::Data;
    auto storeModel( const std::string& id, Model::Data data )
        -> std::shared_ptr< const Model >;
    auto storeMaterial( const std::string& id, Material::Data data )
        -> std::shared_ptr< const Material >;
    auto storeTexture( const std::string& id, Texture::Data data )
        -> std::shared_ptr< const Texture >;
    auto releaseModels() -> void;

    // Models live until shutdown. Materials and textures follow their owners.
    std::filesystem::path m_rootDirectory;
    std::unordered_map< std::string, std::shared_ptr< const Model > > m_models;
    std::unordered_map< std::string, std::weak_ptr< const Material > > m_materials;
    std::unordered_map< std::string, std::weak_ptr< const Texture > > m_textures;
  };
}  // namespace engine::game
