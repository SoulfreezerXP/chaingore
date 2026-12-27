#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <string>
#include <vector>

#include "engine/game/animation.h"
#include "engine/game/bone.h"
#include "engine/game/material.h"
#include "engine/game/mesh.h"

namespace engine::tools
{
  class AssetManager;
}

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

      [[nodiscard]] auto mesh() const -> const std::shared_ptr< const Mesh >&;
      [[nodiscard]] auto material() const
          -> const std::shared_ptr< const Material >&;
      [[nodiscard]] auto boneIndex() const -> std::int32_t;

    private:
      std::shared_ptr< const Mesh > m_mesh;
      std::shared_ptr< const Material > m_material;
      std::int32_t m_boneIndex;
    };

    // Mutable during assembly. A completed model exposes only a const view.
    struct Data
    {
      std::vector< Part > m_parts;
      std::vector< Bone > m_bones;
      std::vector< Animation > m_animations;
    };

    [[nodiscard]] auto id() const -> const std::string&;
    [[nodiscard]] auto data() const -> const Data&;
    // Full extents of the original mesh about localCenter(), before animation.
    [[nodiscard]] auto naturalDimensions() const -> glm::vec3;
    [[nodiscard]] auto localCenter() const -> glm::vec3;
    [[nodiscard]] auto boneOrder() const -> const std::vector< std::uint32_t >&;

    Model( const Model& ) = delete;
    Model( Model&& ) = delete;
    auto operator=( const Model& ) -> Model& = delete;
    auto operator=( Model&& ) -> Model& = delete;

  private:
    friend class tools::AssetManager;
    friend class ModelEntity;

    Model( std::string id, Data data );

    std::string m_id;
    Data m_data;
    std::vector< std::uint32_t > m_boneOrder;
    // Reference bounds in original local vertex coordinates.
    glm::vec3 m_localCenter{ 0.0F };
    glm::vec3 m_naturalDimensions{ 0.0F };
    glm::vec3 m_maxDimensions{ 0.0F };
  };
}  // namespace engine::game
