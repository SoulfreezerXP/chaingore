#pragma once
#include <cstddef>
#include <string>
#include "engine/Model3D.h"
#include "engine/TextureStore.h"

namespace engine
{
class Model3DLoader
{
public:
  explicit Model3DLoader( TextureStore& textures ) : m_textures( textures ) {}
  [[nodiscard]] auto load( const std::string& directory, std::size_t id ) -> ModelRef;
private:
  TextureStore& m_textures;
};
}  // namespace engine
