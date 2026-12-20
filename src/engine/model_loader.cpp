#include "engine/model_loader.h"

#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "engine/model.h"

namespace engine
{
  ModelLoader::ModelLoader( std::filesystem::path rootDirectory )
      : m_rootDirectory{ std::move( rootDirectory ) }
  {
  }

  auto ModelLoader::load( std::string_view id ) const -> Model
  {
    const auto manifest = m_rootDirectory / "models" / id / "model.json";
    // TODO: Read native model data and resolve shared materials and textures
    // by their IDs within the same asset root.
    throw std::runtime_error( "Native model loading not implemented: " +
                              manifest.generic_string() );
  }

  auto ModelLoader::save( const Model& model ) const -> void
  {
    const auto manifest = m_rootDirectory / "models" / model.id() / "model.json";
    // TODO: Write native model data, material references and PNG textures.
    // The native geometry format and shared-resource write policy are open.
    throw std::runtime_error( "Native model saving not implemented: " +
                              manifest.generic_string() );
  }
}  // namespace engine
