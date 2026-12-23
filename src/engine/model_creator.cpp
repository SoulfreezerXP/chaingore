#include "engine/model_creator.h"

#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "engine/game/collision_shape.h"
#include "engine/game/material.h"
#include "engine/game/mesh.h"
#include "engine/game/model.h"
#include "engine/game/model_shape.h"

namespace engine
{
  auto ModelCreator::create( std::string id, game::ModelShape shape,
                             glm::vec3 dimensions,
                             std::shared_ptr< const game::Material > material ) -> game::Model
  {
    if ( shape != game::ModelShape::Box )
      throw std::invalid_argument( "Unsupported model shape" );

    auto mesh = game::Mesh::createBox( dimensions );
    const auto half = dimensions * 0.5F;

    game::Model model{ std::move( id ) };
    model.m_parts.emplace_back( std::move( mesh ), std::move( material ) );
    model.m_collisionShapes.push_back( game::CollisionShape{ .m_halfExtent = half } );

    model.updateLocalCenter();

    return model;
  }
}  // namespace engine
