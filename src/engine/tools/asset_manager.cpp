#include "asset_manager.h"

#include <filesystem>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "engine/game/asset_id.h"
#include "engine/game/material.h"
#include "engine/game/mesh.h"
#include "engine/game/model.h"
#include "engine/game/model_shape.h"
#include "engine/game/sound.h"
#include "engine/game/texture.h"

namespace engine::tools
{
  AssetManager::AssetManager(
      std::filesystem::path rootDirectory,
      std::shared_ptr< ResourceReleaseQueue > releaseQueue,
      Registration onResourceRegistered )
      : m_assetLoader{ std::move( rootDirectory ) },
        m_resourceReleaseQueue{ std::move( releaseQueue ) },
        m_onResourceRegistered{ std::move( onResourceRegistered ) }
  {
    if ( !m_resourceReleaseQueue )
      throw std::invalid_argument( "AssetManager requires a release queue" );
  }

  template < typename T >
  auto AssetManager::Registry< T >::insert(
      const std::string& name, const std::shared_ptr< const T >& asset ) -> void
  {
    m_entriesById.emplace( asset->id(), Entry{ name, asset } );
    m_idsByName.insert_or_assign( name, asset->id() );
  }

  template < typename T >
  auto AssetManager::Registry< T >::registerLive(
      game::AssetType type, const Registration& notify ) const -> void
  {
    for ( const auto& [ id, entry ] : m_entriesById )
      if ( !entry.m_asset.expired() )
        notify( type, id );
  }

  auto AssetManager::registerLiveAssets() const -> void
  {
    if ( !m_onResourceRegistered )
      return;
    // A renderer may be attached after preloading or on a later run.
    m_textureRegistry.registerLive( game::AssetType::Texture,
                                    m_onResourceRegistered );
    m_materialRegistry.registerLive( game::AssetType::Material,
                                     m_onResourceRegistered );
    m_modelRegistry.registerLive( game::AssetType::Model,
                                  m_onResourceRegistered );
    m_soundRegistry.registerLive( game::AssetType::Sound,
                                  m_onResourceRegistered );
  }

  template < typename T >
  auto AssetManager::Registry< T >::find( const std::string& name ) const
      -> std::shared_ptr< const T >
  {
    const auto it = m_idsByName.find( name );
    return it == m_idsByName.end()
               ? nullptr
               : m_entriesById.at( it->second ).m_asset.lock();
  }

  template < typename T >
  auto AssetManager::Registry< T >::get( game::AssetId id ) const -> const T&
  {
    // In the single-threaded loop the caller's live submission (or the
    // registration call itself) owns the asset throughout this borrow.
    const auto asset = m_entriesById.at( id ).m_asset.lock();
    if ( !asset )
      throw std::logic_error( "Expired asset ID" );
    return *asset;
  }

  template < typename T >
  auto AssetManager::Registry< T >::remove( game::AssetId id ) -> bool
  {
    const auto entry = m_entriesById.find( id );
    if ( entry == m_entriesById.end() || !entry->second.m_asset.expired() )
      return false;
    // A name can be loaded again before the previous release is delivered.
    const auto name = m_idsByName.find( entry->second.m_name );
    if ( name != m_idsByName.end() && name->second == id )
      m_idsByName.erase( name );
    m_entriesById.erase( entry );
    return true;
  }

  template < typename T >
  auto AssetManager::store( Registry< T >& registry, game::AssetType type,
                            const std::string& name, T::Data data )
      -> std::shared_ptr< const T >
  {
    if ( m_nextAssetId == 0 )
      throw std::overflow_error( "Asset IDs exhausted" );
    const game::AssetId id{ m_nextAssetId++ };

    // Reserve on creation so even a cascade of last-owner releases never
    // allocates in a deleter. External owners may outlive the engine.
    const auto required = m_modelRegistry.size() + m_materialRegistry.size() +
                          m_textureRegistry.size() + m_soundRegistry.size() +
                          m_resourceReleaseQueue->m_pendingCount + 1;
    if ( m_resourceReleaseQueue->m_slots.size() < required )
      m_resourceReleaseQueue->m_slots.resize( required * 2 );
    const auto release = [ queue = std::weak_ptr{ m_resourceReleaseQueue },
                           type, id ]( const T* asset ) noexcept -> void
    {
      if ( const auto pending = queue.lock() )
        pending->m_slots[ pending->m_pendingCount++ ] = { type, id };
      delete asset;
    };
    std::shared_ptr< const T > asset{ new T{ id, std::move( data ) }, release };
    registry.insert( name, asset );
    if ( m_onResourceRegistered )
      m_onResourceRegistered( type, id );
    return asset;
  }

  auto AssetManager::removeReleasedAsset( game::AssetType type,
                                          game::AssetId id ) -> bool
  {
    switch ( type )
    {
      case game::AssetType::Model:
        return m_modelRegistry.remove( id );
      case game::AssetType::Material:
        return m_materialRegistry.remove( id );
      case game::AssetType::Texture:
        return m_textureRegistry.remove( id );
      case game::AssetType::Sound:
        return m_soundRegistry.remove( id );
    }
    throw std::logic_error( "Unknown asset type" );
  }

  auto AssetManager::model( game::AssetId modelId ) const -> const game::Model&
  {
    return m_modelRegistry.get( modelId );
  }

  auto AssetManager::materialData( game::AssetId materialId ) const
      -> const game::Material::Data&
  {
    return m_materialRegistry.get( materialId ).data();
  }

  auto AssetManager::texture( game::AssetId textureId ) const -> const game::Texture&
  {
    return m_textureRegistry.get( textureId );
  }

  auto AssetManager::sound( game::AssetId soundId ) const -> const game::Sound&
  {
    return m_soundRegistry.get( soundId );
  }

  auto AssetManager::loadSound( std::string_view name )
      -> std::shared_ptr< const game::Sound >
  {
    const std::string key{ name };
    if ( auto live = m_soundRegistry.find( key ) )
      return live;
    return store( m_soundRegistry, game::AssetType::Sound, key,
                  m_assetLoader.readSoundData( key ) );
  }

  auto AssetManager::loadModel( std::string_view name )
      -> std::shared_ptr< const game::Model >
  {
    const std::string key{ name };
    if ( auto live = m_modelRegistry.find( key ) )
      return live;
    return store( m_modelRegistry, game::AssetType::Model, key,
                  m_assetLoader.readModelData( key, *this ) );
  }

  auto AssetManager::createModel(
      std::string_view name, game::ModelShape shape, glm::vec3 dimensions,
      std::shared_ptr< const game::Material > material,
      glm::vec3 surfaceUvExtents, glm::vec3 maskUvExtents,
      game::BoxUvRegion region ) -> std::shared_ptr< const game::Model >
  {
    const std::string key{ name };
    if ( m_modelRegistry.find( key ) || m_assetLoader.hasModel( key ) )
      throw std::invalid_argument( "Model name already exists: " + key );

    return store( m_modelRegistry, game::AssetType::Model, key,
                  buildModelData( shape, dimensions, std::move( material ),
                                  surfaceUvExtents, maskUvExtents, region ) );
  }

  auto AssetManager::buildModelData(
      game::ModelShape shape, glm::vec3 dimensions,
      std::shared_ptr< const game::Material > material,
      glm::vec3 surfaceUvExtents, glm::vec3 maskUvExtents,
      game::BoxUvRegion region ) -> game::Model::Data
  {
    if ( shape != game::ModelShape::Box )
      throw std::invalid_argument( "Unsupported model shape" );

    game::Model::Data data;
    data.m_parts.emplace_back(
        game::Mesh::createBox( dimensions, surfaceUvExtents, maskUvExtents,
                               region ),
        std::move( material ) );
    return data;
  }

  auto AssetManager::loadMaterial( std::string_view name )
      -> std::shared_ptr< const game::Material >
  {
    const std::string key{ name };
    if ( auto live = m_materialRegistry.find( key ) )
      return live;
    return store( m_materialRegistry, game::AssetType::Material, key,
                  m_assetLoader.readMaterialData( key, *this ) );
  }

  auto AssetManager::createMaterial( std::string_view name,
                                     game::Material::Data data )
      -> std::shared_ptr< const game::Material >
  {
    const std::string key{ name };
    if ( m_materialRegistry.find( key ) || m_assetLoader.hasMaterial( key ) )
      throw std::invalid_argument( "Material name already exists: " + key );
    return store( m_materialRegistry, game::AssetType::Material, key,
                  std::move( data ) );
  }

  auto AssetManager::loadTexture( std::string_view name )
      -> std::shared_ptr< const game::Texture >
  {
    const std::string key{ name };
    if ( auto live = m_textureRegistry.find( key ) )
      return live;
    return store( m_textureRegistry, game::AssetType::Texture, key,
                  m_assetLoader.readTextureData( key ) );
  }

  auto AssetManager::createTexture( std::string_view name,
                                    game::Texture::Data data )
      -> std::shared_ptr< const game::Texture >
  {
    const std::string key{ name };
    if ( m_textureRegistry.find( key ) || m_assetLoader.hasTexture( key ) )
      throw std::invalid_argument( "Texture name already exists: " + key );
    return store( m_textureRegistry, game::AssetType::Texture, key,
                  std::move( data ) );
  }
}  // namespace engine::tools
