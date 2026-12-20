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
  // Native model space follows glTF: right-handed, Y up, metres.
  struct Model
  {
    struct Part
    {
      Mesh m_mesh;
      std::shared_ptr< const Material > m_material;
      std::int32_t m_boneIndex{ -1 };
    };

    explicit Model( std::string id );
    [[nodiscard]] auto id() const -> const std::string&;

    Model( const Model& ) = default;
    Model( Model&& ) noexcept = default;
    auto operator=( const Model& ) -> Model& = delete;
    auto operator=( Model&& ) -> Model& = delete;

    // Public data payload; identity is private and cannot be assigned.
    // NOLINTBEGIN(misc-non-private-member-variables-in-classes)
    std::vector< Part > m_parts;
    std::vector< Bone > m_bones;
    std::vector< Animation > m_animations;
    std::vector< CollisionShape > m_collisionShapes;
    // NOLINTEND(misc-non-private-member-variables-in-classes)

  private:
    std::string m_id;
  };
}  // namespace engine
