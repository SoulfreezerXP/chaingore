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
#include "engine/game/texture.h"

namespace engine::tools
{
  AssetManager::AssetManager( std::filesystem::path rootDirectory,
                              std::shared_ptr< ResourceReleaseQueue > releases,
                              Registration onRegister )
      : m_loader{ std::move( rootDirectory ) },
        m_releases{ std::move( releases ) },
        m_onRegister{ std::move( onRegister ) }
  {
  }

  template < typename T >
  auto AssetManager::Registry< T >::insert(
      const std::string& name, const std::shared_ptr< const T >& asset ) -> void
  {
    m_entries.emplace( asset->id(), Entry{ name, asset } );
    m_names.insert_or_assign( name, asset->id() );
  }

  template < typename T >
  auto AssetManager::Registry< T >::registerLive(
      game::AssetType type, const Registration& notify ) const -> void
  {
    for ( const auto& [ id, entry ] : m_entries )
      if ( !entry.m_asset.expired() )
        notify( type, id );
  }

  auto AssetManager::registerLiveAssets() const -> void
  {
    // A renderer may be attached after preloading or on a later run.
    m_textures.registerLive( game::AssetType::Texture, m_onRegister );
    m_materials.registerLive( game::AssetType::Material, m_onRegister );
    m_models.registerLive( game::AssetType::Model, m_onRegister );
  }

  template < typename T >
  auto AssetManager::Registry< T >::find( const std::string& name ) const
      -> std::shared_ptr< const T >
  {
    const auto it = m_names.find( name );
    return it == m_names.end() ? nullptr
                               : m_entries.at( it->second ).m_asset.lock();
  }

  template < typename T >
  auto AssetManager::Registry< T >::get( game::AssetId id ) const -> const T&
  {
    // In the single-threaded loop the caller's live submission (or the
    // registration call itself) owns the asset throughout this borrow.
    const auto asset = m_entries.at( id ).m_asset.lock();
    if ( !asset )
      throw std::logic_error( "Expired asset ID" );
    return *asset;
  }

  template < typename T >
  auto AssetManager::Registry< T >::remove( game::AssetId id ) -> bool
  {
    const auto entry = m_entries.find( id );
    if ( entry == m_entries.end() )
      return false;
    // A name can be loaded again before the previous release is delivered.
    const auto name = m_names.find( entry->second.m_name );
    if ( name != m_names.end() && name->second == id )
      m_names.erase( name );
    m_entries.erase( entry );
    return true;
  }

  template < typename T >
  auto AssetManager::store( Registry< T >& registry, game::AssetType type,
                            const std::string& name, T::Data data )
      -> std::shared_ptr< const T >
  {
    if ( m_nextId == 0 )
      throw std::overflow_error( "Asset IDs exhausted" );
    const game::AssetId id{ m_nextId++ };

    // Reserve on creation so even a cascade of last-owner releases never
    // allocates in a deleter. External owners may outlive the engine.
    const auto required = m_models.size() + m_materials.size() +
                          m_textures.size() + m_releases->m_count + 1;
    if ( m_releases->m_slots.size() < required )
      m_releases->m_slots.resize( required * 2 );
    const auto release = [ queue = std::weak_ptr{ m_releases }, type,
                           id ]( const T* asset ) noexcept -> void
    {
      if ( const auto pending = queue.lock() )
        pending->m_slots[ pending->m_count++ ] = { type, id };
      delete asset;
    };
    std::shared_ptr< const T > asset{ new T{ id, std::move( data ) }, release };
    registry.insert( name, asset );
    m_onRegister( type, id );
    return asset;
  }

  auto AssetManager::remove( game::AssetType type, game::AssetId id ) -> bool
  {
    switch ( type )
    {
      case game::AssetType::Model:
        return m_models.remove( id );
      case game::AssetType::Material:
        return m_materials.remove( id );
      case game::AssetType::Texture:
        return m_textures.remove( id );
    }
    throw std::logic_error( "Unknown asset type" );
  }

  auto AssetManager::model( game::AssetId id ) const -> const game::Model&
  {
    return m_models.get( id );
  }

  auto AssetManager::material( game::AssetId id ) const
      -> const game::Material::Data&
  {
    return m_materials.get( id ).m_data;
  }

  auto AssetManager::texture( game::AssetId id ) const
      -> const game::Texture::Data&
  {
    return m_textures.get( id ).m_data;
  }

  auto AssetManager::loadModel( std::string_view name )
      -> std::shared_ptr< const game::Model >
  {
    const std::string key{ name };
    if ( auto live = m_models.find( key ) )
      return live;
    return store( m_models, game::AssetType::Model, key,
                  m_loader.loadModel( key, *this ) );
  }

  auto AssetManager::createModel(
      std::string_view name, game::ModelShape shape, glm::vec3 dimensions,
      std::shared_ptr< const game::Material > material,
      glm::vec3 surfaceUvExtents, glm::vec3 maskUvExtents,
      game::BoxUvRegion region ) -> std::shared_ptr< const game::Model >
  {
    const std::string key{ name };
    if ( m_models.find( key ) || m_loader.hasModel( key ) )
      throw std::invalid_argument( "Model name already exists: " + key );

    return store( m_models, game::AssetType::Model, key,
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
    if ( auto live = m_materials.find( key ) )
      return live;
    return store( m_materials, game::AssetType::Material, key,
                  m_loader.loadMaterial( key, *this ) );
  }

  auto AssetManager::createMaterial( std::string_view name,
                                     game::Material::Data data )
      -> std::shared_ptr< const game::Material >
  {
    const std::string key{ name };
    if ( m_materials.find( key ) || m_loader.hasMaterial( key ) )
      throw std::invalid_argument( "Material name already exists: " + key );
    return store( m_materials, game::AssetType::Material, key,
                  std::move( data ) );
  }

  auto AssetManager::loadTexture( std::string_view name )
      -> std::shared_ptr< const game::Texture >
  {
    const std::string key{ name };
    if ( auto live = m_textures.find( key ) )
      return live;
    return store( m_textures, game::AssetType::Texture, key,
                  m_loader.loadTexture( key ) );
  }

  auto AssetManager::createTexture( std::string_view name,
                                    game::Texture::Data data )
      -> std::shared_ptr< const game::Texture >
  {
    const std::string key{ name };
    if ( m_textures.find( key ) || m_loader.hasTexture( key ) )
      throw std::invalid_argument( "Texture name already exists: " + key );
    return store( m_textures, game::AssetType::Texture, key,
                  std::move( data ) );
  }
}  // namespace engine::tools
