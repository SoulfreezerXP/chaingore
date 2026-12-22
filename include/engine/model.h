#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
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
  // Cartesian, right-handed glTF model space: +Y up, XZ ground plane, metres.
  // Reference geometry must be centred at the local origin (0, 0, 0).
  struct Model
  {
    class Part
    {
    public:
      Part( Mesh mesh, std::shared_ptr< const Material > material,
            std::int32_t boneIndex = -1 );

      [[nodiscard]] auto mesh() -> Mesh&;
      [[nodiscard]] auto mesh() const -> const Mesh&;
      [[nodiscard]] auto material() const
          -> const std::shared_ptr< const Material >&;
      [[nodiscard]] auto boneIndex() const -> std::int32_t;

    private:
      Mesh m_mesh;
      std::shared_ptr< const Material > m_material;
      std::int32_t m_boneIndex;
    };

    explicit Model( std::string id );
    [[nodiscard]] auto id() const -> const std::string&;
    // Derived from reference mesh vertices; no separate stored dimensions.
    [[nodiscard]] auto naturalDimensions() const -> glm::vec3;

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
