#pragma once

namespace engine::game
{
  class Entity;
  class Camera;
  class Box;
  class Light;
  class ParticleBatch;
  class Decal;
  class ModelEntity;
  class Sprite;
  class Rectangle;
  class Text;

  // Game code submits entities; renderer lifecycle remains engine-controlled.
  // Submitted entities are non-null and remain alive until the next beginTick().
  // The renderer captures presentation history internally; submissions do not mutate entities.
  class RenderSubmissionInterface
  {
  public:
    virtual ~RenderSubmissionInterface() = default;

    virtual auto pushCamera( const Camera* camera ) -> void = 0;
    virtual auto pushBox( const Box* box ) -> void = 0;
    virtual auto pushDebugEntity( const Entity* entity ) -> void = 0;
    virtual auto pushLight( const Light* light ) -> void = 0;
    virtual auto pushParticleBatch( const ParticleBatch* particleBatch ) -> void = 0;
    virtual auto pushDecal( const Decal* decal ) -> void = 0;
    virtual auto pushModelEntity( const ModelEntity* modelEntity ) -> void = 0;
    // Screen-space submissions are composited after the 3D scene, in
    // submission order, without camera transforms or depth testing.
    // Position is the top-left corner in normalized viewport coordinates.
    virtual auto pushSprite( const Sprite* sprite ) -> void = 0;
    virtual auto pushRectangle( const Rectangle* rectangle ) -> void = 0;
    virtual auto pushText( const Text* text ) -> void = 0;
  };
}  // namespace engine::game
