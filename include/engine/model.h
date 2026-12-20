#pragma once

#include <cstdint>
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
    std::int32_t m_boneIndex{ -1 };
  };

  struct Model
  {
    explicit Model( std::string id );
    [[nodiscard]] auto id() const -> const std::string&;

    Model( const Model& ) = default;
    Model( Model&& ) noexcept = default;
    auto operator=( const Model& ) -> Model& = delete;
    auto operator=( Model&& ) -> Model& = delete;

    // Public data payload; identity is private and cannot be assigned.
    // NOLINTBEGIN(misc-non-private-member-variables-in-classes)
    std::vector< ModelMesh > m_meshes;
    std::vector< Bone > m_bones;
    std::vector< Animation > m_animations;
    std::vector< CollisionShape > m_collisionShapes;
    // NOLINTEND(misc-non-private-member-variables-in-classes)

  private:
    std::string m_id;
  };
}  // namespace engine
