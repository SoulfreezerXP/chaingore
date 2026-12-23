#pragma once

#include <memory>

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

    [[nodiscard]] auto model() const -> const Model&;
    [[nodiscard]] auto materialOverride() const -> const Material*;

    // Replaces the material of every mesh for this entity only.
    // Pass nullptr to restore the model's original materials.
    auto setMaterialOverride( std::shared_ptr< const Material > material )
        -> void;

    // TODO: Per-instance playback controls (clip, speed, loop, crossfade
    // duration).
    [[nodiscard]] auto oldState() const -> const ModelEntity* override;
    auto saveOldState() -> void override;
    auto update( double deltaTime ) -> void override;
    auto draw( RenderSubmissionInterface& renderer ) const -> void override;

  private:
    std::unique_ptr< ModelEntity > m_oldState;
    std::shared_ptr< const Model > m_model;
    std::shared_ptr< const Material > m_materialOverride;
  };
}  // namespace engine::game
