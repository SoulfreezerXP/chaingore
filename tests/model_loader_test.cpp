#include "engine/model_loader.h"

#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <exception>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <iostream>
#include <memory>
#include <stdexcept>

#include "engine/material.h"
#include "engine/mesh.h"
#include "engine/model.h"
#include "engine/model_creator.h"
#include "engine/texture.h"

namespace
{
  auto verifyGeometry( const engine::Model& model ) -> void
  {
    const auto& bounds = model.visualBounds();
    for ( const auto& part : model.m_parts )
    {
      if ( part.mesh().m_vertices.empty() || part.mesh().m_indices.empty() )
        throw std::runtime_error( "Empty mesh in " + model.id() );
      for ( const auto& vertex : part.mesh().m_vertices )
      {
        const auto position = vertex.m_position;
        if ( position.x < bounds.m_minimum.x || position.x > bounds.m_maximum.x ||
             position.y < bounds.m_minimum.y || position.y > bounds.m_maximum.y ||
             position.z < bounds.m_minimum.z || position.z > bounds.m_maximum.z )
          throw std::runtime_error( "Vertex outside visual bounds in " + model.id() );
        const auto lengthSquared = glm::dot( vertex.m_normal, vertex.m_normal );
        if ( !( std::abs( lengthSquared - 1.0F ) < 0.001F ) )
          throw std::runtime_error( "Invalid vertex normal in " + model.id() );
      }
    }
  }

  auto verifySurfaceTexture( const engine::Texture& texture ) -> void
  {
    if ( texture.width() != 512 || texture.height() != 512 )
      throw std::runtime_error( "Unexpected terrain surface texture size" );
  }

  auto verifyTerrainMaterial( engine::ModelLoader& loader ) -> void
  {
    const auto material = loader.loadMaterial( "terrain" );
    if ( material->m_layers.size() != 2 ||
         material != loader.loadMaterial( "terrain" ) )
      throw std::runtime_error( "Unexpected terrain material sharing" );

    for ( const auto& layer : material->m_layers )
    {
      if ( !layer.m_colorTexture || !layer.m_normalTexture )
        throw std::runtime_error( "Missing terrain surface texture" );
      verifySurfaceTexture( *layer.m_colorTexture );
      verifySurfaceTexture( *layer.m_normalTexture );
      if ( layer.m_surfaceUvScale != glm::vec2{ 32.0F } ||
           layer.m_surfaceWrap != engine::TextureWrap::Repeat ||
           layer.m_blendMaskUvScale != glm::vec2{ 1.0F } ||
           layer.m_blendMaskWrap != engine::TextureWrap::ClampToEdge )
        throw std::runtime_error( "Unexpected terrain sampling" );
    }

    const auto& base = material->m_layers.front();
    const auto& overlay = material->m_layers.back();
    if ( base.m_blendMaskTexture || overlay.m_blendMaskTexture ||
         base.m_blendWeight != 1.0F || overlay.m_blendWeight != 0.0F )
      throw std::runtime_error( "Unexpected initial terrain blend state" );
  }

  auto verifyMaterialSampling() -> void
  {
    engine::ModelLoader loader{ "material_sampling_test" };
    engine::Material material{ "sampling" };
    auto& layer = material.m_layers.emplace_back();
    if ( layer.m_surfaceUvScale != glm::vec2{ 1.0F } ||
         layer.m_blendMaskUvScale != glm::vec2{ 1.0F } ||
         layer.m_surfaceWrap != engine::TextureWrap::ClampToEdge ||
         layer.m_blendMaskWrap != engine::TextureWrap::ClampToEdge )
      throw std::runtime_error( "Unexpected sampling defaults" );

    layer.m_surfaceUvScale = { 10.0F, 2.0F };
    layer.m_surfaceWrap = engine::TextureWrap::Repeat;
    layer.m_blendMaskUvScale = { 1.0F, 3.0F };
    layer.m_blendMaskWrap = engine::TextureWrap::Repeat;
    loader.saveMaterial( material );
    const auto loaded = loader.loadMaterial( "sampling" );
    const auto& actual = loaded->m_layers.at( 0 );
    if ( actual.m_surfaceUvScale != layer.m_surfaceUvScale ||
         actual.m_surfaceWrap != layer.m_surfaceWrap ||
         actual.m_blendMaskUvScale != layer.m_blendMaskUvScale ||
         actual.m_blendMaskWrap != layer.m_blendMaskWrap )
      throw std::runtime_error( "Material sampling round trip failed" );
    loader.saveMaterial( *loaded );
  }

  auto verifyCreatedBox() -> void
  {
    const auto material = std::make_shared< const engine::Material >( "test" );
    constexpr glm::vec3 dimensions{ 10.0F, 2.0F, 6.0F };
    const auto box = engine::ModelCreator::create(
        "box", engine::ModelShape::Box, dimensions, material );
    verifyGeometry( box );
    if ( box.visualBounds().m_minimum != -dimensions * 0.5F ||
         box.visualBounds().m_maximum != dimensions * 0.5F )
      throw std::runtime_error( "Incorrect visual bounds for generated box" );

    const auto& part = box.m_parts.at( 0 );
    const auto& mesh = part.mesh();
    if ( box.m_parts.size() != 1 || part.material() != material ||
         mesh.m_vertices.size() != 24 || mesh.m_indices.size() != 36 ||
         box.m_collisionShapes.size() != 1 ||
         box.m_collisionShapes.front().m_halfExtent != dimensions * 0.5F ||
         box.m_collisionShapes.front().m_offset != glm::vec3{ 0.0F } )
      throw std::runtime_error( "Unexpected generated box" );

    for ( const auto& vertex : mesh.m_vertices )
      if ( std::abs( vertex.m_position.x ) != dimensions.x * 0.5F ||
           std::abs( vertex.m_position.y ) != dimensions.y * 0.5F ||
           std::abs( vertex.m_position.z ) != dimensions.z * 0.5F )
        throw std::runtime_error( "Box vertex outside expected bounds" );

    for ( std::size_t i = 0; i < mesh.m_indices.size(); i += 3 )
    {
      const auto& a = mesh.m_vertices.at( mesh.m_indices[ i ] );
      const auto& b = mesh.m_vertices.at( mesh.m_indices[ i + 1 ] );
      const auto& c = mesh.m_vertices.at( mesh.m_indices[ i + 2 ] );
      if ( glm::dot( glm::cross( b.m_position - a.m_position,
                                c.m_position - a.m_position ),
                     a.m_normal ) <= 0.0F )
        throw std::runtime_error( "Incorrect box winding" );
    }
  }
}  // namespace

auto main() -> int
{
  try
  {
    engine::ModelLoader loader{ "assets" };
    const auto external = loader.load( "player_ext" );
    const auto generated = loader.load( "player_triposr" );
    if ( external.m_parts.size() != 2 || external.m_bones.size() != 67 ||
         external.m_animations.size() != 43 || generated.m_parts.size() != 1 ||
         !generated.m_bones.empty() || !generated.m_animations.empty() )
    {
      throw std::runtime_error( "Unexpected reference player structure" );
    }
    for ( const auto& part : external.m_parts )
      if ( !part.material() || part.material()->m_layers.size() != 1 )
        throw std::runtime_error( "Missing external player material or layer" );
    const auto& generatedPart = generated.m_parts.front();
    if ( !generatedPart.material() ||
         generatedPart.mesh().m_vertices.size() != 23185 ||
         generatedPart.material()->m_color != glm::vec4{ 1.0F } ||
         generatedPart.material()->m_layers.size() != 1 )
    {
      throw std::runtime_error( "Unexpected TripoSR part structure" );
    }
    const auto& layer = generatedPart.material()->m_layers.front();
    if ( layer.m_colorTexture || layer.m_normalTexture ||
         layer.m_blendMaskTexture )
    {
      throw std::runtime_error( "Unexpected texture in neutral material" );
    }
    bool rejectedNullMaterial{};
    try
    {
      const engine::Model::Part invalid{ engine::Mesh{}, nullptr };
    }
    catch ( const std::invalid_argument& )
    {
      rejectedNullMaterial = true;
    }
    if ( !rejectedNullMaterial )
      throw std::runtime_error( "Part accepted a null material" );
    verifyGeometry( external );
    verifyGeometry( generated );
    verifyCreatedBox();
    verifyTerrainMaterial( loader );
    verifyMaterialSampling();
    std::cout << "Both native reference players loaded successfully.\n";
    return EXIT_SUCCESS;
  }
  catch ( const std::exception& error )
  {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}
