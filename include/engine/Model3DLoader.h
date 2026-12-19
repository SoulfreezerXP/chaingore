#pragma once
#include <cstddef>
#include <glm/mat3x3.hpp>
#include <optional>
#include <string>
#include "engine/Model3D.h"
#include "engine/TextureStore.h"

namespace engine
{
// Applied in engine coordinates after decoding, before sharing a static model.
struct StaticModelFit
{
  glm::mat3 axes{ 1.F };
  float height{};

  // A Z-up, X-forward export decoded as glTF arrives with up -Y and
  // front +X. Rotate to the model convention (up +Z, front -Y).
  [[nodiscard]] static constexpr auto zUpXForward( float targetHeight )
      -> StaticModelFit
  {
    return { .axes = { { 0, -1, 0 }, { 0, 0, -1 }, { 1, 0, 0 } },
             .height = targetHeight };
  }
};

class Model3DLoader
{
public:
  explicit Model3DLoader( TextureStore& textures ) : m_textures( textures ) {}
  [[nodiscard]] auto load( const std::string& directory, std::size_t id,
                           const std::optional<StaticModelFit>& fit = std::nullopt )
      -> ModelRef;
private:
  TextureStore& m_textures;
};
}  // namespace engine
