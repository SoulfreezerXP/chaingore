#include "game/SceneEffects.h"
#include "engine/CollisionHandler.h"
#include "engine/RenderQueue.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <numbers>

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

auto main() -> int
{
  game::LightRegistry lights;
  engine::RenderQueue queue;
  lights.set(1,{19,0,0},4,{1,1,1,1});
  lights.set(2,{24,0,0},2,{1,1,1,1});
  require(lights.submit(queue,{0,0,0})==1,"Offscreen light reaching the view must be selected");
  lights.set(1,{30,0,0},4,{1,1,1,1});
  require(lights.submit(queue,{0,0,0})==0,"Moved light must leave the visible influence query");
  lights.set(1,{0,0,0},4,{1,1,1,1});
  require(lights.submit(queue,{0,0,0})==1,"Moved light must reenter the view");
  lights.erase(1);
  require(lights.submit(queue,{0,0,0})==0,"Deleted light must be absent");
  const game::Attachment attachment{.offset={2,0,1}};
  const auto pos=attachment.worldPosition({3,4,0},std::numbers::pi_v<float>*.5F);
  require(std::abs(pos.x-3)<.001F&&std::abs(pos.y-6)<.001F&&pos.z==1,"Attachment follows owner rotation and translation");
  game::ParticleSystem effects;
  effects.clear();
  game::ParticleEmitter emitter{.type=game::ParticleType::Smoke,.rate=10.0F,.remaining=.5F};
  emitter.setPose({0,0,1},0);
  emitter.advance(effects,.5F);
  require(effects.particleCount()==5&&emitter.remaining==0.0F,"Emitter creates independent particles");
  engine::WorldRegistry surfaces;
  effects.update(surfaces,.1F);
  queue.clear();
  effects.draw(queue,surfaces,1.0F);
  require(queue.transparent().size()==5,"Smoke uses the transparent pass after emitter stops");
  effects.clear();
  surfaces.insert({.id=2,.position={.65F,0,1.5F},
    .shapes={{.halfExtent={.15F,6,1.5F},.type=engine::CollisionType::NonBlocking}}});
  effects.emit(game::ParticleType::Blood,{0,0,.8F},160);
  for (int i=0;i<130;++i) effects.update(surfaces,.02F);
  require(effects.surfaceDecalCount()>0,"Blood must attach to a contacted wall");
  require(effects.decalCount()>effects.surfaceDecalCount(),"Blood must also stain the ground");
  surfaces.erase(2);
  effects.removeUnsupported(surfaces,2);
  require(effects.surfaceDecalCount()==0&&effects.decalCount()>0,"Removed support drops only its attached decals");
  // A low furniture fragment must be reachable by the prototype saw volume.
  engine::CompoundCollider saw{.id=1,.position={0,0,.8F},.shapes={{.halfExtent={.24F,.24F,.85F}}}};
  surfaces.insert({.id=3,.position={2,0,0},.shapes={
    {.offset={0,0,.24F},.halfExtent={1.2F,.625F,.16F},.type=engine::CollisionType::NonBlocking},
    {.offset={0,0,.53F},.halfExtent={1.09F,.58F,.16F},.type=engine::CollisionType::NonBlocking}}});
  const auto hits=engine::CollisionHandler::checkMovement(surfaces,saw,{4,0,.8F});
  require(hits.contacts.size()==2,"Saw must hit low bed frame and mattress");
  std::cout<<"A9 attachments, emitters, decals, light registry and low furniture tests passed\n";
  return EXIT_SUCCESS;
}
