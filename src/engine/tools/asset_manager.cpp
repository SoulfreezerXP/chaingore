#include "asset_manager.h"

#include <filesystem>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "engine/game/material.h"
#include "engine/game/mesh.h"
#include "engine/game/model.h"
#include "engine/game/model_shape.h"
#include "engine/game/texture.h"

namespace engine::tools
{
  AssetManager::AssetManager( std::filesystem::path rootDirectory )
      : m_loader{ std::move( rootDirectory ) }
  {
  }

  auto AssetManager::loadModel( std::string_view id )
      -> std::shared_ptr< const game::Model >
  {
    const std::string key{ id };
    if ( const auto found = m_models.find( key ); found != m_models.end() )
      return found->second;

    return storeModel( key, m_loader.loadModel( key, *this ) );
  }

  auto AssetManager::createModel( std::string_view id, game::ModelShape shape,
                                  glm::vec3 dimensions,
                                  std::shared_ptr< const game::Material > material,
                                  glm::vec3 surfaceUvExtents,
                                  glm::vec3 maskUvExtents )
      -> std::shared_ptr< const game::Model >
  {
    const std::string key{ id };
    if ( m_models.contains( key ) || m_loader.hasModel( key ) )
      throw std::invalid_argument( "Model ID already exists: " + key );

    return storeModel( key, buildModelData( shape, dimensions, std::move( material ),
                                            surfaceUvExtents, maskUvExtents ) );
  }

  auto AssetManager::buildModelData( game::ModelShape shape, glm::vec3 dimensions,
                                     std::shared_ptr< const game::Material > material,
                                     glm::vec3 surfaceUvExtents,
                                     glm::vec3 maskUvExtents )
      -> game::Model::Data
  {
    if ( shape != game::ModelShape::Box )
      throw std::invalid_argument( "Unsupported model shape" );

    game::Model::Data data;
    data.m_parts.emplace_back( game::Mesh::createBox( dimensions, surfaceUvExtents, maskUvExtents ),
                               std::move( material ) );
    return data;
  }

  auto AssetManager::storeModel( const std::string& id, game::Model::Data data )
      -> std::shared_ptr< const game::Model >
  {
    std::shared_ptr< const game::Model > model{
        new game::Model{ id, std::move( data ) } };
    m_models.emplace( id, model );
    return model;
  }

  auto AssetManager::loadMaterial( std::string_view id )
      -> std::shared_ptr< const game::Material >
  {
    const std::string key{ id };
    if ( const auto found = m_materials.find( key ); found != m_materials.end() )
      if ( auto existing = found->second.lock() )
        return existing;

    return storeMaterial( key, m_loader.loadMaterial( key, *this ) );
  }

  auto AssetManager::createMaterial( std::string_view id, game::Material::Data data )
      -> std::shared_ptr< const game::Material >
  {
    const std::string key{ id };
    const auto found = m_materials.find( key );
    if ( ( found != m_materials.end() && !found->second.expired() ) ||
         m_loader.hasMaterial( key ) )
      throw std::invalid_argument( "Material ID already exists: " + key );

    return storeMaterial( key, std::move( data ) );
  }

  auto AssetManager::storeMaterial( const std::string& id, game::Material::Data data )
      -> std::shared_ptr< const game::Material >
  {
    std::shared_ptr< const game::Material > material{
        new game::Material{ id, std::move( data ) } };
    m_materials.insert_or_assign( id, material );
    return material;
  }

  auto AssetManager::loadTexture( std::string_view id )
      -> std::shared_ptr< const game::Texture >
  {
    const std::string key{ id };
    if ( const auto found = m_textures.find( key ); found != m_textures.end() )
      if ( auto existing = found->second.lock() )
        return existing;

    return storeTexture( key, m_loader.loadTexture( key ) );
  }

  auto AssetManager::createTexture( std::string_view id, game::Texture::Data data )
      -> std::shared_ptr< const game::Texture >
  {
    const std::string key{ id };
    const auto found = m_textures.find( key );
    if ( ( found != m_textures.end() && !found->second.expired() ) ||
         m_loader.hasTexture( key ) )
      throw std::invalid_argument( "Texture ID already exists: " + key );

    return storeTexture( key, std::move( data ) );
  }

  auto AssetManager::storeTexture( const std::string& id, game::Texture::Data data )
      -> std::shared_ptr< const game::Texture >
  {
    std::shared_ptr< const game::Texture > texture{
        new game::Texture{ id, std::move( data ) } };
    m_textures.insert_or_assign( id, texture );
    return texture;
  }

  auto AssetManager::releaseModels() -> void
  {
    m_models.clear();
  }
}  // namespace engine::tools
