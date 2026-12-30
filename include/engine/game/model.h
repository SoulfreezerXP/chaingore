#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "engine/game/animation.h"
#include "engine/game/asset_id.h"
#include "engine/game/bone.h"
#include "engine/game/collision_mesh.h"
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

      [[nodiscard]] auto mesh() const -> const Mesh&;
      [[nodiscard]] auto materialId() const -> AssetId;
      [[nodiscard]] auto boneIndex() const -> std::int32_t;

    private:
      Mesh m_mesh;
      std::shared_ptr< const Material > m_material;
      std::int32_t m_boneIndex;
    };

    struct Dimensions
    {
      glm::vec3 m_center;
      glm::vec3 m_naturalDimensions;
      glm::vec3 m_maxDimensions;
      glm::vec3 m_maxDimensionsOffset{ 0.0F };  // Local displacement from the rest centre.
    };

    // Mutable during assembly. A completed model exposes only a const view.
    struct Data
    {
      std::vector< Part > m_parts;
      std::vector< Bone > m_bones;
      std::vector< Animation > m_animations;
      // Shared by all instances. Each entity has its own posed collision mesh.
      std::vector< CollisionShapeTemplate > m_collisionMeshTemplate;
      std::optional< Dimensions > m_dimensions;
    };

    [[nodiscard]] auto id() const -> AssetId;
    [[nodiscard]] auto data() const -> const Data&;
    // A name must be unique within its model and list.
    [[nodiscard]] auto getBoneIdByName( std::string_view name ) const
        -> std::uint32_t;
    [[nodiscard]] auto getAnimationIdByName( std::string_view name ) const
        -> std::uint32_t;
    [[nodiscard]] auto getCollisionShapeIdByName( std::string_view name ) const
        -> std::uint32_t;
    // Full extents of the original mesh about localCenter(), before animation.
    [[nodiscard]] auto naturalDimensions() const -> glm::vec3;
    // Full extents about localCenter() + maxDimensionsOffset() enclose the model
    // and collision mesh across all clips, blends and overlays.
    [[nodiscard]] auto maxDimensions() const -> glm::vec3;
    [[nodiscard]] auto maxDimensionsOffset() const -> glm::vec3;
    [[nodiscard]] auto localCenter() const -> glm::vec3;
    [[nodiscard]] auto boneOrder() const -> const std::vector< std::uint32_t >&;

    // Construction alone does not register an ID. Use the asset manager for
    // renderable assets and AssetId::None for standalone data.
    Model( AssetId id, Data data );
    Model( const Model& ) = delete;
    Model( Model&& ) = delete;
    auto operator=( const Model& ) -> Model& = delete;
    auto operator=( Model&& ) -> Model& = delete;

  private:
    AssetId m_id;
    Data m_data;
    std::vector< std::uint32_t > m_boneOrder;
    // Reference bounds in original local vertex coordinates.
    glm::vec3 m_localCenter{ 0.0F };
    glm::vec3 m_naturalDimensions{ 0.0F };
    glm::vec3 m_maxDimensions{ 0.0F };
  };
}  // namespace engine::game
