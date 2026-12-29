#pragma once

#include <cstddef>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "engine/game/asset_id.h"
#include "engine/game/bone.h"
#include "engine/game/collision_shape.h"
#include "engine/game/entity.h"

namespace engine::game
{
  struct Material;
  struct Model;
  class RenderSubmissionInterface;

  class ModelEntity : public Entity
  {
  public:
    explicit ModelEntity( std::shared_ptr< const Model > model,
                          CollisionMode mode = CollisionMode::QueryOnly );
    ~ModelEntity() override;

    [[nodiscard]] auto dimensions() const -> glm::vec3 override;
    [[nodiscard]] auto maxDimensions() const -> glm::vec3 override;
    [[nodiscard]] auto maxDimensionsOffset() const -> glm::vec3 override;
    [[nodiscard]] auto naturalDimensions() const -> glm::vec3 override;
    [[nodiscard]] auto collisionMesh() const -> const std::vector< CollisionShape >& override;
    [[nodiscard]] auto modelId() const -> AssetId;
    [[nodiscard]] auto materialOverrideId() const -> AssetId;

    // Replaces the material of every mesh for this entity only.
    // Pass nullptr to restore the model's original materials.
    auto setMaterialOverride( std::shared_ptr< const Material > material )
        -> void;

    // Selecting the active clip keeps its phase. Non-looping clips hold the
    // last pose.
    auto setAnimation( std::string_view name, float blendSeconds = 0.15F,
                       bool repeat = true ) -> void;
    auto setAnimationSpeed( float speed ) -> void;
    // A one-shot overrides only authored channels. An optional replacement
    // loop inherits the current phase while the overlay fades in and out.
    auto playOverlay( std::string_view name, float blendSeconds = 0.06F,
                      std::string_view synchronizedLoop = {} ) -> void;
    [[nodiscard]] auto activeOverlayName() const -> std::string_view;
    auto stopAnimation() -> void;
    [[nodiscard]] auto bonePose() const -> std::span< const BonePose >;

    [[nodiscard]] auto boneIndex( std::string_view name ) const -> std::size_t;

    // Place this model's asset origin at an animated bone once. No persistent
    // attachment or scale inheritance. Normal movement constraints still apply.
    auto placeAtBone( const ModelEntity& parent, std::size_t boneIndex ) -> void;

    auto update( double deltaTime ) -> void override;
    auto draw( RenderSubmissionInterface& renderer ) const -> void override;

  protected:
    [[nodiscard]] auto model() const -> const Model&;

  private:
    auto poseChanged() -> void;
    auto buildCollisionMesh( std::vector< CollisionShape >& shapes ) const -> void;
    auto advancePose( double deltaTime ) -> void;
    struct Playback;
    std::unique_ptr< Playback > m_playback;
    std::shared_ptr< const Model > m_model;
    std::shared_ptr< const Material > m_materialOverride;
  };
}  // namespace engine::game
