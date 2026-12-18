#include <cmath>
#include <cstdlib>
#include <iostream>
#include <numbers>

#include "engine/Camera3D.h"
#include "engine/CollisionHandler.h"
#include "engine/LevelRegistry.h"
#include "CollisionFixture.h"
#include "engine/RenderQueue.h"
#include "engine/LightRegistry.h"
#include "game/SceneEffects.h"
#include "engine/SceneIndex.h"

namespace
{
auto require(bool condition,const char* message) -> void
{
  if (!condition)
  {
    std::cerr<<message<<'\n';
    std::exit(EXIT_FAILURE);
  }
}
}

auto testScrolling() -> void;

auto main() -> int
{
  testScrolling();
  const engine::CameraView camera{};
  const engine::CameraView wide{ {}, 16.0F / 9.0F };
  require( !camera.overlaps( { 9, 9, 0 }, { .1F, .1F, .1F } ) &&
               wide.overlaps( { 9, 9, 0 }, { .1F, .1F, .1F } ),
           "Wider viewport reveals additional geometry without scaling it" );
  engine::Camera3D turned;
  turned.setOffset( { -12, -12, 16 } );
  const engine::CameraView turnedView{ turned };
  require( camera.overlaps( { 8, -8, 0 }, { .1F, .1F, .1F } ) &&
               !turnedView.overlaps( { 8, -8, 0 }, { .1F, .1F, .1F } ),
           "Rotated camera must rotate its visibility query" );
  engine::LevelRegistry registry;
  engine::SceneIndex index{ registry };
  const auto insert = [ & ]( engine::ObjectId id, glm::vec3 center, glm::vec3 extent,
                              engine::UpdateMode mode ) -> void
  {
    index.insert( id, center, extent, mode );
    registry.set( id, *index.find( id ) );
  };
  const auto move = [ & ]( engine::ObjectId id, glm::vec3 center ) -> void
  {
    index.move( id, center );
    registry.set( id, *index.find( id ) );
  };
  insert( 1, { 0, 0, 0 }, { 5, 5, 1 }, engine::UpdateMode::Nearby );
  insert( 2, { 100, 100, 0 }, { 1, 1, 1 }, engine::UpdateMode::Always );
  insert( 3, { 10, 10, 0 }, { 1, 1, 1 }, engine::UpdateMode::Nearby );
  insert( 4, { -10, -10, 5 }, { 1, 1, 1 }, engine::UpdateMode::Static );
  const auto updates = index.updates( camera );
  require( updates == std::vector<engine::ObjectId>{ 1, 3, 2 },
           "Deduplicate cells and update nearby and always objects" );
  move( 1, { 45, 45, 0 } );
  move( 3, { 0, 0, 0 } );
  const auto draws = index.drawList( camera );
  require( draws.visible == std::vector<engine::ObjectId>{ 3 },
           "Requery after movement" );
  require( draws.shadowOnly == std::vector<engine::ObjectId>{ 4 },
           "Offscreen shadow caster must reach the image" );
  for ( engine::ObjectId i = 5; i < 1005; ++i )
    insert( i, { static_cast<float>( i ) + 100, 50, 1 }, { 1, 1, 1 },
                  engine::UpdateMode::Nearby );
  require( index.drawList( camera ).visible == draws.visible &&
               index.updates( camera ).size() == 2,
           "Distant additions must leave local work unchanged" );
  engine::LightRegistry lights;
  engine::RenderQueue queue;
  lights.set(1,{19,0,0},4,{1,1,1,1});
  lights.set(2,{24,0,0},2,{1,1,1,1});
  require(lights.submit(queue)==1,"Offscreen light reaching the view must be selected");
  lights.set(1,{30,0,0},4,{1,1,1,1});
  require(lights.submit(queue)==0,"Moved light must leave the visible influence query");
  lights.set(1,{0,0,0},4,{1,1,1,1});
  require(lights.submit(queue)==1,"Moved light must reenter the view");
  lights.erase(1);
  require(lights.submit(queue)==0,"Deleted light must be absent");
  game::ParticleEmitter attachment;
  attachment.setOffset( { 2, 0, 1 } );
  attachment.setPose( { 3, 4, 0 }, std::numbers::pi_v<float> * .5F );
  const auto pos = attachment.position();
  require(std::abs(pos.x-3)<.001F&&std::abs(pos.y-6)<.001F&&pos.z==1,"Attachment follows owner rotation and translation");
  game::ParticleSystem effects;
  effects.clear();
  game::ParticleEmitter emitter{game::ParticleType::Smoke,10.0F,.5F};
  emitter.setPose({0,0,1},0);
  emitter.advance(effects,.5F);
  require(effects.particleCount()==5&&emitter.expired(),"Emitter creates independent particles");
  test::CollisionFixture surfaces;
  const auto damage = surfaces.view( engine::CollisionQuery::Damage );
  effects.update(damage,.1F);
  queue.clear();
  effects.draw(queue,damage,1.0F);
  require(queue.transparent().size()==5,"Smoke uses the transparent pass after emitter stops");
  game::ParticleEmitter chimney{ game::ParticleType::Smoke, 10.0F, .5F };
  chimney.setOwner( 77 );
  chimney.setPose( { 0, 0, 1 }, 0 );
  chimney.advance( effects, .5F );
  effects.update( damage, .1F );
  queue.clear();
  effects.draw( queue, damage, 1.0F, 77 );
  require( queue.transparent().size() == 5 && effects.particleCount() == 10,
           "Hidden roof suppresses existing chimney particles only" );
  queue.clear();
  effects.draw( queue, damage, 1.0F );
  require( queue.transparent().size() == 10, "Revealed roof restores owner visibility" );
  effects.clear();
  surfaces.insert({.id=2,.position={.65F,0,1.5F},
    .shapes={{.halfExtent={.15F,6,1.5F},.type=engine::CollisionType::NonBlocking}}});
  effects.emit(game::ParticleType::Blood,{0,0,.8F},160);
  queue.clear();
  effects.draw( queue, damage, 1.0F );
  require( queue.particleCount() == 160 && queue.quads().empty(),
           "Airborne blood uses the volumetric particle batch" );
  for (int i=0;i<130;++i) effects.update(damage,.02F);
  require(effects.surfaceDecalCount()>0,"Blood must attach to a contacted wall");
  require(effects.decalCount()>effects.surfaceDecalCount(),"Blood must also stain the ground");
  surfaces.erase(2);
  effects.removeUnsupported(damage,2);
  require(effects.surfaceDecalCount()==0&&effects.decalCount()>0,"Removed support drops only its attached decals");
  // A low furniture fragment must be reachable by the prototype saw volume.
  engine::CompoundCollider saw{.id=1,.position={0,0,.8F},.shapes={{.halfExtent={.24F,.24F,.85F}}}};
  surfaces.insert({.id=3,.position={2,0,0},.shapes={
    {.offset={0,0,.24F},.halfExtent={1.2F,.625F,.16F},.type=engine::CollisionType::NonBlocking},
    {.offset={0,0,.53F},.halfExtent={1.09F,.58F,.16F},.type=engine::CollisionType::NonBlocking}}});
  const auto hits=damage.cast(saw,{4,0,.8F});
  require(hits.contacts.size()==2,"Saw must hit low bed frame and mattress");
  std::cout<<"A9 attachments, emitters, decals, light registry and low furniture tests passed\n";
  return EXIT_SUCCESS;
}
