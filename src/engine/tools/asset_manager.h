#pragma once

#include <filesystem>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

#include "asset_loader.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/material.h"
#include "engine/game/mesh.h"
#include "engine/game/model.h"
#include "engine/game/model_shape.h"
#include "engine/game/texture.h"

namespace engine
{
  class Engine;
}

namespace engine::tools
{
  class AssetManager final : public game::AssetManagerInterface
  {
  public:
    AssetManager( const AssetManager& ) = delete;
    auto operator=( const AssetManager& ) -> AssetManager& = delete;
    AssetManager( AssetManager&& ) = delete;
    auto operator=( AssetManager&& ) -> AssetManager& = delete;

    [[nodiscard]] auto loadModel( std::string_view id )
        -> std::shared_ptr< const game::Model > override;
    [[nodiscard]] auto loadMaterial( std::string_view id )
        -> std::shared_ptr< const game::Material > override;
    [[nodiscard]] auto loadTexture( std::string_view id )
        -> std::shared_ptr< const game::Texture > override;

    [[nodiscard]] auto createModel( std::string_view id, game::ModelShape shape,
                                    glm::vec3 dimensions,
                                    std::shared_ptr< const game::Material > material,
                                    glm::vec3 surfaceUvExtents,
                                    glm::vec3 maskUvExtents,
                                    game::BoxUvRegion region = {} )
        -> std::shared_ptr< const game::Model > override;
    [[nodiscard]] auto createMaterial( std::string_view id,
                                       game::Material::Data data )
        -> std::shared_ptr< const game::Material > override;
    [[nodiscard]] auto createTexture( std::string_view id,
                                      game::Texture::Data data )
        -> std::shared_ptr< const game::Texture > override;

  private:
    friend class engine::Engine;
    explicit AssetManager( std::filesystem::path rootDirectory );
    ~AssetManager() override = default;

    static auto buildModelData( game::ModelShape shape, glm::vec3 dimensions,
                                std::shared_ptr< const game::Material > material,
                                glm::vec3 surfaceUvExtents,
                                glm::vec3 maskUvExtents,
                                game::BoxUvRegion region )
        -> game::Model::Data;
    auto storeModel( const std::string& id, game::Model::Data data )
        -> std::shared_ptr< const game::Model >;
    auto storeMaterial( const std::string& id, game::Material::Data data )
        -> std::shared_ptr< const game::Material >;
    auto storeTexture( const std::string& id, game::Texture::Data data )
        -> std::shared_ptr< const game::Texture >;
    auto releaseModels() -> void;

    // Models live until shutdown. Materials and textures follow their owners.
    AssetLoader m_loader;
    std::unordered_map< std::string, std::shared_ptr< const game::Model > > m_models;
    std::unordered_map< std::string, std::weak_ptr< const game::Material > > m_materials;
    std::unordered_map< std::string, std::weak_ptr< const game::Texture > > m_textures;
  };
}  // namespace engine::tools
