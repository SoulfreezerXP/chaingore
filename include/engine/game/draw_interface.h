#pragma once

#include <cstdint>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>

#include "engine/game/render_state.h"

namespace engine::game
{
  class CameraView;
  struct LightSettings;
  class Decal;
  class FilledArea;
  class ParticleBatch;
  class Rectangle;
  class Sprite;
  class Text;

  // Game code describes a completed tick. Only the engine controls when it
  // starts, when it ends and how often the renderer presents it.
  class DrawInterface
  {
  public:
    virtual ~DrawInterface() = default;

    virtual auto pushModel( const Model& model, const RenderStates& states )
        -> void = 0;
    virtual auto pushCamera( const glm::mat4& squareProjection,
                             const RenderStates& states ) -> void = 0;
    virtual auto pushLight( const LightSettings& light,
                            const RenderStates& states ) -> void = 0;
    virtual auto pushBox( glm::vec3 color, const RenderStates& states )
        -> void = 0;
    virtual auto pushDebug( const RenderState& current, const Model* model )
        -> void = 0;
    virtual auto setCollisionDebugRange( glm::vec3, float ) -> void
    {
    }

    virtual auto pushParticleBatch( const ParticleBatch& batch ) -> void = 0;
    virtual auto pushDecal( const Decal& decal ) -> void = 0;

    // Model-only views need neither effect batches nor shadow casters
    // outside the view. Query once before collecting the scene.
    [[nodiscard]] virtual auto modelsOnly() const -> bool
    {
      return false;
    }

    // Normalized top-left corner and size. An overview replaces the main
    // scene. An inset accepts only models until endInset().
    enum class Overview : std::uint8_t
    {
      Unavailable,
      RequestModels,
      Cached
    };
    virtual auto beginOverview( const CameraView&, glm::vec4 ) -> Overview
    {
      return Overview::Unavailable;
    }
    virtual auto beginInset( const CameraView&, glm::vec4 ) -> bool
    {
      return false;
    }
    virtual auto endInset() -> void
    {
    }

    // Screen elements are composited in submission order after the scene.
    virtual auto pushSprite( const Sprite& sprite ) -> void = 0;
    virtual auto pushFilledArea( const FilledArea& area ) -> void = 0;
    virtual auto pushRectangle( const Rectangle& rectangle ) -> void = 0;
    virtual auto pushText( const Text& text ) -> void = 0;
  };
}  // namespace engine::game
