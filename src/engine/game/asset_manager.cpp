#include "engine/game/asset_manager.h"

#include <filesystem>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "engine/game/material.h"
#include "engine/game/model.h"
#include "engine/game/model_shape.h"
#include "engine/game/texture.h"
#include "engine/tools/asset_serializer.h"
#include "engine/tools/model_creator.h"

namespace engine::game
{
  AssetManager::AssetManager( std::filesystem::path rootDirectory )
      : m_rootDirectory{ std::move( rootDirectory ) }
  {
  }

  auto AssetManager::loadModel( std::string_view id ) -> std::shared_ptr< const Model >
  {
    const std::string key{ id };
    if ( const auto found = m_models.find( key ); found != m_models.end() )
      return found->second;

    auto model = std::make_shared< const Model >(
        tools::AssetSerializer{ m_rootDirectory }.loadModel( id, *this ) );
    m_models.emplace( key, model );
    return model;
  }

  auto AssetManager::createModel( std::string_view id, ModelShape shape,
                                  glm::vec3 dimensions,
                                  std::shared_ptr< const Material > material )
      -> std::shared_ptr< const Model >
  {
    const std::string key{ id };
    if ( m_models.contains( key ) )
      throw std::invalid_argument( "Model ID already exists" );

    auto model = std::make_shared< const Model >(
        tools::ModelCreator::create( key, shape, dimensions, std::move( material ) ) );
    m_models.emplace( key, model );
    return model;
  }

  auto AssetManager::loadMaterial( std::string_view id ) -> std::shared_ptr< const Material >
  {
    const std::string key{ id };
    if ( const auto found = m_materials.find( key ); found != m_materials.end() )
      if ( auto existing = found->second.lock() )
        return existing;

    auto material = tools::AssetSerializer{ m_rootDirectory }.loadMaterial( id, *this );
    m_materials.insert_or_assign( key, material );
    return material;
  }

  auto AssetManager::loadTexture( std::string_view id ) -> std::shared_ptr< const Texture >
  {
    const std::string key{ id };
    if ( const auto found = m_textures.find( key ); found != m_textures.end() )
      if ( auto existing = found->second.lock() )
        return existing;

    auto texture = tools::AssetSerializer{ m_rootDirectory }.loadTexture( id );
    m_textures.insert_or_assign( key, texture );
    return texture;
  }

  auto AssetManager::releaseModels() -> void
  {
    m_models.clear();
  }
}  // namespace engine::game
