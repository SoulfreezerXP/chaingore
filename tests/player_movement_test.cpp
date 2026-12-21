#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <exception>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/camera.h"
#include "engine/collidable.h"
#include "engine/collision_handler.h"
#include "engine/collision_shape.h"
#include "engine/entity.h"
#include "engine/level.h"
#include "engine/light.h"
#include "engine/model.h"
#include "engine/model_entity.h"
#include "engine/renderer.h"
#include "engine/spatial_bounds.h"
#include "engine/spatial_grid.h"
#include "engine/trigger_event.h"
#include "engine/world.h"
#include "game/player.h"

namespace
{
  class SubmissionRecorder final : public engine::Renderer
  {
  public:
    auto beginTick() -> void override {}
    auto endTick() -> void override {}
    auto render( double ) -> void override {}

    auto pushBox( glm::vec3, glm::vec3, glm::vec3, glm::vec3 ) -> void override
    {
      ++m_boxes;
    }

    auto pushLight( const engine::Light& ) -> void override { ++m_lights; }
    auto pushParticles( const engine::ParticleBatch& ) -> void override {}
    auto pushDecal( const engine::Decal& ) -> void override {}

    auto pushModel( const engine::Model& model, glm::vec3 position,
                    glm::vec3, glm::vec3, const engine::Material* )
        -> void override
    {
      ++m_models;
      m_model = &model;
      m_position = position;
    }

    auto pushSprite( const engine::Texture&, glm::vec2, glm::vec2,
                     glm::vec4 ) -> void override {}
    auto pushRectangle( glm::vec2, glm::vec2, glm::vec4 ) -> void override {}
    auto pushText( std::string_view, glm::vec2, float, glm::vec4 )
        -> void override {}

    [[nodiscard]] auto boxes() const -> std::size_t { return m_boxes; }
    [[nodiscard]] auto models() const -> std::size_t { return m_models; }
    [[nodiscard]] auto lights() const -> std::size_t { return m_lights; }
    [[nodiscard]] auto model() const -> const engine::Model* { return m_model; }
    [[nodiscard]] auto position() const -> glm::vec3 { return m_position; }

  private:
    std::size_t m_boxes{};
    std::size_t m_models{};
    std::size_t m_lights{};
    const engine::Model* m_model{};
    glm::vec3 m_position{ 0.0F };
  };

  auto expectNear( glm::vec3 actual, glm::vec3 expected ) -> void
  {
    if ( !( glm::length( actual - expected ) < 0.0001F ) )
      throw std::runtime_error( "Unexpected integrated movement" );
  }

  class Probe final : public engine::Entity
  {
  public:
    auto update( double ) -> void override { ++m_updates; }
    auto draw( engine::Renderer& renderer ) const -> void override
    {
      renderer.pushBox( position(), rotation(), dimensions(), glm::vec3{ 1.0F } );
    }
    [[nodiscard]] auto updates() const -> int { return m_updates; }

  private:
    int m_updates{};
  };

  class TriggerProbe final : public engine::Entity
  {
  public:
    auto sendOnUpdate( engine::Entity& target, engine::TriggerReason reason )
        -> void
    {
      m_updateTarget = &target;
      m_reason = reason;
      setUpdateMode( engine::UpdateMode::Always );
    }

    auto replyTo( engine::Entity& target ) -> void
    {
      m_replyTarget = &target;
    }

    auto update( double ) -> void override
    {
      if ( auto* target = std::exchange( m_updateTarget, nullptr ) )
        trigger( *target, m_reason );
    }

    auto draw( engine::Renderer& ) const -> void override {}

    auto onTrigger( const std::vector< engine::TriggerEvent >& events )
        -> void override
    {
      ++m_calls;
      m_events = events;
      if ( auto* target = std::exchange( m_replyTarget, nullptr ) )
        trigger( *target, engine::TriggerReason::Signal );
    }

    [[nodiscard]] auto calls() const -> int { return m_calls; }
    [[nodiscard]] auto events() const
        -> const std::vector< engine::TriggerEvent >&
    {
      return m_events;
    }

  private:
    engine::Entity* m_updateTarget{};
    engine::Entity* m_replyTarget{};
    engine::TriggerReason m_reason{ engine::TriggerReason::Signal };
    int m_calls{};
    std::vector< engine::TriggerEvent > m_events;
  };

  auto verifyTriggerQueue() -> void
  {
    engine::Level level;
    auto receiver = std::make_shared< TriggerProbe >();
    auto contact = std::make_shared< TriggerProbe >();
    auto mage = std::make_shared< TriggerProbe >();
    receiver->setVisible( false );
    level.add( receiver );
    level.add( contact );
    level.add( mage );

    contact->sendOnUpdate( *receiver, engine::TriggerReason::Contact );
    mage->sendOnUpdate( *receiver, engine::TriggerReason::Signal );
    receiver->replyTo( *contact );

    level.update( 0.02 );
    const auto& events = receiver->events();
    if ( receiver->calls() != 1 || events.size() != 2 ||
         events[ 0 ].m_source != contact.get() ||
         events[ 0 ].m_reason != engine::TriggerReason::Contact ||
         events[ 1 ].m_source != mage.get() ||
         events[ 1 ].m_reason != engine::TriggerReason::Signal ||
         contact->calls() != 0 || mage->calls() != 0 )
      throw std::runtime_error( "Trigger batch or tick isolation failed" );

    level.update( 0.02 );
    if ( receiver->calls() != 1 || contact->calls() != 1 ||
         contact->events().size() != 1 ||
         contact->events().front().m_source != receiver.get() )
      throw std::runtime_error( "Deferred trigger was not delivered next tick" );

    level.update( 0.02 );
    if ( receiver->calls() != 1 || contact->calls() != 1 || mage->calls() != 0 )
      throw std::runtime_error( "Trigger was delivered more than once" );
  }

  auto verifySpatialGrid() -> void
  {
    engine::SpatialGrid grid;
    Probe crossing;
    Probe above;
    constexpr engine::SpatialBounds area{
        .m_minimum = { 3.0F, 3.0F, 3.0F },
        .m_maximum = { 5.0F, 5.0F, 5.0F } };
    grid.set( crossing, area );
    grid.set( above, { .m_minimum = { 3.0F, 12.0F, 3.0F },
                       .m_maximum = { 5.0F, 13.0F, 5.0F } } );
    const auto candidates = grid.candidates( area );
    if ( candidates.size() != 1 || candidates.front() != &crossing )
      throw std::runtime_error( "XYZ grid did not deduplicate or separate height" );
    if ( grid.candidates( { .m_minimum = { 4.5F, 4.5F, 4.5F },
                            .m_maximum = { 4.5F, 4.5F, 4.5F } } ).size() != 1 )
      throw std::runtime_error( "Crossing entity not registered in adjacent cell" );
    grid.set( crossing, { .m_minimum = { -9.0F, -9.0F, -9.0F },
                          .m_maximum = { -8.0F, -8.0F, -8.0F } } );
    if ( !grid.candidates( area ).empty() )
      throw std::runtime_error( "Old XYZ cell membership retained" );
  }

  class ColliderProbe final : public engine::Entity, public engine::Collidable
  {
  public:
    explicit ColliderProbe( engine::CollisionShape shape ) : m_shapes{ shape } {}
    auto update( double ) -> void override {}
    auto draw( engine::Renderer& ) const -> void override {}
    [[nodiscard]] auto collisionShapes() const
        -> const std::vector< engine::CollisionShape >& override
    {
      return m_shapes;
    }

  private:
    std::vector< engine::CollisionShape > m_shapes;
  };

  auto verifyCollisionSweep() -> void
  {
    auto movingModel = std::make_shared< engine::Model >( "moving" );
    movingModel->m_collisionShapes.push_back(
        engine::CollisionShape{ .m_halfExtent = { 0.2F, 0.2F, 0.2F } } );
    // A non-model entity can supply collision shapes independently of visuals.
    auto wall = std::make_shared< ColliderProbe >( engine::CollisionShape{
        .m_offset = { 0.0F, 0.0F, 5.0F },
        .m_halfExtent = { 0.025F, 1.0F, 1.0F } } );

    engine::Level level;
    auto moving = std::make_shared< engine::ModelEntity >( movingModel );
    moving->setPosition( { 0.0F, 0.0F, 5.0F } );
    wall->setPosition( { 5.0F, 0.0F, 0.0F } );
    level.add( moving );
    level.add( wall );
    auto noncollidable = std::make_shared< Probe >();
    noncollidable->setPosition( { 1.0F, 0.0F, 5.0F } );
    noncollidable->setDimensions( { 1.0F, 1.0F, 1.0F } );
    level.add( noncollidable );

    const auto& collision = level.collisionHandler();
    const auto hit = collision.cast( *moving, { 100.0F, 0.0F, 0.0F } );
    if ( !hit || hit->m_entityId != wall->id() ||
         std::abs( hit->m_fraction - 0.04775F ) > 0.00001F )
      throw std::runtime_error( "Fast sweep missed thin wall" );
    expectNear( hit->m_normal, { -1.0F, 0.0F, 0.0F } );

    wall->setPosition( { 5.0F, 12.0F, 0.0F } );
    if ( collision.cast( *moving, { 100.0F, 0.0F, 0.0F } ) )
      throw std::runtime_error( "Sweep collided with wall at another height" );

    wall->setPosition( { 5.0F, 0.0F, 0.0F } );
    wall->setRotation( { 0.0F, 1.57079632679F, 0.0F } );
    moving->setPosition( { 10.0F, 0.0F, -5.0F } );
    if ( !collision.cast( *moving, { 0.0F, 0.0F, 10.0F } ) )
      throw std::runtime_error( "Sweep missed rotated offset collider" );
  }

  auto verifyRegistry() -> void
  {
    engine::Level level;
    auto camera = std::make_shared< engine::Camera >();
    camera->setPosition( { 0.0F, 0.0F, -10.0F } );
    level.add( camera );
    level.setActiveCamera( camera );

    auto visible = std::make_shared< Probe >();
    visible->setDimensions( { 4.0F, 4.0F, 4.0F } );
    level.add( visible ); // Spans eight grid cells, draws once.

    auto nearby = std::make_shared< Probe >();
    nearby->setPosition( { 12.0F, 0.0F, 0.0F } );
    nearby->setUpdateMode( engine::UpdateMode::Nearby );
    level.add( nearby );

    auto distant = std::make_shared< Probe >();
    distant->setPosition( { 100.0F, 0.0F, 0.0F } );
    distant->setUpdateMode( engine::UpdateMode::Nearby );
    level.add( distant );

    auto projectile = std::make_shared< Probe >();
    projectile->setPosition( { 100.0F, 0.0F, 0.0F } );
    projectile->setUpdateMode( engine::UpdateMode::Always );
    level.add( projectile );

    auto light = std::make_shared< engine::Light >();
    light->setPosition( { 12.0F, 0.0F, 0.0F } );
    light->setRadius( 5.0F );
    level.add( light );

    level.update( 0.02 );
    if ( visible->updates() != 0 || nearby->updates() != 1 ||
         distant->updates() != 0 || projectile->updates() != 1 )
      throw std::runtime_error( "Unexpected registry update selection" );

    SubmissionRecorder first;
    level.draw( first );
    // One visible object and the light's existing debug box.
    if ( first.boxes() != 2 || first.lights() != 1 )
      throw std::runtime_error( "Unexpected registry draw selection" );

    level.setAspectRatio( 2.0F );
    SubmissionRecorder wide;
    level.draw( wide );
    if ( wide.boxes() != 3 || wide.lights() != 1 )
      throw std::runtime_error( "Wide viewport did not expand draw selection" );
    level.setAspectRatio( 1.0F );

    distant->setPosition( { 1.0F, 0.0F, 0.0F } );
    visible->setVisible( false );
    light->setRadius( 1.0F );

    SubmissionRecorder second;
    level.draw( second );
    if ( second.boxes() != 1 || second.lights() != 0 )
      throw std::runtime_error( "Registry did not reflect changes before draw" );

    level.update( 0.02 );
    if ( distant->updates() != 1 || projectile->updates() != 2 )
      throw std::runtime_error( "Registry did not reflect movement before update" );
  }

  auto verifySubmission() -> void
  {
    const auto model = std::make_shared< const engine::Model >( "submission_fixture" );
    engine::World world;
    auto level = std::make_unique< engine::Level >();
    auto activeCamera = std::make_shared< engine::Camera >();
    level->add( activeCamera );
    level->setActiveCamera( activeCamera );

    if ( level->activeCamera() != activeCamera )
      throw std::runtime_error( "Active camera was not retained" );

    auto actor = std::make_shared< game::Player >( model );
    actor->setPosition( { 1.0F, 2.0F, 3.0F } );
    actor->setMass( 80.0F );
    actor->setWalkSpeed( 4.0F );
    actor->setWalkAcceleration( 20.0F );
    level->add( actor );

    constexpr glm::vec3 cameraOffset{ 10.0F, 10.0F, 10.0F };
    activeCamera->follow( actor, cameraOffset );
    const auto cameraRotation = activeCamera->rotation();
    expectNear( activeCamera->position(), actor->position() + cameraOffset );

    world.add( std::move( level ) );
    world.activateLevel( 0 );

    actor->setWalkDirection( { 1.0F, 0.0F } );
    actor->setRotation( { 0.0F, 1.0F, 0.0F } );
    world.update( 0.02 );
    expectNear( activeCamera->position(), actor->position() + cameraOffset );
    expectNear( activeCamera->rotation(), cameraRotation );
    const auto actorPosition = actor->position();
    const auto viewPosition = activeCamera->viewMatrix() *
                              glm::vec4{ actorPosition, 1.0F };
    expectNear( { viewPosition.x, viewPosition.y, 0.0F }, {} );

    // Following is independent of the entity attachment mechanism.
    actor->setVisible( false );
    if ( !activeCamera->isVisible() )
      throw std::runtime_error( "Following inherited target visibility" );
    actor->setVisible( true );

    SubmissionRecorder renderer;
    world.draw( renderer );

    if ( renderer.models() != 1 || renderer.model() != model.get() ||
         renderer.boxes() != 0 )
      throw std::runtime_error( "Unexpected world draw submission" );

    expectNear( renderer.position(), actor->position() );

    actor->setVisible( false );
    world.draw( renderer );

    if ( renderer.models() != 1 )
      throw std::runtime_error( "Invisible player submitted for drawing" );
  }

  auto verifyCameraProjection( engine::Projection projection, glm::vec3 offset )
      -> void
  {
    const auto model = std::make_shared< const engine::Model >( "camera_fixture" );
    const auto target = std::make_shared< const game::Player >( model );
    engine::Camera camera;
    camera.setProjection( projection );
    camera.follow( target, offset );

    const auto baseProjection = camera.projectionMatrix( 1.0F );
    camera.zoom( 2.0F );
    const auto zoomedProjection = camera.projectionMatrix( 1.0F );
    expectNear( { zoomedProjection[ 0 ][ 0 ], zoomedProjection[ 1 ][ 1 ], 0.0F },
                { 2.0F * baseProjection[ 0 ][ 0 ],
                  2.0F * baseProjection[ 1 ][ 1 ], 0.0F } );
    camera.zoom( 1.0F );

    const auto matrix = camera.projectionMatrix( 1.0F ) * camera.viewMatrix();
    const auto center = matrix * glm::vec4{ 0.0F, 0.0F, 0.0F, 1.0F };
    expectNear( { center.x / center.w, center.y / center.w, 0.0F }, {} );

    for ( int y = -1; y <= 1; ++y )
    {
      for ( int x = -1; x <= 1; ++x )
      {
        const glm::vec2 input{ static_cast< float >( x ),
                               static_cast< float >( y ) };
        const auto ground = camera.screenToGroundDirection( input );

        if ( x == 0 && y == 0 )
        {
          expectNear( { ground.x, 0.0F, ground.y }, {} );
          continue;
        }

        const auto clip = matrix * glm::vec4{ ground.x, 0.0F, -ground.y, 1.0F };
        const glm::vec2 screen{ clip.x / clip.w, clip.y / clip.w };
        const auto actual = glm::normalize( screen );
        const auto expected = glm::normalize( input );
        expectNear( { actual.x, actual.y, 0.0F },
                    { expected.x, expected.y, 0.0F } );
        expectNear( { glm::length( ground ), 0.0F, 0.0F },
                    { 1.0F, 0.0F, 0.0F } );
      }
    }
  }

  auto verifyExpiredFollowTarget() -> void
  {
    const auto model = std::make_shared< const engine::Model >( "expired_target" );
    engine::Camera camera;
    {
      const auto target = std::make_shared< game::Player >( model );
      camera.follow( target, { 10.0F, 10.0F, 10.0F } );
    }
    const auto position = camera.position();
    camera.update( 0.02 );
    expectNear( camera.position(), position );
    const auto view = camera.viewMatrix();
    const auto eye = view * glm::vec4{ position, 1.0F };
    expectNear( { eye.x, eye.y, eye.z }, {} );
  }

  auto verifyMovement() -> void
  {
    constexpr double dt = 0.02;
    const auto model = std::make_shared< const engine::Model >( "movement_fixture" );
    engine::World world;
    auto level = std::make_unique< engine::Level >();
    auto actor = std::make_shared< game::Player >( model );
    actor->setMass( 80.0F );
    actor->setWalkSpeed( 4.0F );
    actor->setWalkAcceleration( 20.0F );
    level->add( actor );
    world.add( std::move( level ) );
    world.activateLevel( 0 );

    actor->setWalkDirection( { 1.0F, 0.0F } );
    expectNear( actor->position(), {} );
    expectNear( actor->velocity(), {} );
    world.update( dt );
    expectNear( actor->velocity(), { 0.4F, 0.0F, 0.0F } );
    expectNear( actor->position(), { 0.004F, 0.0F, 0.0F } );
    for ( int i = 1; i < 10; ++i ) world.update( dt );
    expectNear( actor->velocity(), { 4.0F, 0.0F, 0.0F } );
    expectNear( actor->position(), { 0.4F, 0.0F, 0.0F } );

    actor->setWalkDirection( {} );
    for ( int i = 0; i < 10; ++i ) world.update( dt );
    expectNear( actor->velocity(), {} );
    expectNear( actor->position(), { 0.8F, 0.0F, 0.0F } );

    actor->setPosition( {} );
    actor->setVelocity( { 0.0F, 3.0F, 0.0F } );
    actor->setAcceleration( { 0.0F, -10.0F, 0.0F } );
    actor->setWalkDirection( { 1.0F, 1.0F } );
    for ( int i = 0; i < 10; ++i ) world.update( dt );
    const auto diagonal = std::sqrt( 8.0F );
    expectNear( actor->velocity(), { diagonal, 1.0F, -diagonal } );
    expectNear( actor->position(),
                { diagonal * 0.1F, 0.4F, -diagonal * 0.1F } );

    const auto before = actor->position();
    actor->setMass( 0.0F );
    world.update( dt );
    expectNear( actor->position(), before );
  }
}  // namespace

auto main() -> int
{
  try
  {
    verifyMovement();
    verifyTriggerQueue();
    verifySpatialGrid();
    verifyCollisionSweep();
    verifyRegistry();
    verifySubmission();
    verifyExpiredFollowTarget();
    for ( const auto projection : { engine::Projection::Orthographic,
                                     engine::Projection::Perspective,
                                     engine::Projection::Telephoto } )
    {
      verifyCameraProjection( projection, { 10.0F, 10.0F, 10.0F } );
      verifyCameraProjection( projection, { -6.0F, 12.0F, 8.0F } );
      verifyCameraProjection( projection, { 0.0F, 15.0F, 0.0F } );
    }
    std::cout << "Fixed-tick movement and world draw submission verified.\n";
    return EXIT_SUCCESS;
  }
  catch ( const std::exception& error )
  {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}
