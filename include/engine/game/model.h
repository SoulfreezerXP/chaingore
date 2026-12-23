#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <string>
#include <vector>

#include "engine/game/animation.h"
#include "engine/game/bone.h"
#include "engine/game/collision_shape.h"
#include "engine/game/material.h"
#include "engine/game/mesh.h"

namespace engine::game
{
  // Cartesian, right-handed glTF model space: +Y up, XZ ground plane, metres.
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
    // Full reference extent derived from mesh vertices; no separate stored dimensions.
    [[nodiscard]] auto naturalDimensions() const -> glm::vec3;
    // Calculate once after all reference meshes have been loaded or created.
    auto updateLocalCenter() -> void;

    Model( const Model& ) = default;
    Model( Model&& ) noexcept = default;
    auto operator=( const Model& ) -> Model& = delete;
    auto operator=( Model&& ) -> Model& = delete;

    // Public data payload; identity is private and cannot be assigned.
    // NOLINTBEGIN(misc-non-private-member-variables-in-classes)
    // Centre of the reference bounding box in the original local vertex coordinates.
    // The renderer subtracts it before rotation and placement, so Entity::position()
    // places the box centre in the world. Zero for already centred models.
    glm::vec3 m_localCenter{ 0.0F };
    std::vector< Part > m_parts;
    std::vector< Bone > m_bones;
    std::vector< Animation > m_animations;
    std::vector< CollisionShape > m_collisionShapes;
    // NOLINTEND(misc-non-private-member-variables-in-classes)

  private:
    std::string m_id;
  };
}  // namespace engine::game
