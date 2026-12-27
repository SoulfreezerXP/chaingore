#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "asset_loader.h"
#include "engine/game/asset_id.h"
#include "engine/game/asset_manager_interface.h"
#include "engine/game/asset_reader_interface.h"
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
  // Allocate slots only when assets are created. A last-owner deleter
  // must be able to append its ID without allocating or calling a renderer.
  struct ResourceReleaseQueue
  {
    std::vector< std::pair< game::AssetType, game::AssetId > > m_slots;
    std::size_t m_count{};
  };

  class AssetManager final : public game::AssetManagerInterface,
                             public game::AssetReaderInterface
  {
  public:
    AssetManager( const AssetManager& ) = delete;
    auto operator=( const AssetManager& ) -> AssetManager& = delete;
    AssetManager( AssetManager&& ) = delete;
    auto operator=( AssetManager&& ) -> AssetManager& = delete;

    [[nodiscard]] auto loadModel( std::string_view name )
        -> std::shared_ptr< const game::Model > override;
    [[nodiscard]] auto loadMaterial( std::string_view name )
        -> std::shared_ptr< const game::Material > override;
    [[nodiscard]] auto loadTexture( std::string_view name )
        -> std::shared_ptr< const game::Texture > override;

    [[nodiscard]] auto createModel(
        std::string_view name, game::ModelShape shape, glm::vec3 dimensions,
        std::shared_ptr< const game::Material > material,
        glm::vec3 surfaceUvExtents, glm::vec3 maskUvExtents,
        game::BoxUvRegion region = {} )
        -> std::shared_ptr< const game::Model > override;
    [[nodiscard]] auto createMaterial( std::string_view name,
                                       game::Material::Data data )
        -> std::shared_ptr< const game::Material > override;
    [[nodiscard]] auto createTexture( std::string_view name,
                                      game::Texture::Data data )
        -> std::shared_ptr< const game::Texture > override;

    [[nodiscard]] auto model( game::AssetId id ) const
        -> const game::Model& override;
    [[nodiscard]] auto material( game::AssetId id ) const
        -> const game::Material::Data& override;
    [[nodiscard]] auto texture( game::AssetId id ) const
        -> const game::Texture::Data& override;

  private:
    friend class engine::Engine;
    using Registration =
        std::function< void( game::AssetType, game::AssetId ) >;
    AssetManager( std::filesystem::path rootDirectory,
                  std::shared_ptr< ResourceReleaseQueue > releases,
                  Registration onRegister );
    ~AssetManager() override = default;

    static auto buildModelData( game::ModelShape shape, glm::vec3 dimensions,
                                std::shared_ptr< const game::Material > material,
                                glm::vec3 surfaceUvExtents,
                                glm::vec3 maskUvExtents,
                                game::BoxUvRegion region )
        -> game::Model::Data;

    auto registerLiveAssets() const -> void;

    template < typename T >
    class Registry
    {
    public:
      [[nodiscard]] auto find( const std::string& name ) const
          -> std::shared_ptr< const T >;
      [[nodiscard]] auto get( game::AssetId id ) const -> const T&;
      auto remove( game::AssetId id ) -> bool;
      auto insert( const std::string& name,
                   const std::shared_ptr< const T >& asset ) -> void;
      auto registerLive( game::AssetType type,
                         const Registration& notify ) const -> void;
      [[nodiscard]] auto size() const -> std::size_t
      {
        return m_entries.size();
      }

    private:
      struct Entry
      {
        std::string m_name;
        std::weak_ptr< const T > m_asset;
      };

      std::unordered_map< std::string, game::AssetId > m_names;
      std::unordered_map< game::AssetId, Entry > m_entries;
    };

    template < typename T >
    auto store( Registry< T >& registry, game::AssetType type,
                const std::string& name, typename T::Data data )
        -> std::shared_ptr< const T >;
    auto remove( game::AssetType type, game::AssetId id ) -> bool;

    AssetLoader m_loader;
    std::shared_ptr< ResourceReleaseQueue > m_releases;
    Registration m_onRegister;
    std::uint64_t m_nextId{ 1 };
    Registry< game::Model > m_models;
    Registry< game::Material > m_materials;
    Registry< game::Texture > m_textures;
  };
}  // namespace engine::tools
