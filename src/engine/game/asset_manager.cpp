#include "engine/game/asset_manager.h"

#include <filesystem>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "engine/assets/asset_serializer.h"
#include "engine/game/collision_shape.h"
#include "engine/game/material.h"
#include "engine/game/mesh.h"
#include "engine/game/model.h"
#include "engine/game/model_shape.h"
#include "engine/game/texture.h"

namespace engine::game
{
  AssetManager::AssetManager( std::filesystem::path rootDirectory )
      : m_rootDirectory{ std::move( rootDirectory ) }
  {
  }

  auto AssetManager::loadModel( std::string_view id )
      -> std::shared_ptr< const Model >
  {
    const std::string key{ id };
    if ( const auto found = m_models.find( key ); found != m_models.end() )
      return found->second;

    const assets::AssetSerializer files{ m_rootDirectory };
    return storeModel( key, files.loadModel( key, *this ) );
  }

  auto AssetManager::createModel( std::string_view id, ModelShape shape,
                                  glm::vec3 dimensions,
                                  std::shared_ptr< const Material > material )
      -> std::shared_ptr< const Model >
  {
    const std::string key{ id };
    if ( m_models.contains( key ) ||
         assets::AssetSerializer{ m_rootDirectory }.hasModel( key ) )
      throw std::invalid_argument( "Model ID already exists: " + key );

    return storeModel( key, buildModelData( shape, dimensions, std::move( material ) ) );
  }

  auto AssetManager::buildModelData( ModelShape shape, glm::vec3 dimensions,
                                     std::shared_ptr< const Material > material )
      -> Model::Data
  {
    if ( shape != ModelShape::Box )
      throw std::invalid_argument( "Unsupported model shape" );

    Model::Data data;
    data.m_parts.emplace_back( Mesh::createBox( dimensions ), std::move( material ) );
    data.m_collisionShapes.push_back(
        CollisionShape{ .m_halfExtent = dimensions * 0.5F } );
    return data;
  }

  auto AssetManager::storeModel( const std::string& id, Model::Data data )
      -> std::shared_ptr< const Model >
  {
    std::shared_ptr< const Model > model{ new Model{ id, std::move( data ) } };
    m_models.emplace( id, model );
    return model;
  }

  auto AssetManager::loadMaterial( std::string_view id )
      -> std::shared_ptr< const Material >
  {
    const std::string key{ id };
    if ( const auto found = m_materials.find( key ); found != m_materials.end() )
      if ( auto existing = found->second.lock() )
        return existing;

    const assets::AssetSerializer files{ m_rootDirectory };
    return storeMaterial( key, files.loadMaterial( key, *this ) );
  }

  auto AssetManager::createMaterial( std::string_view id, Material::Data data )
      -> std::shared_ptr< const Material >
  {
    const std::string key{ id };
    const auto found = m_materials.find( key );
    if ( ( found != m_materials.end() && !found->second.expired() ) ||
         assets::AssetSerializer{ m_rootDirectory }.hasMaterial( key ) )
      throw std::invalid_argument( "Material ID already exists: " + key );

    return storeMaterial( key, std::move( data ) );
  }

  auto AssetManager::storeMaterial( const std::string& id, Material::Data data )
      -> std::shared_ptr< const Material >
  {
    std::shared_ptr< const Material > material{ new Material{ id, std::move( data ) } };
    m_materials.insert_or_assign( id, material );
    return material;
  }

  auto AssetManager::loadTexture( std::string_view id )
      -> std::shared_ptr< const Texture >
  {
    const std::string key{ id };
    if ( const auto found = m_textures.find( key ); found != m_textures.end() )
      if ( auto existing = found->second.lock() )
        return existing;

    const assets::AssetSerializer files{ m_rootDirectory };
    return storeTexture( key, files.loadTexture( key ) );
  }

  auto AssetManager::createTexture( std::string_view id, Texture::Data data )
      -> std::shared_ptr< const Texture >
  {
    const std::string key{ id };
    const auto found = m_textures.find( key );
    if ( ( found != m_textures.end() && !found->second.expired() ) ||
         assets::AssetSerializer{ m_rootDirectory }.hasTexture( key ) )
      throw std::invalid_argument( "Texture ID already exists: " + key );

    return storeTexture( key, std::move( data ) );
  }

  auto AssetManager::storeTexture( const std::string& id, Texture::Data data )
      -> std::shared_ptr< const Texture >
  {
    std::shared_ptr< const Texture > texture{ new Texture{ id, std::move( data ) } };
    m_textures.insert_or_assign( id, texture );
    return texture;
  }

  auto AssetManager::releaseModels() -> void
  {
    m_models.clear();
  }
}  // namespace engine::game
