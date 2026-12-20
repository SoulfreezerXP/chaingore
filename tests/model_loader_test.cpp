#include <cmath>
#include <cstdlib>
#include <exception>
#include <glm/geometric.hpp>
#include <iostream>
#include <stdexcept>

#include "engine/model.h"
#include "engine/model_loader.h"

namespace
{
  auto verifyGeometry( const engine::Model& model ) -> void
  {
    for ( const auto& part : model.m_parts )
    {
      if ( part.m_mesh.m_vertices.empty() || part.m_mesh.m_indices.empty() )
      {
        throw std::runtime_error( "Empty mesh in " + model.id() );
      }
      for ( const auto& vertex : part.m_mesh.m_vertices )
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
      if ( !part.m_material || part.m_material->m_layers.size() != 1 )
      {
        throw std::runtime_error( "Missing external player material or layer" );
      }
    }
    const auto& generatedPart = generated.m_parts.front();
    if ( generatedPart.m_material || generatedPart.m_mesh.m_vertices.size() != 23185 )
    {
      throw std::runtime_error( "Unexpected TripoSR part structure" );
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
