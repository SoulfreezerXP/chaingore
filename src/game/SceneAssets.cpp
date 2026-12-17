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
namespace
{
constexpr int textureSize = 512;
struct Region
{
  int x;
  int y;
  int width;
  int height;
  bool effect;
};


constexpr std::array<const char*, 32> materialNames{nullptr,"wall","floor","metal","cloth","grass",nullptr,"roof-large-front","bark",nullptr,nullptr,nullptr,nullptr,"housing","wood","foliage","roof-large-back","skin","couch-back","couch-seat","couch-arm-side","bed-top","cabinet-front","couch-front","couch-arm-top","soil","plaster","ground-mask","wall-mask","surface-decals","masonry","roof-wood"};
constexpr std::array<Region,32> regions{
    Region{.x=384,.y=130,.width=62,.height=60,.effect=false},
    Region{.x=0,.y=0,.width=0,.height=0,.effect=false},
    Region{.x=194,.y=131,.width=125,.height=124,.effect=false},
    Region{.x=79,.y=17,.width=100,.height=47,.effect=true},
    Region{.x=255,.y=365,.width=44,.height=43,.effect=false},
    Region{.x=2,.y=2,.width=188,.height=188,.effect=false},
    Region{.x=194,.y=2,.width=124,.height=124,.effect=false},
    Region{.x=594,.y=32,.width=220,.height=122,.effect=false},
    Region{.x=194,.y=133,.width=125,.height=120,.effect=false},
    Region{.x=263,.y=116,.width=62,.height=57,.effect=true},
    Region{.x=328,.y=116,.width=60,.height=57,.effect=true},
    Region{.x=390,.y=116,.width=58,.height=57,.effect=true},
    Region{.x=454,.y=126,.width=53,.height=36,.effect=true},
    Region{},Region{},Region{},Region{},Region{},Region{},Region{},Region{},Region{},Region{},Region{},Region{},Region{},Region{}};

auto loadSurfaces( SceneAssets& assets ) -> bool
{
  const auto env = assets.textures.loadPNG( "/assets/iso/environment.png" );
  const auto fx = assets.textures.loadPNG( "/assets/iso/effects.png" );
  if ( !env || !fx || env->width < 1024U || env->height < 512U ||
       fx->width < 512U || fx->height < 180U ) return false;
  constexpr auto size = static_cast<std::size_t>( textureSize );
  std::vector<std::uint8_t> flat;
  flat.reserve( size * size * 4U );
  for ( std::size_t i = 0; i < size * size; ++i )
    flat.insert( flat.end(), { 128, 128, 255, 255 } );
  const auto flatNormal = assets.textures.add( "generated:flat-normal", size,
                                             size, std::move( flat ) );
  assets.surfaces.reserve( regions.size() );
  for ( std::size_t layer = 0; layer < regions.size(); ++layer )
  {
    engine::Material material;
    if ( materialNames.at( layer ) != nullptr )
    {
      const auto prefix = std::string{ "/assets/shared_textures/" } + materialNames.at( layer );
      material.albedo = assets.textures.loadPNG( prefix + "-color.png" );
      material.normalMap = assets.textures.loadPNG( prefix + "-normal.png" );
    }
    else
    {
      const auto& region = regions.at( layer );
      const auto& atlas = region.effect ? *fx : *env;
      std::vector<std::uint8_t> pixels;
      pixels.reserve( size * size * 4U );
      for ( int y = 0; y < textureSize; ++y )
      {
        for ( int x = 0; x < textureSize; ++x )
        {
          const auto sx = region.x + x * region.width / textureSize;
          const auto sy = region.y + y * region.height / textureSize;
          const auto index = ( static_cast<std::size_t>( sy ) * atlas.width +
                               static_cast<std::size_t>( sx ) ) * 4U;
          for ( std::size_t channel = 0; channel < 4U; ++channel )
            pixels.push_back( atlas.pixels.at( index + channel ) );
        }
      }
      material.albedo = assets.textures.add( "generated:surface:" + std::to_string( layer ),
                                            size, size, std::move( pixels ) );
      material.normalMap = flatNormal;
    }
    if ( !material.albedo || !material.normalMap ||
         material.albedo->width != size || material.albedo->height != size ||
         material.normalMap->width != size || material.normalMap->height != size ) return false;
    assets.surfaces.push_back( std::move( material ) );
  }
  return true;
}
}  // namespace

auto SceneAssets::load() -> bool
{
  if ( !textures.loadShared( "/assets/shared_textures" ) || !loadSurfaces( *this ) )
    return false;
  constexpr std::array names{ "tree", "stool", "couch", "bed", "cabinet", "table", "shrub", "grass", "actor-torso", "actor-head", "actor-leg", "actor-boot", "actor-arm", "actor-forearm", "actor-hand", "enemy-head", "saw-housing", "saw-blade", "saw-tip", "saw-tooth", "table-fragment-top", "table-fragment-leg0", "table-fragment-leg1", "table-fragment-leg2", "table-fragment-leg3", "couch-fragment-0-0", "couch-fragment-0-1", "couch-fragment-0-2", "couch-fragment-0-3", "couch-fragment-1-0", "couch-fragment-2-0", "couch-fragment-2-1", "couch-fragment-3-0", "couch-fragment-3-1", "couch-fragment-4-0", "couch-fragment-4-1", "bed-fragment-0-0", "bed-fragment-0-1", "bed-fragment-0-2", "bed-fragment-0-3", "bed-fragment-0-4", "bed-fragment-0-5", "bed-fragment-0-6", "bed-fragment-1-0", "bed-fragment-2-0", "bed-fragment-2-1", "cabinet-fragment-0-0", "cabinet-fragment-0-1", "cabinet-fragment-0-2", "cabinet-fragment-0-3", "cabinet-fragment-1-0", "cabinet-fragment-1-1", "cabinet-fragment-2-0", "cabinet-fragment-2-1", "stool-fragment-0-0", "stool-fragment-0-1", "stool-fragment-0-2", "stool-fragment-0-3", "stool-fragment-0-4", "stool-fragment-0-5", "stool-fragment-0-6", "imported-player", "imported-saw" };
  static_assert( names.size() == static_cast<std::size_t>( Model::Count ) );
  engine::Model3DLoader loader{ textures };
  models.reserve( names.size() );
  for ( const auto* name : names )
  {
    auto model = loader.load( std::string{ "/assets/models/" } + name, models.size() );
    if ( !model ) return false;
    models.push_back( std::move( model ) );
  }
  return true;
}
}  // namespace game
