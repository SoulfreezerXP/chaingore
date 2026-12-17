#include "game/SceneAssets.h"

#include <array>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "engine/Model3D.h"
#include "engine/Model3DLoader.h"
#include "engine/TextureStore.h"
#include "game/Models.h"

namespace game
{
auto SceneAssets::loadSurfaces() -> bool
{
  constexpr std::array names{ "neutral",
                              "wall",
                              "floor",
                              "metal",
                              "cloth",
                              "grass",
                              "path",
                              "roof-large-front",
                              "bark",
                              "spark",
                              "smoke",
                              "flame",
                              "spray",
                              "housing",
                              "wood",
                              "foliage",
                              "roof-large-back",
                              "skin",
                              "couch-back",
                              "couch-seat",
                              "couch-arm-side",
                              "bed-top",
                              "cabinet-front",
                              "couch-front",
                              "couch-arm-top",
                              "soil",
                              "plaster",
                              "ground-mask",
                              "wall-mask",
                              "surface-decals",
                              "masonry",
                              "roof-wood" };
  for ( const auto* name : names )
  {
    const auto prefix = std::string{ "/assets/shared_textures/" } + name;
    engine::Material material;
    material.albedo = m_textures.loadPNG( prefix + "-color.png" );
    const auto normal = prefix + "-normal.png";
    material.normalMap = m_textures.find( normal );
    if ( !material.normalMap )
      material.normalMap =
          m_textures.find( "/assets/shared_textures/flat-normal.png" );
    if ( !material.albedo || !material.normalMap ) return false;
    m_surfaces.push_back( std::move( material ) );
  }
  using engine::Projection;
  using engine::Technique;
  const auto sources = m_surfaces;
  m_surfaces.resize( 81 );
  for ( std::size_t i = 0; i < sources.size(); ++i )
    m_surfaces.at( 40 + i ) = sources.at( i );
  auto& ground = m_surfaces.at( 5 );
  ground.projection = Projection::Ground;
  ground.frequency = .25F;
  ground.technique = Technique::Terrain;
  ground.secondary = sources.at( 25 ).albedo;
  ground.secondaryNormal = sources.at( 25 ).normalMap;
  ground.mask = sources.at( 27 ).albedo;
  ground.secondaryStrength = .55F;
  ground.normalScale = .55F;
  ground.gloss = .008F;
  ground.specular = .012F;
  m_surfaces.at( 6 ).projection = Projection::Ground;
  m_surfaces.at( 6 ).frequency = .65F;
  m_surfaces.at( 29 ) = sources.at( 1 );
  auto& wall = m_surfaces.at( 29 );
  wall.technique = Technique::VerticalBlend;
  wall.secondary = sources.at( 26 ).albedo;
  wall.secondaryNormal = sources.at( 26 ).normalMap;
  wall.mask = sources.at( 28 ).albedo;
  wall.secondaryStrength = .7F;
  m_surfaces.at( 38 ) = sources.at( 30 );
  m_surfaces.at( 39 ) = sources.at( 31 );
  for ( auto id : { 1U, 29U, 38U } )
  {
    auto& mat = m_surfaces.at( id );
    mat.projection = Projection::World;
    mat.frequency = .75F;
    mat.normalScale = 1.15F;
  }
  for ( auto id : { 2U, 8U, 14U } )
  {
    auto& mat = m_surfaces.at( id );
    mat.projection = Projection::Scaled;
    mat.frequency = .70F;
  }
  for ( auto id : { 7U, 16U, 39U } )
  {
    auto& mat = m_surfaces.at( id );
    mat.side = 14;
    mat.normalScale = 1.35F;
    mat.uv = { .5F / 512, .5F / 512, 511.F / 512, 267.F / 512 };
  }
  for ( auto id : { 9U, 10U, 11U, 12U } )
    m_surfaces.at( id ).technique = Technique::Stain;
  for ( auto id : { 3U, 13U } ) m_surfaces.at( id ).gloss = .32F;
  for ( std::size_t i = 0; i < 4; i++ )
  {
    auto& mat = m_surfaces.at( 30 + i );
    mat = sources.at( 29 );
    mat.uv = { ( 8.5F + 256 * static_cast<float>( i % 2 ) ) / 512,
               ( 8.5F + 256 * static_cast<float>( i / 2 ) ) / 512, 239.F / 512,
               239.F / 512 };
  }
  m_surfaces.at( 35 ).technique = Technique::Smoke;
  m_surfaces.at( 36 ).technique = Technique::Glass;
  m_surfaces.at( 37 ) = sources.at( 17 );
  m_surfaces.at( 37 ).gloss = .17F;
  m_surfaces.at( 80 ).technique = Technique::Flame;
  return true;
}
auto SceneAssets::load() -> bool
{
  if ( !m_textures.loadShared( "/assets/shared_textures" ) || !loadSurfaces() )
    return false;
  constexpr std::array names{ "tree",
                              "stool",
                              "couch",
                              "bed",
                              "cabinet",
                              "table",
                              "shrub",
                              "grass",
                              "actor-torso",
                              "actor-head",
                              "actor-leg",
                              "actor-boot",
                              "actor-arm",
                              "actor-forearm",
                              "actor-hand",
                              "enemy-head",
                              "saw-housing",
                              "saw-blade",
                              "saw-tip",
                              "saw-tooth",
                              "table-fragment-top",
                              "table-fragment-leg0",
                              "table-fragment-leg1",
                              "table-fragment-leg2",
                              "table-fragment-leg3",
                              "couch-fragment-0-0",
                              "couch-fragment-0-1",
                              "couch-fragment-0-2",
                              "couch-fragment-0-3",
                              "couch-fragment-1-0",
                              "couch-fragment-2-0",
                              "couch-fragment-2-1",
                              "couch-fragment-3-0",
                              "couch-fragment-3-1",
                              "couch-fragment-4-0",
                              "couch-fragment-4-1",
                              "bed-fragment-0-0",
                              "bed-fragment-0-1",
                              "bed-fragment-0-2",
                              "bed-fragment-0-3",
                              "bed-fragment-0-4",
                              "bed-fragment-0-5",
                              "bed-fragment-0-6",
                              "bed-fragment-1-0",
                              "bed-fragment-2-0",
                              "bed-fragment-2-1",
                              "cabinet-fragment-0-0",
                              "cabinet-fragment-0-1",
                              "cabinet-fragment-0-2",
                              "cabinet-fragment-0-3",
                              "cabinet-fragment-1-0",
                              "cabinet-fragment-1-1",
                              "cabinet-fragment-2-0",
                              "cabinet-fragment-2-1",
                              "stool-fragment-0-0",
                              "stool-fragment-0-1",
                              "stool-fragment-0-2",
                              "stool-fragment-0-3",
                              "stool-fragment-0-4",
                              "stool-fragment-0-5",
                              "stool-fragment-0-6",
                              "imported-player",
                              "imported-saw" };
  static_assert( names.size() == static_cast<std::size_t>( Model::Count ) );
  engine::Model3DLoader loader{ m_textures };
  m_models.reserve( names.size() );
  for ( const auto* name : names )
  {
    auto model =
        loader.load( std::string{ "/assets/models/" } + name, m_models.size() );
    if ( !model ) return false;
    m_models.push_back( std::move( model ) );
  }
  return true;
}
}  // namespace game
