#include "engine/glb_loader.h"

#include <cgltf.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

#include "engine/model.h"

namespace engine
{
  auto GlbLoader::load( std::string_view path ) -> Model
  {
    const std::string filename{ path };
    const cgltf_options options{};
    cgltf_data* raw = nullptr;
    if ( cgltf_parse_file( &options, filename.c_str(), &raw ) !=
         cgltf_result_success )
    {
      throw std::runtime_error( "Cannot parse GLB: " + filename );
    }

    const std::unique_ptr< cgltf_data, decltype( &cgltf_free ) > data{
        raw, &cgltf_free };
    if ( data->file_type != cgltf_file_type_glb ||
         cgltf_load_buffers( &options, data.get(), filename.c_str() ) !=
             cgltf_result_success ||
         cgltf_validate( data.get() ) != cgltf_result_success )
    {
      throw std::runtime_error( "Invalid GLB: " + filename );
    }

    // TODO: Adapt the existing feature/animation GLBLoader import routines.
    // Traverse the selected scene and its nodes; preserve mesh/material
    // bindings, indices, UVs and vertex colors. Apply node transforms and
    // inverse-transpose normal transforms; handle mirrored winding.
    // Preserve supplied normals. If absent, split shared triangle corners
    // and calculate flat face normals once on import, not during rendering.
    // TODO: Import baseColorFactor and texture references, including embedded
    // PNGs and package-local images, normal maps and alpha settings.
    // TODO: Import the skeleton hierarchy, skin joints/weights, inverse bind
    // matrices and animation channels without baking a skinned mesh's node
    // transform twice. Bone/Animation and vertex skin data are not yet defined.
    // Reject unsupported glTF features instead of silently losing data.

    throw std::runtime_error( "GLB data conversion not implemented: " +
                              filename );
  }
}  // namespace engine
