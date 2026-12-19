#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/quaternion_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <memory>
#include <numbers>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/CollisionHandler.h"
#include "engine/ObjectId.h"
#include "engine/Model3D.h"
#include "engine/RenderQueue.h"

namespace engine
{
class GameLevelRuntime;
class GameLevel;

enum class UpdateMode : std::uint8_t
{
  Static,
  Nearby,
  Always
};

struct VisualBounds
{
  glm::vec3 center{};
  glm::vec3 extent{};
  // Authored conservative bounds for animated objects.
  bool includeHierarchy{ true };
};

// A primitive has its own visual geometry; collision is independent.
struct PrimitiveVisual
{
  Mesh mesh{ Mesh::Box };
  MaterialID material{};
  glm::vec3 offset{};
  glm::vec3 size{ 1.F };
  bool transparent{};
};

struct Fragment
{
  CollisionShape collider{};
  ModelRef model{};
  std::optional<PrimitiveVisual> primitive{};
  MaterialID debrisMaterial{};
};
using FragmentLayout = std::vector<Fragment>;
using FragmentLayoutRef = std::shared_ptr<const FragmentLayout>;

// Absent on an intact object. This is the only mutable destruction state.
// Surviving indices stay sorted in authored order and are directly reusable
// by collision and render submission, without a renderer-side subtraction.
class DestructionLayer3D
{
public:
  explicit DestructionLayer3D( std::size_t fragments )
  {
    m_surviving.reserve( fragments );
    for ( std::size_t i = 0; i < fragments; ++i ) m_surviving.push_back( i );
  }
  [[nodiscard]] auto contains( std::size_t index ) const -> bool
  {
    return std::ranges::binary_search( m_surviving, index );
  }
  [[nodiscard]] auto surviving() const -> std::span<const std::size_t>
  {
    return m_surviving;
  }
  auto remove( std::size_t index ) -> bool
  {
    const auto found = std::ranges::lower_bound( m_surviving, index );
    if ( found == m_surviving.end() || *found != index ) return false;
    m_surviving.erase( found );
    return true;
  }

private:
  std::vector<std::size_t> m_surviving;
};

struct LightProperties3D
{
  float radius{};
  glm::vec4 colorStrength{};
};

// Local pose; the owner supplies the parent transform. No parent pointer,
// no duplicate update registration, and no renderer dependencies.
class GameObject
{
public:
  GameObject() = default;
  GameObject( const GameObject& ) = delete;
  auto operator=( const GameObject& ) -> GameObject& = delete;
  GameObject( GameObject&& other ) noexcept
  {
    *this = std::move( other );
  }
  auto operator=( GameObject&& other ) noexcept -> GameObject&
  {
    if ( this == &other ) return *this;
    // A level root has stable identity for its entire registration.
    // Move the shared_ptr, never the object behind it.
    if ( m_level || other.m_level ) std::terminate();
    m_change = std::move( other.m_change );
    m_updateMode = other.m_updateMode;
    m_visualBounds = other.m_visualBounds;
    m_damageQuery = other.m_damageQuery;
    m_sceneVisible = other.m_sceneVisible;
    m_collisionEnabled = other.m_collisionEnabled;
    m_lightsEnabled = other.m_lightsEnabled;
    m_snapshot = other.m_snapshot;
    m_previousPosition = other.m_previousPosition;
    m_previousRotation = other.m_previousRotation;
    m_previousScale = other.m_previousScale;
    m_basis = other.m_basis;
    m_id = other.m_id;
    m_position = other.m_position;
    m_rotation = other.m_rotation;
    m_scale = other.m_scale;
    m_tint = other.m_tint;
    m_primitive = other.m_primitive;
    m_model = std::move( other.m_model );
    m_animation = std::move( other.m_animation );
    m_shapes = std::move( other.m_shapes );
    m_fragments = std::move( other.m_fragments );
    m_destruction = std::move( other.m_destruction );
    m_light = other.m_light;
    m_attachments = std::move( other.m_attachments );
    return *this;
  }

  // Logical level properties, never an index or GPU resource.
  auto setUpdateMode( UpdateMode mode ) -> void
  {
    m_updateMode = mode;
    markChanged( Change::Structure );
  }
  auto setVisualBounds( VisualBounds bounds ) -> void
  {
    m_visualBounds = bounds;
    markChanged( Change::Structure );
  }
  auto setSceneVisible( bool visible ) -> void
  {
    m_sceneVisible = visible;
    markChanged( Change::Structure );
  }
  auto setLightsEnabled( bool enabled ) -> void
  {
    if ( m_lightsEnabled == enabled ) return;
    m_lightsEnabled = enabled;
    markChanged( Change::Structure );
  }
  auto setCollisionEnabled( bool enabled ) -> void
  {
    m_collisionEnabled = enabled;
    markChanged( Change::Structure );
  }
  [[nodiscard]] auto collisionEnabled() const -> bool { return m_collisionEnabled; }
  [[nodiscard]] auto damageQueryable() const -> bool { return m_damageQuery.has_value(); }
  [[nodiscard]] auto damageCollider() const -> std::optional<CompoundCollider>
  {
    if ( !m_damageQuery ) return {};
    return damageColliderInWorld( localTransform(), *m_damageQuery );
  }

  auto setDamageQueryable( bool coarseWhenIntact ) -> void
  {
    m_damageQuery = coarseWhenIntact;
    markChanged( Change::Structure );
  }

  [[nodiscard]] auto id() const -> ObjectId
  {
    return m_id;
  }
  auto setId( ObjectId value ) -> void
  {
    if ( !m_level && ( !m_change || !m_change->pending ) ) m_id = value;
  }
  [[nodiscard]] auto position() const -> const glm::vec3&
  {
    return m_position;
  }
  auto setPosition( const glm::vec3& value ) -> void
  {
    if ( m_position == value ) return;
    m_position = value;
    markChanged( m_change && m_change->root == this ? Change::Translation : Change::ChildPose );
  }
  [[nodiscard]] auto rotation() const -> const glm::vec3&
  {
    return m_rotation;
  }
  auto setRotation( const glm::vec3& value ) -> void
  {
    if ( m_rotation == value ) return;
    m_rotation = value;
    markChanged( m_change && m_change->root == this ? Change::RootPose : Change::ChildPose );
  }
  [[nodiscard]] auto scale() const -> const glm::vec3&
  {
    return m_scale;
  }
  auto setScale( const glm::vec3& value ) -> void
  {
    if ( m_scale == value ) return;
    m_scale = value;
    markChanged( m_change && m_change->root == this ? Change::RootPose : Change::ChildPose );
  }
  [[nodiscard]] auto model() const -> const ModelRef&
  {
    return m_model;
  }
  [[nodiscard]] auto tint() const -> glm::vec4
  {
    return m_tint;
  }
  auto setTint( glm::vec4 tint ) -> void
  {
    m_tint = tint;
  }
  auto setPrimitive( PrimitiveVisual visual ) -> void
  {
    m_primitive = visual;
    m_model.reset();
    m_animation.reset();
    markChanged( Change::Structure );
  }
  [[nodiscard]] auto primitive() const -> const std::optional<PrimitiveVisual>&
  {
    return m_primitive;
  }
  auto setModel( ModelRef value ) -> void
  {
    m_primitive.reset();
    m_model = std::move( value );
    m_animation.reset();
    markChanged( Change::Structure );
  }
  auto advanceAnimation( std::string_view name, float seconds,
                         float fadeSeconds = .18F,
                         AnimationOptions options = {} ) -> void
  {
    if ( !m_model || !m_model->skeleton ) return;
    const auto& skeleton = *m_model->skeleton;
    const auto clip = skeleton.findClip( name );
    if ( !clip ) return;
    if ( !m_animation ) m_animation = std::make_unique<AnimationPlayback>();
    m_animation->advance( skeleton, *clip, seconds, fadeSeconds, options );
  }
  [[nodiscard]] auto animationFinished() const -> bool
  {
    return m_animation && m_model && m_model->skeleton &&
           m_animation->finished( *m_model->skeleton );
  }
  // The intact local collider never becomes a scratch buffer for a query.
  // Empty intact shapes use the existing fine fragment geometry, if any.
  auto setCollision( std::vector<CollisionShape> shapes ) -> void
  {
    m_shapes = std::move( shapes );
    markChanged( Change::Structure );
  }
  [[nodiscard]] auto collisionInWorld( const glm::mat4& world ) const
      -> std::optional<CompoundCollider>
  {
    if ( damaged() || ( m_shapes.empty() && m_fragments ) )
      return transformCollider( world, survivingCollider( CollisionType::Blocking ).shapes );
    return transformCollider( world, m_shapes );
  }
  // Preserve the established coarse/fine damage query choices. Both
  // projections read the same object; neither can change its definition.
  [[nodiscard]] auto damageColliderInWorld( const glm::mat4& world,
                                            bool coarseWhenIntact ) const
      -> std::optional<CompoundCollider>
  {
    if ( coarseWhenIntact && !damaged() && !m_shapes.empty() )
    {
      auto shapes = m_shapes;
      for ( auto& shape : shapes ) shape.type = CollisionType::NonBlocking;
      return transformCollider( world, shapes );
    }
    return transformCollider( world, survivingCollider( CollisionType::NonBlocking ).shapes );
  }
  [[nodiscard]] auto light() const -> const std::optional<LightProperties3D>&
  {
    return m_light;
  }
  auto setLight( const LightProperties3D& value ) -> void
  {
    const bool added = !m_light;
    m_light = value;
    markChanged( added ? Change::Structure : Change::Light );
  }
  [[nodiscard]] auto attachments() const -> const std::vector<GameObject>&
  {
    return m_attachments;
  }
  auto attach( GameObject child ) -> void
  {
    child.snapshot();
    m_attachments.push_back( std::move( child ) );
    m_attachments.back().bindChanges( m_change );
    markChanged( Change::Structure );
  }
  [[nodiscard]] auto child( std::size_t index ) -> GameObject&
  {
    return m_attachments.at( index );
  }
  [[nodiscard]] auto child( std::size_t index ) const -> const GameObject&
  {
    return m_attachments.at( index );
  }
  auto clearAttachments() -> void
  {
    m_attachments.clear();
    markChanged( Change::Structure );
  }

  auto snapshot() -> void
  {
    std::vector<GameObject*> pending;
    auto* node = this;
    while ( true )
    {
      node->m_previousPosition = node->m_position;
      node->m_previousRotation = node->m_rotation;
      node->m_previousScale = node->m_scale;
      if ( node->m_animation ) node->m_animation->snapshot();
      node->m_snapshot = true;
      for ( auto& child : node->m_attachments ) pending.push_back( &child );
      if ( pending.empty() ) break;
      node = pending.back();
      pending.pop_back();
    }
  }
  [[nodiscard]] auto xy() const -> glm::vec2
  {
    return glm::vec2{ m_position };
  }
  [[nodiscard]] auto interpolatedPosition( float alpha ) const -> glm::vec3
  {
    return m_snapshot ? glm::mix( m_previousPosition, m_position, alpha )
                      : m_position;
  }
  [[nodiscard]] auto yaw( float alpha = 1.F ) const -> float
  {
    if ( !m_snapshot || alpha == 1.F ) return m_rotation.x;
    return m_previousRotation.x +
           alpha * std::remainder( m_rotation.x - m_previousRotation.x,
                                   2.F * std::numbers::pi_v<float> );
  }
  [[nodiscard]] auto localTransform( float alpha = 1.F ) const -> glm::mat4
  {
    const auto orientation = []( glm::vec3 angles ) -> glm::quat
    {
      return glm::quat{ glm::vec3{ angles.z, angles.y, angles.x } };
    };
    auto rotation = orientation( m_rotation );
    if ( m_snapshot && alpha != 1.F )
      rotation =
          glm::slerp( orientation( m_previousRotation ), rotation, alpha );
    const auto scale =
        m_snapshot ? glm::mix( m_previousScale, m_scale, alpha ) : m_scale;
    return glm::scale(
        glm::translate( glm::mat4{ 1.F }, interpolatedPosition( alpha ) ) *
            m_basis * glm::mat4_cast( rotation ),
        scale );
  }
  [[nodiscard]] auto worldTransform( const glm::mat4& parent,
                                     float alpha = 1.F ) const -> glm::mat4
  {
    return parent * localTransform( alpha );
  }
  auto detach( ObjectId childId, const glm::mat4& parent = glm::mat4{ 1.F } )
      -> std::optional<GameObject>
  {
    for ( auto it = m_attachments.begin(); it != m_attachments.end(); ++it )
    {
      if ( it->id() != childId ) continue;
      auto child = std::move( *it );
      m_attachments.erase( it );
      child.bindChanges( nullptr );
      markChanged( Change::Structure );
      const auto pose = child.worldTransform( worldTransform( parent ) );
      child.m_position = glm::vec3{ pose[ 3 ] };
      // Retain the complete linear basis, including shear after nonuniform
      // scaling.
      child.m_basis = pose;
      child.m_basis[ 3 ] = glm::vec4{ 0, 0, 0, 1 };
      child.m_rotation = {};
      child.m_scale = glm::vec3{ 1.F };
      child.snapshot();
      return child;
    }
    return {};
  }
  auto setChildPose( std::size_t index, glm::vec3 position, glm::vec3 rotation,
                     glm::vec3 scale ) -> void
  {
    auto& child = m_attachments.at( index );
    child.setPosition( position );
    child.setRotation( rotation );
    child.setScale( scale );
  }
  template <class Visitor>
  auto visit( const glm::mat4& parent, float alpha,
              const Visitor& visitor ) const -> void
  {
    struct Entry
    {
      const GameObject* node;
      glm::mat4 pose;
    };
    std::vector<Entry> pending;
    Entry current{ .node = this, .pose = worldTransform( parent, alpha ) };
    while ( true )
    {
      visitor( *current.node, current.pose );
      for ( const auto& child : current.node->m_attachments )
        pending.push_back(
            { .node = &child,
              .pose = child.worldTransform( current.pose, alpha ) } );
      if ( pending.empty() ) break;
      current = pending.back();
      pending.pop_back();
    }
  }
  template <class Predicate>
  auto submitHierarchy( RenderQueue& queue, const Predicate& visible ) const -> void
  {
    visit( glm::mat4{ 1.F }, queue.alpha(),
           [ & ]( const GameObject& node, const glm::mat4& world ) -> void
           {
             if ( visible( node ) ) node.submitVisual( queue, world );
           } );
  }

  auto submitHierarchy( RenderQueue& queue ) const -> void
  {
    submitHierarchy( queue, []( const GameObject& ) -> bool { return true; } );
  }

  // Layout definitions are immutable and can be shared across instances.
  auto setFragmentLayout( FragmentLayoutRef layout ) -> void
  {
    m_fragments = std::move( layout );
    m_destruction.reset();
    markChanged( Change::Structure );
  }
  [[nodiscard]] auto fragments() const -> const FragmentLayout&
  {
    static const FragmentLayout empty;
    return m_fragments ? *m_fragments : empty;
  }
  template <class Visitor>
  auto visitSurvivingFragments( const Visitor& visitor ) const -> void
  {
    const auto& parts = fragments();
    if ( m_destruction )
    {
      std::size_t active = 0;
      for ( const auto i : m_destruction->surviving() )
        visitor( i, active++, parts.at( i ) );
    }
    else
      for ( std::size_t i = 0; i < parts.size(); ++i )
        visitor( i, i, parts.at( i ) );
  }
  [[nodiscard]] auto survivingCollider( CollisionType type ) const
      -> CompoundCollider
  {
    CompoundCollider result{ .id = m_id, .position = m_position, .shapes = {} };
    result.shapes.reserve( fragments().size() );
    visitSurvivingFragments(
        [ & ]( std::size_t, std::size_t, const Fragment& part ) -> void
        {
          auto shape = part.collider;
          shape.type = type;
          result.shapes.push_back( shape );
        } );
    return result;
  }
  [[nodiscard]] auto damaged() const -> bool
  {
    return m_destruction.has_value();
  }
  [[nodiscard]] auto fragmentAlive( std::size_t index ) const -> bool
  {
    return index < fragments().size() &&
           ( !m_destruction || m_destruction->contains( index ) );
  }
  auto destroyFragment( std::size_t index ) -> bool
  {
    const auto count = fragments().size();
    if ( index >= count ) return false;
    if ( !m_destruction ) m_destruction.emplace( count );
    const bool removed = m_destruction->remove( index );
    if ( removed ) markChanged( Change::Structure );
    return removed;
  }
  // Submit actual remaining geometry; the renderer never receives damage
  // information. Owner traversal and gameplay visibility stay with the caller.
  auto submitVisual( RenderQueue& queue, const glm::mat4& world ) const -> void
  {
    const auto submit = [ & ]( const ModelRef& model,
                              const std::optional<PrimitiveVisual>& primitive ) -> void
    {
      if ( model )
      {
        Instance instance{ .position = glm::vec3{ world[ 3 ] },
                           .color = m_tint, .world = world };
        if ( model->skeleton )
        {
          instance.skinPose = std::make_shared<const std::vector<glm::mat4>>(
              model == m_model && m_animation
                  ? m_animation->skin( *model->skeleton, m_snapshot ? queue.alpha() : 1.F )
                  : sampleSkin( *model->skeleton, std::nullopt, 0.F ) );
        }
        queue.addModel( model->id, instance );
      }
      if ( primitive )
      {
        const auto pose = glm::scale( glm::translate( world, primitive->offset ),
                                      primitive->size );
        const Instance instance{
            .position = glm::vec3{ pose[ 3 ] },
            .scale = { glm::length( glm::vec3{ pose[ 0 ] } ),
                       glm::length( glm::vec3{ pose[ 1 ] } ),
                       glm::length( glm::vec3{ pose[ 2 ] } ) },
            .material = primitive->material, .color = m_tint, .world = pose };
        if ( primitive->transparent ) queue.addTransparent( instance );
        else queue.add( primitive->mesh, instance );
      }
    };
    if ( damaged() )
      visitSurvivingFragments(
          [ & ]( std::size_t, std::size_t, const Fragment& fragment ) -> void
          {
            submit( fragment.model, fragment.primitive );
          } );
    else
      submit( m_model, m_primitive );
  }
  // Derived world-space snapshots for every collidable node. The spatial
  // index remains a passive consumer and does not own GameObjects.
  [[nodiscard]] auto worldColliders() const -> std::optional<std::vector<CompoundCollider>>
  {
    std::vector<CompoundCollider> result;
    bool valid = true;
    visit( glm::mat4{ 1.F }, 1.F,
           [ & ]( const GameObject& node, const glm::mat4& world ) -> void
           {
             if ( !node.m_collisionEnabled || ( node.m_shapes.empty() && !node.m_fragments ) ) return;
             auto collider = node.collisionInWorld( world );
             if ( !collider ) valid = false;
             else if ( !collider->shapes.empty() )
               result.push_back( std::move( *collider ) );
           } );
    if ( !valid ) return {};
    return result;
  }

private:
  friend class GameLevelRuntime;
  friend class GameLevel;

  enum class Change : std::uint8_t
  {
    Translation = 1U,
    RootPose = 2U,
    ChildPose = 4U,
    Structure = 8U,
    Light = 16U
  };
  // Owned by GameLevelRuntime, one notification record per registered root.
  // Never owns an object. Bound only while the level is active.
  struct ChangeState
  {
    GameObject* root{};
    std::vector<ObjectId>* pending{};
    unsigned flags{};
  };

  auto markChanged( Change change ) -> void
  {
    if ( !m_change || !m_change->pending ) return;
    if ( m_change->flags == 0U ) m_change->pending->push_back( m_change->root->id() );
    m_change->flags |= static_cast<unsigned>( change );
  }
  auto bindChanges( const std::shared_ptr<ChangeState>& state ) -> void
  {
    std::vector<GameObject*> pending;
    auto* node = this;
    while ( true )
    {
      node->m_change = state;
      for ( auto& child : node->m_attachments ) pending.push_back( &child );
      if ( pending.empty() ) break;
      node = pending.back();
      pending.pop_back();
    }
  }

  [[nodiscard]] auto transformCollider( const glm::mat4& world,
                                        std::span<const CollisionShape> shapes ) const
      -> std::optional<CompoundCollider>
  {
    CompoundCollider result{
        .id = m_id, .position = glm::vec3{ world[ 3 ] }, .shapes = {} };
    result.shapes.reserve( shapes.size() );
    for ( const auto& shape : shapes )
    {
      const auto angles = shape.rotation;
      const auto basis = world * glm::mat4_cast( glm::quat{ glm::vec3{
                                     angles.z, angles.y, angles.x } } );
      const glm::vec3 x{ basis[ 0 ] }, y{ basis[ 1 ] }, z{ basis[ 2 ] };
      const glm::vec3 lengths{ glm::length( x ), glm::length( y ),
                               glm::length( z ) };
      if ( !( lengths.x > 0 && lengths.y > 0 && lengths.z > 0 ) ) return {};
      auto u = x / lengths.x;
      const auto v = y / lengths.y, w = z / lengths.z;
      // A sheared parallelepiped cannot be represented by an oriented box.
      if ( std::max( { std::abs( glm::dot( u, v ) ),
                       std::abs( glm::dot( u, w ) ),
                       std::abs( glm::dot( v, w ) ) } ) > .0001F )
        return {};
      if ( glm::dot( glm::cross( u, v ), w ) < 0 ) u = -u;
      const auto pitch = std::asin( std::clamp( -u.z, -1.F, 1.F ) );
      const bool vertical = std::abs( u.z ) > .999999F;
      const auto yaw =
          vertical ? std::atan2( -v.x, v.y ) : std::atan2( u.y, u.x );
      const auto roll = vertical ? 0.F : std::atan2( v.z, w.z );
      result.shapes.push_back(
          { .offset = glm::vec3{ world * glm::vec4{ shape.offset, 0.F } },
            .halfExtent = shape.halfExtent * lengths,
            .rotation = { yaw, pitch, roll },
            .type = shape.type } );
    }
    return result;
  }
  std::shared_ptr<ChangeState> m_change;
  GameLevel* m_level{};
  UpdateMode m_updateMode{ UpdateMode::Static };
  std::optional<VisualBounds> m_visualBounds;
  std::optional<bool> m_damageQuery;
  bool m_sceneVisible{ true };
  bool m_collisionEnabled{ true };
  bool m_lightsEnabled{ true };
  bool m_snapshot{};
  glm::vec3 m_previousPosition{};
  glm::vec3 m_previousRotation{};
  glm::vec3 m_previousScale{ 1.F };
  glm::mat4 m_basis{ 1.F };
  ObjectId m_id{};
  glm::vec3 m_position{};
  glm::vec3 m_rotation{};
  glm::vec3 m_scale{ 1.0F };
  glm::vec4 m_tint{ 1, 1, 1, 0 };
  std::optional<PrimitiveVisual> m_primitive;
  ModelRef m_model;
  // Allocate playback only when an object actually starts an animation.
  std::unique_ptr<AnimationPlayback> m_animation;
  std::vector<CollisionShape> m_shapes;
  FragmentLayoutRef m_fragments;
  std::optional<DestructionLayer3D> m_destruction;
  std::optional<LightProperties3D> m_light;
  std::vector<GameObject> m_attachments;
};
}  // namespace engine
