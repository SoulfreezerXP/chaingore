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
    material.alphaMode = engine::AlphaMode::Mask;
    material.alphaCutoff = .035F;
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
  ground.maskMapping = { 25.F, 25.F, 50.F, 50.F };
  ground.blendFade = { 17.F, 25.F };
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
  wall.maskMapping = { 0, 0, .75F * 7.F, 2.8F };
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
    mat.side = 14U;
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
               ( 8.5F + 256 * ( i < 2U ? 0.F : 1.F ) ) / 512, 239.F / 512,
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
  struct Package
  {
    Model key;
    const char* directory;
  };
  constexpr std::array packages{
      Package{ .key = Model::Tree, .directory = "tree" },
      Package{ .key = Model::Stool, .directory = "stool" },
      Package{ .key = Model::Couch, .directory = "couch" },
      Package{ .key = Model::Bed, .directory = "bed" },
      Package{ .key = Model::Cabinet, .directory = "cabinet" },
      Package{ .key = Model::Table, .directory = "table" },
      Package{ .key = Model::Shrub, .directory = "shrub" },
      Package{ .key = Model::Grass, .directory = "grass" },
      Package{ .key = Model::ActorTorso, .directory = "actor-torso" },
      Package{ .key = Model::ActorHead, .directory = "actor-head" },
      Package{ .key = Model::ActorLeg, .directory = "actor-leg" },
      Package{ .key = Model::ActorBoot, .directory = "actor-boot" },
      Package{ .key = Model::ActorArm, .directory = "actor-arm" },
      Package{ .key = Model::ActorForearm, .directory = "actor-forearm" },
      Package{ .key = Model::ActorHand, .directory = "actor-hand" },
      Package{ .key = Model::EnemyHead, .directory = "enemy-head" },
      Package{ .key = Model::SawHousing, .directory = "saw-housing" },
      Package{ .key = Model::SawBlade, .directory = "saw-blade" },
      Package{ .key = Model::SawTip, .directory = "saw-tip" },
      Package{ .key = Model::SawTooth, .directory = "saw-tooth" },
      Package{ .key = Model::TableFragmentTop,
               .directory = "table-fragment-top" },
      Package{ .key = Model::TableFragmentLeg0,
               .directory = "table-fragment-leg0" },
      Package{ .key = Model::TableFragmentLeg1,
               .directory = "table-fragment-leg1" },
      Package{ .key = Model::TableFragmentLeg2,
               .directory = "table-fragment-leg2" },
      Package{ .key = Model::TableFragmentLeg3,
               .directory = "table-fragment-leg3" },
      Package{ .key = Model::CouchFragment0_0,
               .directory = "couch-fragment-0-0" },
      Package{ .key = Model::CouchFragment0_1,
               .directory = "couch-fragment-0-1" },
      Package{ .key = Model::CouchFragment0_2,
               .directory = "couch-fragment-0-2" },
      Package{ .key = Model::CouchFragment0_3,
               .directory = "couch-fragment-0-3" },
      Package{ .key = Model::CouchFragment1_0,
               .directory = "couch-fragment-1-0" },
      Package{ .key = Model::CouchFragment2_0,
               .directory = "couch-fragment-2-0" },
      Package{ .key = Model::CouchFragment2_1,
               .directory = "couch-fragment-2-1" },
      Package{ .key = Model::CouchFragment3_0,
               .directory = "couch-fragment-3-0" },
      Package{ .key = Model::CouchFragment3_1,
               .directory = "couch-fragment-3-1" },
      Package{ .key = Model::CouchFragment4_0,
               .directory = "couch-fragment-4-0" },
      Package{ .key = Model::CouchFragment4_1,
               .directory = "couch-fragment-4-1" },
      Package{ .key = Model::BedFragment0_0, .directory = "bed-fragment-0-0" },
      Package{ .key = Model::BedFragment0_1, .directory = "bed-fragment-0-1" },
      Package{ .key = Model::BedFragment0_2, .directory = "bed-fragment-0-2" },
      Package{ .key = Model::BedFragment0_3, .directory = "bed-fragment-0-3" },
      Package{ .key = Model::BedFragment0_4, .directory = "bed-fragment-0-4" },
      Package{ .key = Model::BedFragment0_5, .directory = "bed-fragment-0-5" },
      Package{ .key = Model::BedFragment0_6, .directory = "bed-fragment-0-6" },
      Package{ .key = Model::BedFragment1_0, .directory = "bed-fragment-1-0" },
      Package{ .key = Model::BedFragment2_0, .directory = "bed-fragment-2-0" },
      Package{ .key = Model::BedFragment2_1, .directory = "bed-fragment-2-1" },
      Package{ .key = Model::CabinetFragment0_0,
               .directory = "cabinet-fragment-0-0" },
      Package{ .key = Model::CabinetFragment0_1,
               .directory = "cabinet-fragment-0-1" },
      Package{ .key = Model::CabinetFragment0_2,
               .directory = "cabinet-fragment-0-2" },
      Package{ .key = Model::CabinetFragment0_3,
               .directory = "cabinet-fragment-0-3" },
      Package{ .key = Model::CabinetFragment1_0,
               .directory = "cabinet-fragment-1-0" },
      Package{ .key = Model::CabinetFragment1_1,
               .directory = "cabinet-fragment-1-1" },
      Package{ .key = Model::CabinetFragment2_0,
               .directory = "cabinet-fragment-2-0" },
      Package{ .key = Model::CabinetFragment2_1,
               .directory = "cabinet-fragment-2-1" },
      Package{ .key = Model::StoolFragment0_0,
               .directory = "stool-fragment-0-0" },
      Package{ .key = Model::StoolFragment0_1,
               .directory = "stool-fragment-0-1" },
      Package{ .key = Model::StoolFragment0_2,
               .directory = "stool-fragment-0-2" },
      Package{ .key = Model::StoolFragment0_3,
               .directory = "stool-fragment-0-3" },
      Package{ .key = Model::StoolFragment0_4,
               .directory = "stool-fragment-0-4" },
      Package{ .key = Model::StoolFragment0_5,
               .directory = "stool-fragment-0-5" },
      Package{ .key = Model::StoolFragment0_6,
               .directory = "stool-fragment-0-6" },
      Package{ .key = Model::ImportedPlayer, .directory = "imported-player" },
      Package{ .key = Model::ImportedSaw, .directory = "imported-saw" } };
  static_assert( packages.size() == static_cast<std::size_t>( Model::Count ) );
  engine::Model3DLoader loader{ m_textures };
  m_models.resize( packages.size() );
  for ( const auto& package : packages )
  {
    const auto id = static_cast<std::size_t>( package.key );
    if ( m_models.at( id ) ) return false;
    auto model =
        loader.load( std::string{ "/assets/models/" } + package.directory, id );
    if ( !model ) return false;
    m_models.at( id ) = std::move( model );
  }
  return true;
}
}  // namespace game
