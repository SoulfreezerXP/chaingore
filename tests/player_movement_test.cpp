#include <cmath>
#include <cstdlib>
#include <exception>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <utility>

#include "engine/level.h"
#include "engine/model.h"
#include "engine/world.h"
#include "game/player.h"

namespace
{
  auto expectNear( glm::vec3 actual, glm::vec3 expected ) -> void
  {
    if ( !( glm::length( actual - expected ) < 0.0001F ) )
    {
      throw std::runtime_error( "Unexpected integrated movement" );
    }
  }

  auto verifyMovement() -> void
  {
    constexpr double dt = 0.02;
    const engine::Model model{ "movement_fixture" };
    engine::World world;
    auto level = std::make_unique< engine::Level >();
    auto player = std::make_unique< game::Player >( model );
    player->setMass( 80.0F );
    player->setWalkSpeed( 4.0F );
    player->setWalkAcceleration( 20.0F );
    auto* actor = player.get();
    level->add( std::move( player ) );
    world.add( std::move( level ) );
    world.activateLevel( 0 );

    actor->setWalkDirection( { 1.0F, 0.0F } );
    expectNear( actor->position(), {} );
    expectNear( actor->velocity(), {} );
    world.update( dt );
    expectNear( actor->velocity(), { 0.4F, 0.0F, 0.0F } );
    expectNear( actor->position(), { 0.004F, 0.0F, 0.0F } );
    for ( int i = 1; i < 10; ++i )
    {
      world.update( dt );
    }
    expectNear( actor->velocity(), { 4.0F, 0.0F, 0.0F } );
    expectNear( actor->position(), { 0.4F, 0.0F, 0.0F } );

    actor->setWalkDirection( {} );
    for ( int i = 0; i < 10; ++i )
    {
      world.update( dt );
    }
    expectNear( actor->velocity(), {} );
    expectNear( actor->position(), { 0.8F, 0.0F, 0.0F } );

    actor->setPosition( {} );
    actor->setVelocity( { 0.0F, 3.0F, 0.0F } );
    actor->setAcceleration( { 0.0F, -10.0F, 0.0F } );
    actor->setWalkDirection( { 1.0F, 1.0F } );
    for ( int i = 0; i < 10; ++i )
    {
      world.update( dt );
    }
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
    std::cout << "Fixed-tick player movement verified.\n";
    return EXIT_SUCCESS;
  }
  catch ( const std::exception& error )
  {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
  }
}
