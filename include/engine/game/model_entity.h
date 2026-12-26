#pragma once

#include <memory>
#include <span>
#include <string_view>

#include "engine/game/bone.h"
#include "engine/game/entity.h"

namespace engine::game
{
  struct Material;
  struct Model;
  class RenderSubmissionInterface;

  class ModelEntity : public Entity
  {
  public:
    explicit ModelEntity( std::shared_ptr< const Model > model );
    ~ModelEntity() override;

    [[nodiscard]] auto model() const -> const Model&;
    [[nodiscard]] auto materialOverride() const -> const Material*;

    // Replaces the material of every mesh for this entity only.
    // Pass nullptr to restore the model's original materials.
    auto setMaterialOverride( std::shared_ptr< const Material > material )
        -> void;

    // Selecting the active clip keeps its phase. Non-looping clips hold the
    // last pose.
    auto setAnimation( std::string_view name, float blendSeconds = 0.15F,
                       bool repeat = true ) -> void;
    auto setAnimationSpeed( float speed ) -> void;
    auto stopAnimation() -> void;
    [[nodiscard]] auto bonePose() const -> std::span< const BonePose >;

    auto update( double deltaTime ) -> void override;
    auto draw( RenderSubmissionInterface& renderer ) const -> void override;

  private:
    struct Playback;
    std::unique_ptr< Playback > m_playback;
    std::shared_ptr< const Model > m_model;
    std::shared_ptr< const Material > m_materialOverride;
  };
}  // namespace engine::game
