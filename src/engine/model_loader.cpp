#include "engine/model_loader.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <string_view>

#include "engine/glb_loader.h"
#include "engine/model.h"

namespace engine
{
  auto ModelLoader::load( std::string_view directory ) -> Model
  {
    const std::filesystem::path folder{ directory };
    std::ifstream input{ folder / "model.json" };
    const auto manifest = nlohmann::json::parse( input );
    const auto geometry = manifest.at( "geometry" ).get< std::string >();
    const auto sizeMultiplier = manifest.value( "sizeMultiplier", 1.0F );
    const auto upVector = manifest.value( "upVector", std::string{ "Y" } );

    if ( !std::isfinite( sizeMultiplier ) || sizeMultiplier <= 0.0F ||
         ( upVector != "Y" && upVector != "Z" ) )
    {
      throw std::runtime_error( "Invalid model import settings: " +
                                std::string{ directory } );
    }

    auto model = GlbLoader::load( ( folder / geometry ).generic_string() );

    // TODO: Apply the manifest's axis and unit conversion once, consistently
    // to mesh positions, normals, bone transforms, inverse bind matrices,
    // animation translation tracks and model-local collision shapes.
    // The entity's instance dimensions remain independent.
    // TODO: Apply named/default material overrides over imported GLB values.
    // Resolve external PNGs relative to this package, decode embedded images
    // and preserve imported values for omitted properties.
    if ( sizeMultiplier != 1.0F || upVector != "Z" ||
         manifest.contains( "defaultMaterial" ) ||
         manifest.contains( "materials" ) )
    {
      throw std::runtime_error( "Model import conversion/overrides not implemented: " +
                                std::string{ directory } );
    }
    return model;
  }
}  // namespace engine
