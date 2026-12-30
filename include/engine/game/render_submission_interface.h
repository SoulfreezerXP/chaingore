#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <span>

#include "engine/game_ext/scene_renderer.h"

namespace engine::game
{
  class Entity;
  class Camera;
  class Box;
  class Light;
  class ParticleBatch;
  class Decal;
  class ModelEntity;
  class FilledArea;
  class Sprite;
  class Rectangle;
  class Text;

  // Game code submits entities; renderer lifecycle remains engine-controlled.
  // Submitted entities are non-null and remain alive until the next beginTick().
  // SceneRenderer takes a published pair directly. The push methods retain their own history.
  class RenderSubmissionInterface : public game_ext::SceneRenderer
  {
  public:
    ~RenderSubmissionInterface() override = default;

    virtual auto pushCamera( const Camera* camera ) -> void = 0;
    virtual auto pushBox( const Box* box ) -> void = 0;
    virtual auto pushDebugEntity( const Entity* entity ) -> void = 0;
    // Optional world-space limit for this tick's wireframes only.
    virtual auto setCollisionDebugRange( glm::vec3, float ) -> void {}
    // Level owners, before composite entities submit their individual pieces.
    // The span is valid only for this call.
    virtual auto pushCollisionDebug( std::span< const Entity* const > ) -> void {}
    virtual auto pushLight( const Light* light ) -> void = 0;
    virtual auto pushParticleBatch( const ParticleBatch* particleBatch ) -> void = 0;
    virtual auto pushDecal( const Decal* decal ) -> void = 0;
    virtual auto pushModelEntity( const ModelEntity* modelEntity ) -> void = 0;
    // Optional north-up, top-down overview instead of the main scene. The
    // square view occupies (left, top, width, height) in normalized screen
    // space. Submit models only on RequestModels. Screen overlays stay live.
    enum class Overview : std::uint8_t
    {
      Unavailable,
      RequestModels,
      Cached
    };
    virtual auto beginOverview( const Camera&, glm::vec4 ) -> Overview
    {
      return Overview::Unavailable;
    }

    // Optional second view following the main scene. Only model submissions
    // are used. The rectangle is normalized (left, top, width, height).
    // Call endInset only if beginInset accepted the view.
    virtual auto beginInset( const Camera&, glm::vec4 ) -> bool
    {
      return false;
    }
    virtual auto endInset() -> void
    {
    }

    // Screen-space submissions are composited after the 3D scene, in
    // submission order, without camera transforms or depth testing.
    // Position is the top-left corner in normalized viewport coordinates.
    // Z rotation turns the quad clockwise about its centre in screen pixels.
    virtual auto pushSprite( const Sprite* sprite ) -> void = 0;
    virtual auto pushFilledArea( const FilledArea* area ) -> void = 0;
    virtual auto pushRectangle( const Rectangle* rectangle ) -> void = 0;
    virtual auto pushText( const Text* text ) -> void = 0;
  };
}  // namespace engine::game
