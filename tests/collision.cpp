#include "engine/CollisionHandler.h"
#include <cmath>
#include <cstdlib>
#include <iostream>

namespace
{
auto require(bool condition,const char* message) -> void
{
  if (!condition) { std::cerr<<message<<'\n'; std::exit(EXIT_FAILURE); }
}
}
auto main() -> int
{
  using namespace engine;
  WorldRegistry world;
  world.insert({.id=2,.position={5,0,1},.shapes={{.halfExtent={.025F,2,1}}}});
  CompoundCollider source{.id=1,.position={0,0,1},.shapes={{.halfExtent={.2F,.2F,.2F}}}};
  auto result=CollisionHandler::checkMovement(world,source,{100,0,1});
  require(result.allowedPosition.x>4.7F&&result.allowedPosition.x<4.8F,"Fast sweep must not tunnel through thin wall");
  require(!result.contacts.empty()&&result.contacts.front().objectId==2,"Contact must identify target");
  result=CollisionHandler::checkMovement(world,source,{100,0,4});
  world.clear();
  world.insert({.id=3,.position={5,1,1},.shapes={{.halfExtent={.1F,.1F,.1F}}}});
  source.shapes.push_back({.offset={0,1,0},.halfExtent={.2F,.2F,.2F}});
  result=CollisionHandler::checkMovement(world,source,{10,0,1});
  require(!result.contacts.empty()&&result.contacts.front().sourceShape==1,"Offset compound shape must hit");
  source.position.z=5;
  result=CollisionHandler::checkMovement(world,source,{10,0,5});
  require(result.contacts.empty()&&result.allowedPosition.x==10,"Height separation must pass");
  world.clear();
  world.insert({.id=4,.position={2,0,1},.shapes={{.halfExtent={.2F,.2F,.2F},.type=CollisionType::NonBlocking}}});
  source.position={0,0,1};
  result=CollisionHandler::checkMovement(world,source,{10,0,1});
  require(result.allowedPosition.x==10&&!result.contacts.empty()&&result.contacts.front().type==CollisionType::NonBlocking,"Nonblocking trigger must report without stopping");
  world.move(4,{50,0,1});
  require(CollisionHandler::checkMovement(world,source,{10,0,1}).contacts.empty(),"Registry move must update cells");
  world.erase(4);
  require(world.objects().empty(),"Erase must unregister object");
  world.insert({.id=5,.position={2,0,1},.shapes={{.halfExtent={.4F,.9F,.3F},.rotation={.4F,.3F,.2F}}}});
  require(!CollisionHandler::checkMovement(world,source,{10,0,1}).contacts.empty(),"Rotated 3D box must hit");
  std::cout<<"3D compound collision tests passed\n";
  return EXIT_SUCCESS;
}
