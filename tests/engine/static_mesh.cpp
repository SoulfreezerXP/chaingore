#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <utility>

#include "engine/GLBLoader.h"
#include "engine/GameObject.h"
#include "engine/Model3DLoader.h"
#include "engine/PrimitiveMesh.h"
#include "engine/RenderQueue.h"
#include "engine/TextureStore.h"

namespace
{
auto check( bool ok, const char* message ) -> void
{
  if ( !ok )
  {
    std::cerr << message << '\n';
    std::exit( EXIT_FAILURE );
  }
}

auto near( float a, float b ) -> bool
{
  return std::abs( a - b ) < .0001F;
}

auto checkFallback( const char* path ) -> void
{
  engine::TextureStore store;
  const auto parts = engine::loadGLB( path, store );
  check( parts.size() == 1, "Position-only GLB must load" );
  const auto& part = parts.front().geometry;
  check( part.vertices.size() == 6, "Expected two expanded triangles" );
  check( !part.hasTexCoords && !part.hasVertexColors,
         "Missing attributes remain identifiable" );
  for ( std::size_t i = 0; i < part.vertices.size(); ++i )
  {
    const auto& v = part.vertices.at( i );
    const glm::vec3 normal =
        i < 3U ? glm::vec3{ 0, -1, 0 } : glm::vec3{ 0, 0, 1 };
    check( v.normal == normal,
           "Missing normals must be flat per face after axis conversion" );
    check( v.color == glm::vec4{ 1.0F } && v.uv == glm::vec2{ 0.0F },
           "Missing colors and UVs must have neutral defaults" );
  }
}
}  // namespace

auto main() -> int
{
  engine::TextureStore store;
  checkFallback( "/fixtures/position.glb" );
  checkFallback( "/fixtures/nonindexed.glb" );

  const auto colored = engine::loadGLB( "/fixtures/color.glb", store );
  check( colored.size() == 1 && colored.front().geometry.hasVertexColors &&
             !colored.front().geometry.hasTexCoords,
         "Vertex color without UV or normal must load" );
  check( near( colored.front().geometry.vertices.front().color.g,
               128.0F / 255.0F ),
         "Normalized color must be preserved" );

  const auto complete = engine::loadGLB( "/fixtures/complete.glb", store );
  check( complete.size() == 1 && complete.front().geometry.hasTexCoords &&
             complete.front().geometry.hasVertexColors,
         "Supplied attributes must load" );
  check( complete.front().geometry.vertices.size() == 4 &&
             complete.front().geometry.indices.size() == 6,
         "Shared indexed vertices must remain indexed in the CPU model" );
  const auto& vertex = complete.front().geometry.vertices.front();
  check( vertex.normal == glm::vec3{ 0, 0, 1 },
         "Supplied normals must be preserved" );
  check( vertex.uv == glm::vec2{ .25F, .25F },
         "Existing UV convention must be preserved" );
  check( near( complete.front().material.color.r, .2F ),
         "Base color factor must be preserved" );

  const auto material = engine::loadGLB( "/fixtures/material.glb", store );
  check( material.size() == 1 &&
             near( material.front().material.color.b, .6F ) &&
             !material.front().geometry.hasVertexColors,
         "Material-only color must load" );
  check( engine::loadGLB( "/fixtures/missing.glb", store ).empty(),
         "Missing file must fail" );
  check( store.loadShared( "/fixtures/shared_textures" ),
         "Shared textures must preload" );
  engine::Model3DLoader loader{ store };
  const auto chair = loader.load( "/fixtures/models/chair", 0 );
  const auto table = loader.load( "/fixtures/models/table", 1 );
  const auto cabinet = loader.load( "/fixtures/models/cabinet", 2 );
  check( chair && table && cabinet, "Model manifests must load" );
  const auto shared = store.find( "/fixtures/shared_textures/wood.png" );
  const auto chairTexture = chair->meshes.front().material.layers.front().colorTexture;
  const auto tableTexture = table->meshes.front().material.layers.front().colorTexture;
  const auto local = cabinet->meshes.front().material.layers.front().colorTexture;
  check( shared && chairTexture && tableTexture && local &&
             chairTexture->pixels() == tableTexture->pixels() &&
             chairTexture->id() != tableTexture->id() &&
             shared->id() != chairTexture->id() &&
             shared->id() != tableTexture->id() &&
             store.get( chairTexture->id() ) == chairTexture &&
             store.get( tableTexture->id() ) == tableTexture &&
             store.get( local->id() ) == local,
         "Independent model textures must use distinct engine-wide IDs" );
  check( store.loadPNG( "/fixtures/models/chair/wood.png" ) == chairTexture,
         "Repeated access to a model-local image must retain its ID" );
  check( shared->width() == 1 && shared->height() == 1 &&
             shared->pixels().at( 3 ) == 128 && local->pixels().at( 3 ) == 255,
         "RGBA and dimensions must survive decoding" );
  check(
      near( cabinet->meshes.front().geometry.vertices.front().position.x, .5F ),
      "Manifest axis correction must affect geometry" );

  const auto embedded = loader.load( "/fixtures/models/embedded", 3 );
  const auto fallback = loader.load( "/fixtures", 4 );
  check( embedded && fallback &&
             fallback->meshes.front().geometry.vertices.size() == 6,
         "Both GLBs load via model manifests" );
  const auto& mesh = embedded->meshes.front();
  const auto& mat = mesh.material;
  check( mat.layers.front().colorTexture && mat.layers.front().normalTexture && mat.layers.front().colorTexture->pixels() == shared->pixels() &&
             mat.layers.front().colorTexture != shared && mat.layers.front().normalTexture != local &&
             mat.layers.front().normalTexture->pixels()[ 2 ] == 255 &&
             mat.alphaMode == engine::AlphaMode::Mask &&
             near( mat.alphaCutoff, .35F ) && mesh.geometry.hasVertexColors,
         "Embedded PNG, external normal map, mask and color" );
  check(
      mesh.geometry.vertices.front().position == glm::vec3( 1, -3, 2 ) &&
          mesh.geometry.vertices.at( mesh.geometry.indices.at( 1 ) ).position ==
              glm::vec3( 1, -3, 3 ),
      "Nested reflection reverses winding" );
  check( !store.get( 0 ) && !store.get( 100000 ) &&
             store.loadPNG( "/fixtures/models/../shared_textures/wood.png" ) ==
                 shared,
         "Normalized path and invalid IDs" );
  const auto layered = loader.load( "/fixtures/models/layered", 5 );
  check( layered && layered->meshes.size() == 1, "Layered model must load" );
  const auto& layeredMaterial = layered->meshes.front().material;
  check( layeredMaterial.layers.size() == 2 &&
             near( layeredMaterial.color.r, .2F ) &&
             near( layeredMaterial.color.a, .8F ),
         "Material color and ordered layers must survive import" );
  const auto& firstLayer = layeredMaterial.layers.front();
  const auto& nextLayer = layeredMaterial.layers.at( 1 );
  check( firstLayer.colorTexture && nextLayer.colorTexture &&
             firstLayer.colorTexture->id() != nextLayer.colorTexture->id() &&
             firstLayer.normalTexture &&
             firstLayer.normalTexture == nextLayer.normalTexture &&
             nextLayer.blendMaskTexture &&
             nextLayer.blendMaskTexture->pixels().at( 0 ) == 64 &&
             near( nextLayer.normalScale, .5F ) &&
             near( nextLayer.blendWeight, .75F ),
         "Layer textures, shared model-local image and blend parameters" );
  check( nextLayer.textureMapping.projection == engine::TextureProjection::Ground &&
             near( nextLayer.textureMapping.frequency, .25F ) &&
             nextLayer.blendMaskMapping.projection == engine::TextureProjection::World &&
             near( nextLayer.blendMaskMapping.uvTransform.w, .2F ) &&
             nextLayer.blendMaskMapping.clampU && nextLayer.blendMaskMapping.clampV,
         "Independent texture and mask mapping" );
  engine::GameObject first;
  engine::GameObject second;
  const auto layout = std::make_shared<const engine::FragmentLayout>(
      engine::FragmentLayout{ { .model = chair }, { .model = table } } );
  first.setFragmentLayout( layout );
  second.setFragmentLayout( layout );
  check( &first.fragments() == &second.fragments(),
         "Identical objects share immutable fragment definitions" );
  first.setModel( chair );
  second.setModel( chair );
  first.setCollision( { { .halfExtent = { 2, 2, 2 } } } );
  const auto damage = first.damageColliderInWorld( first.localTransform(), false );
  const auto movement = first.collisionInWorld( first.localTransform() );
  check( damage && damage->shapes.size() == 2 && movement &&
             movement->shapes.size() == 1 &&
             movement->shapes.front().halfExtent == glm::vec3{ 2.F },
         "Fine damage queries cannot mutate the intact movement collider" );
  check( first.model() == second.model() && !first.damaged() &&
             first.fragmentAlive( 1 ),
         "Objects share intact model without a damage layer" );
  check( first.destroyFragment( 1 ) && first.damaged() &&
             !first.fragmentAlive( 1 ) && second.fragmentAlive( 1 ) &&
             !first.destroyFragment( 1 ),
         "Damage must be per instance and idempotent" );
  first.setPosition( { 2, 3, 4 } );
  engine::GameObject child;
  child.setPosition( { 0, 0, 1 } );
  first.attach( std::move( child ) );
  const auto pose =
      first.attachments().front().worldTransform( first.localTransform() );
  check( glm::vec3{ pose[ 3 ] } == glm::vec3{ 2, 3, 5 },
         "Attachment transforms must be parent-relative" );
  engine::GameObject group;
  engine::GameObject seat;
  seat.setId( 8 );
  seat.setCollision(
      { { .offset = { 1, 0, 0 }, .halfExtent = { .5F, .5F, .5F } } } );
  seat.setPosition( { 1, 0, 0 } );
  engine::GameObject light;
  light.setPosition( { 0, 1, 0 } );
  light.setLight( { .radius = 2 } );
  seat.attach( std::move( light ) );
  group.attach( std::move( seat ) );
  group.setRotation( { 3.F, 0, 0 } );
  group.snapshot();
  group.setRotation( { -3.F, 0, 0 } );
  group.setPosition( { 4, 0, 0 } );
  int visits = 0;
  group.visit(
      glm::mat4{ 1.F }, .5F,
      [ & ]( const engine::GameObject& node, const glm::mat4& world ) -> void
      {
        ++visits;
        if ( node.light() )
          check( near( world[ 3 ].x, 1.F ) && near( world[ 3 ].y, -1.F ),
                 "Interpolated child light must take shortest arc" );
      } );
  check( visits == 3 && !group.model(),
         "Model-free root visits each child once" );
  group.setScale( { 2, 3, 1 } );
  const auto before =
      group.attachments().front().worldTransform( group.localTransform() );
  const auto moved = group.attachments().front().collisionInWorld( before );
  const glm::vec3 expected{ before * glm::vec4{ 1, 0, 0, 1 } };
  check( moved &&
             near( ( moved->position + moved->shapes.front().offset ).x,
                   expected.x ) &&
             near( moved->shapes.front().halfExtent.y, 1.5F ),
         "Collider follows rotated scaled parent" );
  auto detached = group.detach( 8 );
  check( detached && detached->localTransform() == before &&
             group.attachments().empty(),
         "Detach preserves affine pose" );
  check( first.destroyFragment( 0 ) && !first.fragmentAlive( 0 ) &&
             !first.fragmentAlive( 1 ) && second.fragmentAlive( 0 ),
         "Empty layer and intact sibling" );
  check( first.survivingCollider( engine::CollisionType::Blocking )
                 .shapes.empty() &&
             second.survivingCollider( engine::CollisionType::Blocking )
                     .shapes.size() == 2 &&
             first.model() == second.model(),
         "Surviving collision follows per-object damage" );
  engine::RenderQueue queue;
  first.submitVisual( queue, first.localTransform() );
  check( queue.models( chair->id ).empty() && queue.models( table->id ).empty(),
         "A fully destroyed object submits no geometry" );
  second.submitVisual( queue, second.localTransform() );
  check( queue.models( chair->id ).size() == 1,
         "Shared model remains intact in the other instance" );
  check( chair->bounds.has_value() && engine::boxMesh().vertices.size() == 36 &&
             engine::quadMesh().vertices.size() == 6,
         "CPU model bounds and common procedural mesh generation" );
  const auto player = loader.load( "/chaingore-player", 98U );
  check( player && player->bounds, "Static player must import" );
  const auto& bounds = *player->bounds;
  check( near( bounds.minimum.z, 0.F ) && near( bounds.maximum.z, 2.1F ) &&
             near( bounds.minimum.x, -bounds.maximum.x ) &&
             near( bounds.minimum.y, -bounds.maximum.y ) &&
             bounds.maximum.x > .58F && bounds.maximum.y < .35F,
         "Player must stand centered at manifest height with arms across X" );
  const auto animated = loader.load( "/reference-player", 99U );
  check( animated && animated->skeleton && animated->meshes.size() == 2U,
         "Reference character must load with a skeleton" );
  const auto& rig = *animated->skeleton;
  check( rig.joints.size() == 65U && rig.clips.size() == 43U,
         "Reference rig and animation clips must be retained" );
  const auto idle = rig.findClip( "Idle_Loop" );
  const auto jog = rig.findClip( "Jog_Fwd_Loop" );
  check( idle && jog, "Locomotion clips are required" );
  const auto bind = engine::sampleSkin( rig, std::nullopt, 0.F );
  const auto jogPose = engine::sampleSkin( rig, jog, .21F );
  const auto next = engine::sampleSkin( rig, jog, .21F + .25F );
  check( bind.size() == 65U && jogPose.size() == bind.size() && next != jogPose,
         "Skeletal playback must produce changing joint transforms" );
  for ( const auto& matrix : jogPose )
    for ( int column = 0; column < 4; ++column )
      for ( int row = 0; row < 4; ++row )
        check( std::isfinite( matrix[ column ][ row ] ), "Pose must remain finite" );
  for ( const auto& part : animated->meshes )
    check( part.geometry.vertices.size() == part.geometry.skinWeights.size(),
           "Every skinned vertex requires joint weights" );
  engine::GameObject actor;
  actor.setModel( animated );
  actor.advanceAnimation( "Jog_Fwd_Loop", .21F );
  actor.snapshot();
  actor.advanceAnimation( "Jog_Fwd_Loop", .25F );
  queue.clear();
  queue.setAlpha( 1.F );
  actor.submitVisual( queue, actor.localTransform() );
  check( queue.models( animated->id ).size() == 1U &&
         queue.models( animated->id ).front().skinPose &&
         *queue.models( animated->id ).front().skinPose == next,
         "Instance animation pose must reach the render queue" );
  engine::AnimationPlayback playback;
  playback.advance( rig, *jog, .21F, .2F );
  playback.snapshot();
  const auto beforeFade = playback.skin( rig, 1.F );
  playback.advance( rig, *idle, .1F, .2F );
  check( playback.skin( rig, 0.F ) == beforeFade,
         "Crossfade must start at the previous clip pose" );
  const auto midpoint = playback.skin( rig, 1.F );
  check( midpoint != beforeFade &&
             midpoint != engine::sampleSkin( rig, idle, .1F ),
         "Crossfade must blend local poses before skinning" );
  check( playback.skin( rig, .5F ) != midpoint,
         "Presentation alpha must interpolate the crossfade" );
  auto quarterPose = engine::sampleLocalPose( rig, idle, .05F );
  const auto quarterSourceTime = std::lerp( .21F, .21F + .1F, .5F );
  engine::blendLocalPose( quarterPose,
                          engine::sampleLocalPose( rig, jog, quarterSourceTime ), .15625F );
  check( playback.skin( rig, .5F ) == engine::skinMatrices( rig, quarterPose ),
         "Quarter-time crossfade must use the Smoothstep weight of 15.625 percent" );
  playback.snapshot();
  playback.advance( rig, *jog, .1F, .2F );
  check( playback.skin( rig, 0.F ) == midpoint,
         "Interrupted crossfade must retain its current blended pose" );
  playback.snapshot();
  playback.advance( rig, *jog, .1F, .2F );
  check( playback.skin( rig, 1.F ) == engine::sampleSkin( rig, jog, .2F ),
         "Completed crossfade must converge to the target clip" );
  playback.snapshot();
  check( playback.skin( rig, 0.F ) == engine::sampleSkin( rig, jog, .2F ),
         "Retiring a completed fade must preserve its final pose" );
  playback.advance( rig, *idle, .05F, .2F );
  playback.snapshot();
  playback.advance( rig, *idle, .05F, 0.F );
  check( playback.skin( rig, 1.F ) == engine::sampleSkin( rig, idle, .1F ),
         "Disabling blending must cancel an active transition" );
  playback.snapshot();
  playback.advance( rig, *jog, .05F, 0.F );
  check( playback.skin( rig, 1.F ) == engine::sampleSkin( rig, jog, .05F ),
         "Zero fade duration must switch clips directly" );
  // A non-cyclic synthetic clip makes the last frame and playback rate observable.
  engine::Skeleton timingRig;
  timingRig.nodes.emplace_back();
  timingRig.parentFirst.push_back( 0U );
  timingRig.joints.emplace_back();
  engine::AnimationClip timingClip;
  timingClip.duration = 1.F;
  engine::AnimationTrack timingTrack;
  timingTrack.path = engine::TrackPath::Translation;
  timingTrack.times = { 0.F, 1.F };
  timingTrack.values = { glm::vec4{ 0.F }, glm::vec4{ 1.F, 0.F, 0.F, 0.F } };
  timingClip.tracks.push_back( timingTrack );
  timingRig.clips.push_back( timingClip );
  timingRig.clips.push_back( timingClip );
  engine::AnimationPlayback timing;
  timing.advance( timingRig, 0U, .25F, 0.F, { .speed = 2.F } );
  check( near( timing.localPose( timingRig, 1.F ).front().translation.x, .5F ),
         "Playback speed must scale clip time" );
  timing.snapshot();
  timing.advance( timingRig, 0U, .5F, 0.F, { .speed = .5F } );
  check( near( timing.localPose( timingRig, 1.F ).front().translation.x, .75F ) &&
             near( timing.localPose( timingRig, .5F ).front().translation.x, .625F ),
         "Speed changes must preserve phase and presentation interpolation" );
  timing.snapshot();
  timing.advance( timingRig, 0U, .25F, 0.F, { .speed = 2.F } );
  check( near( timing.localPose( timingRig, 1.F ).front().translation.x, .25F ) &&
             !timing.finished( timingRig ), "Loop must wrap without finishing" );
  timing.snapshot();
  timing.advance( timingRig, 0U, .75F, 0.F, { .mode = engine::AnimationMode::Once } );
  check( !timing.finished( timingRig ), "One-shot must not finish early" );
  timing.snapshot();
  timing.advance( timingRig, 0U, .5F, 0.F, { .mode = engine::AnimationMode::Once } );
  check( timing.finished( timingRig ) &&
             near( timing.localPose( timingRig, 1.F ).front().translation.x, 1.F ),
         "One-shot must hold its final keyframe, not wrap" );
  timing.snapshot();
  timing.advance( timingRig, 0U, .5F, 0.F, { .mode = engine::AnimationMode::Once } );
  check( timing.finished( timingRig ), "Repeated advance must not restart a one-shot" );
  timing.snapshot();
  timing.advance( timingRig, 0U, .25F, 0.F,
                  { .mode = engine::AnimationMode::Once, .restart = true } );
  check( !timing.finished( timingRig ) &&
             near( timing.localPose( timingRig, 1.F ).front().translation.x, .25F ),
         "Explicit restart must replay the same one-shot" );
  timing.snapshot();
  timing.advance( timingRig, 1U, .25F, .25F, { .speed = 0.F } );
  check( near( timing.localPose( timingRig, 1.F ).front().translation.x, 0.F ),
         "Fade duration must remain independent of paused clip time" );
  actor.advanceAnimation( "Idle_Loop", rig.clips.at( *idle ).duration, 0.F,
                          { .mode = engine::AnimationMode::Once } );
  check( actor.animationFinished(), "GameObject must expose one-shot completion" );
  engine::GameObject movedActor;
  movedActor = std::move( actor );
  check( movedActor.animationFinished(), "Moving an object must preserve playback" );
  movedActor.setModel( chair );
  check( !movedActor.animationFinished(), "Replacing a model must release playback" );
  queue.clear();
  movedActor.submitVisual( queue, movedActor.localTransform() );
  check( queue.models( chair->id ).size() == 1U &&
             !queue.models( chair->id ).front().skinPose,
         "Static replacement must not submit an animation pose" );
  std::cout
      << "CPU models, indexed geometry, textures, animation and instance state passed\n";
  return EXIT_SUCCESS;
}
