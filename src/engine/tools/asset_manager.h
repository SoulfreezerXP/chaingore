#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>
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
#include "engine/game/sound.h"
#include "engine/game/texture.h"

namespace engine::tools
{
  // Only asset creation may grow storage. Last-owner deleters write into
  // existing slots. The engine drains the queue between submissions.
  struct ResourceReleaseQueue
  {
    using Release = std::pair< game::AssetType, game::AssetId >;

    auto reserveForAssets( std::size_t assetCount ) -> void
    {
      const auto required = m_writeIndex + assetCount;
      if ( m_slots.size() < required )
        m_slots.resize( required * 2 );
    }

    auto push( game::AssetType type, game::AssetId id ) noexcept -> void
    {
      m_slots[ m_writeIndex++ ] = { type, id };
    }

    [[nodiscard]] auto pop() noexcept -> std::optional< Release >
    {
      if ( m_readIndex == m_writeIndex )
        return std::nullopt;
      const auto release = m_slots[ m_readIndex++ ];
      if ( m_readIndex == m_writeIndex )
        m_readIndex = m_writeIndex = 0;
      return release;
    }

  private:
    std::vector< Release > m_slots;
    std::size_t m_readIndex{};
    std::size_t m_writeIndex{};
  };

  class AssetManager final : public game::AssetManagerInterface,
                             public game::AssetReaderInterface
  {
  public:
    using ResourceRegistrationCallback =
        std::function< void( game::AssetType, game::AssetId ) >;

    AssetManager( std::filesystem::path rootDirectory,
                  std::shared_ptr< ResourceReleaseQueue > releaseQueue,
                  ResourceRegistrationCallback onResourceRegistered = {} );
    ~AssetManager() override = default;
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
    [[nodiscard]] auto loadSound( std::string_view name )
        -> std::shared_ptr< const game::Sound > override;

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

    [[nodiscard]] auto model( game::AssetId modelId ) const
        -> const game::Model& override;
    [[nodiscard]] auto materialData( game::AssetId materialId ) const
        -> const game::Material::Data& override;
    [[nodiscard]] auto texture( game::AssetId textureId ) const
        -> const game::Texture& override;
    [[nodiscard]] auto sound( game::AssetId soundId ) const
        -> const game::Sound& override;

    auto registerLiveAssets() const -> void;
    [[nodiscard]] auto removeReleasedAsset( game::AssetType type,
                                            game::AssetId id ) -> bool;

  private:
    static auto buildModelData( game::ModelShape shape, glm::vec3 dimensions,
                                std::shared_ptr< const game::Material > material,
                                glm::vec3 surfaceUvExtents,
                                glm::vec3 maskUvExtents,
                                game::BoxUvRegion region )
        -> game::Model::Data;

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
                         const ResourceRegistrationCallback& notify ) const
          -> void;
      [[nodiscard]] auto size() const -> std::size_t
      {
        return m_entriesById.size();
      }

    private:
      struct Entry
      {
        std::string m_name;
        std::weak_ptr< const T > m_asset;
      };

      std::unordered_map< std::string, game::AssetId > m_idsByName;
      std::unordered_map< game::AssetId, Entry > m_entriesById;
    };

    template < typename T >
    auto store( Registry< T >& registry, game::AssetType type,
                const std::string& name, typename T::Data data )
        -> std::shared_ptr< const T >;

    AssetLoader m_assetLoader;
    std::shared_ptr< ResourceReleaseQueue > m_resourceReleaseQueue;
    ResourceRegistrationCallback m_onResourceRegistered;
    std::uint64_t m_nextAssetId{ 1 };
    Registry< game::Model > m_modelRegistry;
    Registry< game::Material > m_materialRegistry;
    Registry< game::Texture > m_textureRegistry;
    Registry< game::Sound > m_soundRegistry;
  };
}  // namespace engine::tools
