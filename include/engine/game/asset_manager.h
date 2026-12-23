#pragma once

#include <filesystem>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

#include "engine/game/model_shape.h"

namespace engine
{
  class Engine;
}

namespace engine::game
{
  struct Material;
  struct Model;
  class Texture;

  class AssetManager
  {
  public:
    explicit AssetManager( std::filesystem::path rootDirectory );

    AssetManager( const AssetManager& ) = delete;
    auto operator=( const AssetManager& ) -> AssetManager& = delete;
    AssetManager( AssetManager&& ) = delete;
    auto operator=( AssetManager&& ) -> AssetManager& = delete;
    ~AssetManager() = default;

    [[nodiscard]] auto loadModel( std::string_view id ) -> std::shared_ptr< const Model >;
    [[nodiscard]] auto loadMaterial( std::string_view id ) -> std::shared_ptr< const Material >;
    [[nodiscard]] auto loadTexture( std::string_view id ) -> std::shared_ptr< const Texture >;

    // Generated and loaded models share one ID space. Duplicate creation throws.
    [[nodiscard]] auto createModel( std::string_view id, ModelShape shape,
                                    glm::vec3 dimensions,
                                    std::shared_ptr< const Material > material )
        -> std::shared_ptr< const Model >;

  private:
    friend class engine::Engine;
    auto releaseModels() -> void;

    std::filesystem::path m_rootDirectory;
    std::unordered_map< std::string, std::shared_ptr< const Model > > m_models;
    std::unordered_map< std::string, std::weak_ptr< const Material > > m_materials;
    std::unordered_map< std::string, std::weak_ptr< const Texture > > m_textures;
  };
}  // namespace engine::game
