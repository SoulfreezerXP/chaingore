#include <cmath>
#include <cstdlib>
#include <exception>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <iostream>
#include <stdexcept>

#include "engine/material.h"
#include "engine/mesh.h"
#include "engine/model.h"
#include "engine/model_loader.h"

namespace
{
  auto verifyGeometry( const engine::Model& model ) -> void
  {
    for ( const auto& part : model.m_parts )
    {
      if ( part.mesh().m_vertices.empty() || part.mesh().m_indices.empty() )
      {
        throw std::runtime_error( "Empty mesh in " + model.id() );
      }
      for ( const auto& vertex : part.mesh().m_vertices )
      {
        const auto lengthSquared = glm::dot( vertex.m_normal, vertex.m_normal );
        if ( !( std::abs( lengthSquared - 1.0F ) < 0.001F ) )
        {
          throw std::runtime_error( "Invalid vertex normal in " + model.id() );
        }
      }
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
    {
      if ( !part.material() || part.material()->m_layers.size() != 1 )
      {
        throw std::runtime_error( "Missing external player material or layer" );
      }
    }
    const auto& generatedPart = generated.m_parts.front();
    if ( !generatedPart.material() || generatedPart.mesh().m_vertices.size() != 23185 ||
         generatedPart.material()->m_color != glm::vec4{ 1.0F } ||
         generatedPart.material()->m_layers.size() != 1 )
    {
      throw std::runtime_error( "Unexpected TripoSR part structure" );
    }
    const auto& layer = generatedPart.material()->m_layers.front();
    if ( layer.m_colorTexture || layer.m_normalTexture || layer.m_blendMaskTexture )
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
    {
      throw std::runtime_error( "Part accepted a null material" );
    }
    verifyGeometry( external );
    verifyGeometry( generated );
    std::cout << "Both native reference players loaded successfully.\n";
    return EXIT_SUCCESS;
  }
  catch ( const std::exception& error )
  {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}
