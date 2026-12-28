#include "engine/game/entity.h"

#include <glm/ext/matrix_float3x3.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/matrix.hpp>

// GLM's Y-X-Z Euler conversions are part of its GTX extension.
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/euler_angles.hpp>
#include <memory>
#include <stdexcept>
#include <vector>

#include "engine/game/collidable.h"
#include "engine/game/level.h"
#include "engine/game/trigger.h"

namespace engine::game
{
  namespace
  {
    auto nextEntityId() -> EntityId
    {
      static EntityId nextId{ 1 };

      return nextId++;
    }

    // Entity hierarchies are shallow; recursion avoids a heap-allocated traversal stack.
    template< typename Node, typename Children, typename Action >
    // NOLINTNEXTLINE(misc-no-recursion)
    auto traverse( Node& root, const Children& children, const Action& action ) -> void
    {
      action( root );

      if ( const auto* links = children( root ) )
        for ( auto* child : *links )
          traverse( *child, children, action );
    }

    auto rotationMatrix( glm::vec3 rotation ) -> glm::mat3
    {
      return glm::mat3{ glm::eulerAngleYXZ( rotation.y, rotation.x, rotation.z ) };
    }

    auto rotationAngles( const glm::mat3& matrix ) -> glm::vec3
    {
      glm::vec3 rotation{ 0.0F };
      glm::extractEulerAngleYXZ( glm::mat4{ matrix }, rotation.y, rotation.x, rotation.z );
      return rotation;
    }
  }  // namespace

  Entity::Entity() : m_id{ nextEntityId() }
  {
  }

  auto Entity::bindToLevel( Level& level ) noexcept -> void
  {
    m_level = &level;
  }

  auto Entity::level() const -> const Level&
  {
    if ( !m_level )
      throw std::logic_error( "Entity has no owning level" );
    return *m_level;
  }

  auto Entity::sharesLevel( const Entity& other ) const -> bool
  {
    return m_level && other.m_level == m_level;
  }

  auto Entity::id() const -> EntityId
  {
    return m_id;
  }

  auto Entity::position() const -> glm::vec3
  {
    return m_position;
  }

  auto Entity::rotation() const -> glm::vec3
  {
    return m_rotation;
  }

  auto Entity::dimensions() const -> glm::vec3
  {
    return m_dimensions;
  }

  auto Entity::maxDimensions() const -> glm::vec3
  {
    return m_dimensions;
  }

  auto Entity::opacity() const -> float
  {
    float result = m_opacity;
    for ( auto* links = m_attachments.get(); links && links->m_parent;
          links = links->m_parent->m_attachments.get() )
      result *= links->m_parent->m_opacity;
    return result;
  }

  auto Entity::isVisible() const -> bool
  {
    for ( const auto* entity = this; entity != nullptr;
          entity = entity->m_attachments ? entity->m_attachments->m_parent : nullptr )
    {
      if ( !entity->m_visible )
        return false;
    }

    return true;
  }

  auto Entity::updatePolicy() const -> UpdatePolicy
  {
    return m_updatePolicy;
  }

  auto Entity::setUpdatePolicy( UpdatePolicy policy ) -> void
  {
    if ( m_updatePolicy != policy )
    {
      m_updatePolicy = policy;
      updateLevelRegistry();
    }
  }

  auto Entity::castsShadow() const -> bool
  {
    return m_castsShadow;
  }

  auto Entity::setCastsShadow( bool enabled ) -> void
  {
    m_castsShadow = enabled;
  }

  auto Entity::updateLevelRegistry() -> void
  {
    if ( m_level )
      m_level->updateLevelRegistry( *this );
  }

  auto Entity::updateCollisionState() -> void
  {
    if ( m_level )
      m_level->updateCollisionState( *this );
  }

  auto Entity::trigger( Entity& target, TriggerType type ) -> void
  {
    if ( !sharesLevel( target ) )
      throw std::invalid_argument( "Trigger entities must belong to the same level" );

    m_level->queueTrigger( *this, target, type );
  }

  auto Entity::onTrigger( const std::vector< Trigger >& ) -> void
  {
  }

  auto Entity::setPosition( glm::vec3 position ) -> void
  {
    if ( m_position == position )
      return;

    if ( m_attachments && m_attachments->m_parent )
      throw std::logic_error( "Detach an attached entity before moving it independently" );

    if ( m_level )
    {
      if ( const auto* collidable = dynamic_cast< const Collidable* >( this );
           collidable && !collidable->collisionShapes().empty() )
        position = m_level->resolveMovement( *this, *collidable, position );
    }

    if ( m_position != position )
    {
      m_position = position;
      updateCollisionState();
      updateAttachments();
    }
  }

  auto Entity::setRotation( glm::vec3 rotation ) -> void
  {
    if ( m_rotation != rotation )
    {
      if ( m_attachments && m_attachments->m_parent )
        throw std::logic_error( "Detach an attached entity before rotating it independently" );

      // Rotation is not physically constrained; still detect Enter/Exit.
      m_rotation = rotation;
      updateCollisionState();
      updateAttachments();
    }
  }

  auto Entity::setDimensions( glm::vec3 dimensions ) -> void
  {
    if ( m_dimensions != dimensions )
    {
      m_dimensions = dimensions;
      updateLevelRegistry();
    }
  }

  auto Entity::setOpacity( float opacity ) -> void
  {
    if ( !( opacity >= 0.0F && opacity <= 1.0F ) )
      throw std::invalid_argument( "Opacity must be in [0, 1]" );
    m_opacity = opacity;
  }

  auto Entity::setVisible( bool visible ) -> void
  {
    m_visible = visible;
  }

  auto Entity::velocity() const -> glm::vec3
  {
    return m_velocity;
  }

  auto Entity::acceleration() const -> glm::vec3
  {
    return m_acceleration;
  }

  auto Entity::angularVelocity() const -> glm::vec3
  {
    return m_angularVelocity;
  }

  auto Entity::mass() const -> float
  {
    return m_mass;
  }

  auto Entity::setVelocity( glm::vec3 velocity ) -> void
  {
    m_velocity = velocity;
  }

  auto Entity::setAcceleration( glm::vec3 acceleration ) -> void
  {
    m_acceleration = acceleration;
  }

  auto Entity::setAngularVelocity( glm::vec3 angularVelocity ) -> void
  {
    m_angularVelocity = angularVelocity;
  }

  auto Entity::setMass( float mass ) -> void
  {
    if ( !( mass >= 0.0F ) )
      throw std::invalid_argument( "Mass must be non-negative" );

    m_mass = mass;
  }

  Entity::~Entity()
  {
    detachFromParent();

    while ( m_attachments && !m_attachments->m_children.empty() )
      detachChild( *m_attachments->m_children.back() );
  }

  auto Entity::attachChild( Entity& child ) -> void
  {
    if ( child.m_attachments && child.m_attachments->m_parent == this )
      return;

    for ( const auto* ancestor = this; ancestor != nullptr;
          ancestor = ancestor->m_attachments ? ancestor->m_attachments->m_parent : nullptr )
      if ( ancestor == &child )
        return;

    if ( !sharesLevel( child ) )
      throw std::invalid_argument( "Attached entities must belong to the same level" );

    const auto inverse = glm::transpose( rotationMatrix( m_rotation ) );
    const auto relativePosition = inverse * ( child.m_position - m_position );
    const auto relativeRotation = rotationAngles( inverse * rotationMatrix( child.m_rotation ) );

    child.detachFromParent();

    if ( !m_attachments )
      m_attachments = std::make_unique< Attachments >();
    if ( !child.m_attachments )
      child.m_attachments = std::make_unique< Attachments >();

    m_attachments->m_children.push_back( &child );
    child.m_attachments->m_parent = this;
    child.m_attachments->m_relativePosition = relativePosition;
    child.m_attachments->m_relativeRotation = relativeRotation;
  }

  auto Entity::detachChild( Entity& child ) -> void
  {
    if ( !child.m_attachments || child.m_attachments->m_parent != this )
      return;

    std::erase( m_attachments->m_children, &child );
    child.m_attachments->m_parent = nullptr;

    if ( child.m_attachments->m_children.empty() )
      child.m_attachments.reset();

    if ( !m_attachments->m_parent && m_attachments->m_children.empty() )
      m_attachments.reset();
  }

  auto Entity::detachFromParent() -> void
  {
    if ( m_attachments && m_attachments->m_parent )
      m_attachments->m_parent->detachChild( *this );
  }

  auto Entity::updateAttachments() -> void
  {
    if ( !m_attachments || m_attachments->m_children.empty() )
      return;

    traverse( *this,
              []( const Entity& node ) -> const std::vector< Entity* >*
              {
                return node.m_attachments ? &node.m_attachments->m_children : nullptr;
              },
              []( Entity& node ) -> void
              {
                if ( !node.m_attachments || !node.m_attachments->m_parent )
                  return;

                const auto& link = *node.m_attachments;
                const auto& parent = *link.m_parent;
                const auto matrix = rotationMatrix( parent.m_rotation );
                node.m_position = parent.m_position + matrix * link.m_relativePosition;
                node.m_rotation = rotationAngles( matrix * rotationMatrix( link.m_relativeRotation ) );

                // Inherited movement is kinematic, without independent collision resolution.
                node.updateCollisionState();
              } );
  }
}  // namespace engine::game
