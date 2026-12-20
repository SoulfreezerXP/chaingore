#pragma once

#include <memory>
#include <string>
#include <vector>

#include "engine/animation.h"
#include "engine/bone.h"
#include "engine/collision_shape.h"
#include "engine/material.h"
#include "engine/mesh.h"

namespace engine
{
  struct ModelMesh
  {
    Mesh m_mesh;
    std::shared_ptr< const Material > m_material;
  };

  struct Model
  {
    explicit Model( std::string id );
    [[nodiscard]] auto id() const -> const std::string&;

    const std::string m_id;
    std::vector< ModelMesh > m_meshes;
    std::vector< Bone > m_bones;
    std::vector< Animation > m_animations;
    std::vector< CollisionShape > m_collisionShapes;
  };
}  // namespace engine
