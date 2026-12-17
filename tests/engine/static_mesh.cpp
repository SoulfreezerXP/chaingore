#include "engine/StaticMesh.h"

#include <cmath>
#include <cstdlib>
#include <iostream>

namespace
{
auto check( bool ok, const char* message ) -> void
{
  if ( !ok )
  {
    std::cerr << message << '\n';
    std::exit( EXIT_FAILURE );
  }
}

auto near( float a, float b ) -> bool
{
  return std::abs( a - b ) < .0001F;
}

auto checkFallback( const char* path ) -> void
{
  const auto parts = engine::loadStaticMesh( path );
  check( parts.size() == 1, "Position-only GLB must load" );
  const auto& part = parts.front();
  check( part.vertices.size() == 6, "Expected two expanded triangles" );
  check( !part.hasTexCoords && !part.hasVertexColors, "Missing attributes remain identifiable" );
  for ( std::size_t i = 0; i < part.vertices.size(); ++i )
  {
    const auto& v = part.vertices.at( i );
    const glm::vec3 normal = i < 3U ? glm::vec3{ 0, -1, 0 } : glm::vec3{ 0, 0, 1 };
    check( v.normal == normal, "Missing normals must be flat per face after axis conversion" );
    check( v.color == glm::vec4{ 1.0F } && v.uv == glm::vec2{ 0.0F },
           "Missing colors and UVs must have neutral defaults" );
  }
}
}  // namespace

auto main() -> int
{
  checkFallback( "/fixtures/position.glb" );
  checkFallback( "/fixtures/nonindexed.glb" );

  const auto colored = engine::loadStaticMesh( "/fixtures/color.glb" );
  check( colored.size() == 1 && colored.front().hasVertexColors &&
             !colored.front().hasTexCoords, "Vertex color without UV or normal must load" );
  check( near( colored.front().vertices.front().color.g, 128.0F / 255.0F ),
         "Normalized color must be preserved" );

  const auto complete = engine::loadStaticMesh( "/fixtures/complete.glb" );
  check( complete.size() == 1 && complete.front().hasTexCoords &&
             complete.front().hasVertexColors, "Supplied attributes must load" );
  const auto& vertex = complete.front().vertices.front();
  check( vertex.normal == glm::vec3{ 0, 0, 1 }, "Supplied normals must be preserved" );
  check( vertex.uv == glm::vec2{ .25F, .25F }, "Existing UV convention must be preserved" );
  check( near( complete.front().baseColor.r, .2F ), "Base color factor must be preserved" );

  const auto material = engine::loadStaticMesh( "/fixtures/material.glb" );
  check( material.size() == 1 && near( material.front().baseColor.b, .6F ) &&
             !material.front().hasVertexColors, "Material-only color must load" );
  check( engine::loadStaticMesh( "/fixtures/missing.glb" ).empty(), "Missing file must fail" );
  std::cout << "Static GLB importer: optional attributes and CPU defaults passed\n";
  return EXIT_SUCCESS;
}
