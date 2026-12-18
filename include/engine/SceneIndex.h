#pragma once

#include <algorithm>
#include <cstddef>
#include <glm/common.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <optional>
#include <set>
#include <vector>

#include "engine/CollisionHandler.h"
#include "engine/GameObject.h"
#include "engine/Camera3D.h"
#include "engine/Model3D.h"

namespace engine
{
// Index visual bounds separately from movement geometry. A crown, roof or
// attached prop can reach beyond a collider, even on a nonblocking object.
class SceneIndex
{
public:
  auto clear() -> void
  {
    m_visuals.clear();
    m_nearby.clear();
    m_always.clear();
  }

  auto insert( ObjectId id, glm::vec3 center, glm::vec3 extent,
               UpdateMode mode ) -> void
  {
    m_visuals.insert( { .id = id,
                        .position = center,
                        .shapes = { { .halfExtent = extent } } } );
    m_nearby.erase( id );
    m_always.erase( id );
    if ( mode == UpdateMode::Nearby )
      m_nearby.insert( m_visuals.objects().at( id ) );
    if ( mode == UpdateMode::Always ) m_always.insert( id );
  }

  // Reindex a single owner after a pose or attachment change. Children
  // contribute bounds but never receive independent update/draw entries.
  auto sync( const GameObject& root, glm::vec3 localCenter,
             glm::vec3 extent, UpdateMode mode ) -> void
  {
    const auto pose = root.localTransform();
    const glm::vec3 origin{ pose * glm::vec4{ localCenter, 1.F } };
    const auto span = []( const glm::mat4& world, glm::vec3 half ) -> glm::vec3
    {
      return glm::abs( glm::vec3{ world[ 0 ] } ) * half.x +
             glm::abs( glm::vec3{ world[ 1 ] } ) * half.y +
             glm::abs( glm::vec3{ world[ 2 ] } ) * half.z;
    };
    const auto reach = span( pose, extent );
    auto low = origin - reach, high = origin + reach;
    root.visit(
        glm::mat4{ 1.F }, 1.F,
        [ & ]( const GameObject& node, const glm::mat4& world ) -> void
        {
          const auto include = [ & ]( glm::vec3 center, glm::vec3 half ) -> void
          {
            const glm::vec3 point{ world * glm::vec4{ center, 1.F } };
            const auto radius = span( world, half );
            low = glm::min( low, point - radius );
            high = glm::max( high, point + radius );
          };
          const auto visual = [ & ]( const ModelRef& model,
                                      const std::optional<PrimitiveVisual>& primitive ) -> void
          {
            if ( model && model->bounds )
              include( ( model->bounds->minimum + model->bounds->maximum ) * .5F,
                       ( model->bounds->maximum - model->bounds->minimum ) * .5F );
            if ( primitive ) include( primitive->offset, primitive->size * .5F );
          };
          // Include the intact layout conservatively even after damage.
          visual( node.model(), node.primitive() );
          for ( const auto& part : node.fragments() )
            visual( part.model, part.primitive );
        } );
    insert( root.id(), ( low + high ) * .5F, ( high - low ) * .5F, mode );
  }
  auto erase( ObjectId id ) -> void
  {
    m_visuals.erase( id );
    m_nearby.erase( id );
    m_always.erase( id );
  }

  auto translate( ObjectId id, glm::vec3 delta ) -> void
  {
    const auto& objects = m_visuals.objects();
    const auto found = objects.find( id );
    if ( found != objects.end() ) move( id, found->second.position + delta );
  }

  auto move( ObjectId id, glm::vec3 center ) -> void
  {
    m_visuals.move( id, center );
    m_nearby.move( id, center );
  }

  [[nodiscard]] auto updates( const CameraView& view ) const
      -> std::vector<ObjectId>
  {
    constexpr float margin = 10.0F;
    const auto bounds = view.queryHalf( margin );
    auto ids =
        m_nearby.candidates( view.center() - bounds, view.center() + bounds );
    std::erase_if( ids,
                   [ & ]( ObjectId id ) -> bool
                   {
                     const auto& item = m_nearby.objects().at( id );
                     return !view.overlaps( item.position,
                                            item.shapes.front().halfExtent,
                                            margin );
                   } );
    ids.insert( ids.end(), m_always.begin(), m_always.end() );
    return ids;
  }

  struct DrawList
  {
    std::vector<ObjectId> visible;
    std::vector<ObjectId> shadowOnly;
  };

  [[nodiscard]] auto drawList( const CameraView& view ) const -> DrawList
  {
    DrawList result;
    const auto bounds = view.queryHalf() + glm::vec3{ 8, 6, 0 };
    for ( const auto id : m_visuals.candidates( view.center() - bounds,
                                                view.center() + bounds ) )
    {
      const auto& item = m_visuals.objects().at( id );
      const auto extent = item.shapes.front().halfExtent;
      if ( view.overlaps( item.position, extent ) )
        result.visible.push_back( id );
      else if ( view.castsIntoView( item.position, extent ) )
        result.shadowOnly.push_back( id );
    }
    return result;
  }

  [[nodiscard]] auto size() const -> std::size_t
  {
    return m_visuals.objects().size();
  }

private:
  WorldRegistry m_visuals;
  WorldRegistry m_nearby;
  std::set<ObjectId> m_always;
};
}  // namespace engine
