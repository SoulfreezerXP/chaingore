#include "game/SceneAssets.h"

#include <array>
#include <cstddef>
#include <cstdint>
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
