#include "engine/GLBLoader.h"
#include "engine/GameObject3D.h"
#include "engine/Model3DLoader.h"
#include "engine/TextureStore.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <utility>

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
  const auto parts = engine::loadGLB( path );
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

  const auto colored = engine::loadGLB( "/fixtures/color.glb" );
  check( colored.size() == 1 && colored.front().hasVertexColors &&
             !colored.front().hasTexCoords, "Vertex color without UV or normal must load" );
  check( near( colored.front().vertices.front().color.g, 128.0F / 255.0F ),
         "Normalized color must be preserved" );

  const auto complete = engine::loadGLB( "/fixtures/complete.glb" );
  check( complete.size() == 1 && complete.front().hasTexCoords &&
             complete.front().hasVertexColors, "Supplied attributes must load" );
  check( complete.front().vertices.size() == 4 && complete.front().indices.size() == 6,
         "Shared indexed vertices must remain indexed in the CPU model" );
  const auto& vertex = complete.front().vertices.front();
  check( vertex.normal == glm::vec3{ 0, 0, 1 }, "Supplied normals must be preserved" );
  check( vertex.uv == glm::vec2{ .25F, .25F }, "Existing UV convention must be preserved" );
  check( near( complete.front().baseColor.r, .2F ), "Base color factor must be preserved" );

  const auto material = engine::loadGLB( "/fixtures/material.glb" );
  check( material.size() == 1 && near( material.front().baseColor.b, .6F ) &&
             !material.front().hasVertexColors, "Material-only color must load" );
  check( engine::loadGLB( "/fixtures/missing.glb" ).empty(), "Missing file must fail" );
  engine::TextureStore store;
  check( store.loadShared( "/fixtures/shared_textures" ), "Shared textures must preload" );
  engine::Model3DLoader loader{ store };
  const auto chair = loader.load( "/fixtures/models/chair", 0 );
  const auto table = loader.load( "/fixtures/models/table", 1 );
  const auto cabinet = loader.load( "/fixtures/models/cabinet", 2 );
  check( chair && table && cabinet, "Model manifests must load" );
  const auto shared = chair->meshes.front().material.albedo;
  const auto local = cabinet->meshes.front().material.albedo;
  check( shared && local && shared == table->meshes.front().material.albedo &&
             shared->id != local->id && store.get( shared->id ) == shared &&
             store.get( local->id ) == local, "Local and shared images must use one ID store" );
  check( shared->width == 1 && shared->height == 1 && shared->pixels.at( 3 ) == 128 &&
             local->pixels.at( 3 ) == 255, "RGBA and dimensions must survive decoding" );
  check( near( cabinet->meshes.front().geometry.vertices.front().position.x, .5F ),
         "Manifest axis correction must affect geometry" );

  engine::GameObject3D first;
  engine::GameObject3D second;
  first.setModel( chair );
  second.setModel( chair );
  check( first.model() == second.model() && !first.damaged() && first.fragmentAlive( 1 ),
         "Objects share intact model without a damage layer" );
  check( first.destroyFragment( 2, 1 ) && first.damaged() &&
             !first.fragmentAlive( 1 ) && second.fragmentAlive( 1 ) &&
             !first.destroyFragment( 2, 1 ), "Damage must be per instance and idempotent" );
  first.setPosition( { 2, 3, 4 } );
  engine::GameObject3D child;
  child.setPosition( { 0, 0, 1 } );
  first.attach( std::move( child ) );
  const auto pose = first.attachments().front().worldTransform( first.localTransform() );
  check( glm::vec3{ pose[ 3 ] } == glm::vec3{ 2, 3, 5 },
         "Attachment transforms must be parent-relative" );
  std::cout << "CPU models, indexed geometry, textures and instance state passed\n";
  return EXIT_SUCCESS;
}
