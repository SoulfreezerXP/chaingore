#include "../src/player.h"
#include "../src/building_visual.h"
#include "../src/scene.h"
#include <cassert>
#include <cmath>
#include <initializer_list>

extern "C" double sine(double x){return std::sin(x);}
extern "C" double cosine(double x){return std::cos(x);}

namespace {
struct TextSink {
    int sprites=0;
    int rectangles=0;
    int quads=0;
    void rect(double,double,double,double,game::U,float=1){++rectangles;}
    void quad(const collision::OrientedQuad&,game::U,float=1){++quads;}
    void texturedQuad(const collision::OrientedQuad&,game::SpriteFrame){++quads;}
    void sprite(collision::WorldCoordinates,double,double,game::SpriteFrame){++sprites;}
};
}

int main(){
    static game::CollisionHandler collision;
    static game::ParticleSystem particles;
    game::Player player(collision);
    game::Saw saw(collision,particles);
    collision.reset();
    player.reset();
    saw.reset(player.position());
    saw.setEnabled(true);
    player.setMovement(1,0,1);
    saw.update(game::FixedDt,1,0,false);
    player.update(game::FixedDt,saw,false);
    const auto position=player.position();
    const auto cursor=player.animationPosition();
    const auto phase=saw.phase();
    TextSink sink;
    const auto& readOnlyPlayer=player;
    const auto& readOnlySaw=saw;
    readOnlyPlayer.draw(sink);
    readOnlySaw.draw(sink);
    readOnlyPlayer.draw(sink);
    assert(sink.sprites==2&&sink.rectangles==0&&sink.quads>0);
    assert(player.position().x==position.x&&player.position().y==position.y);
    assert(player.animationPosition()==cursor&&saw.phase()==phase);
    // New normal-play body collision uses the existing destructible geometry.
    collision.reset();particles.reset();player.reset();saw.reset(player.position());saw.setEnabled(true);
    collision.world().addGridObject({game::SpawnX+45,game::SpawnY-10},game::Robot,20,20,2,true,[](int,int){return 1u;});
    player.setMovement(1,0,1);
    for(int i=0;i<48;++i){saw.update(game::FixedDt,1,0,false);player.update(game::FixedDt,saw,false);}
    assert(player.position().x<=game::SpawnX+45-game::BodyHalfExtent+.01);
    saw.press(true);
    for(int i=0;i<48;++i){saw.update(game::FixedDt,1,0,false);player.update(game::FixedDt,saw,true);saw.finishStep(game::FixedDt,false);}
    assert(saw.robotCount()>0&&player.position().x>game::SpawnX+65);
    // Persistent patches merge locally and cannot exhaust a global append-only pool.
    particles.reset();collision.reset();
    for(int i=0;i<20000;++i)particles.stain(1280,1190,8);
    assert(particles.stainCount()==1);
    particles.emit(1280,930,0,0,.01f,4,0xb12b36,game::ParticleKind::Blood);
    particles.update(.02f,collision);
    assert(particles.size()==0&&particles.stainCount()==2);
    particles.stain(1200,670,10);assert(particles.stainCount()==3);
    particles.reset();assert(particles.size()==0&&particles.stainCount()==0);
    // A stationary particle and its resulting mark have the same atlas region,
    // pose and opacity at the ownership transition.
    static game::Renderer landingRenderer;
    particles.emit(1280,930,0,0,.001f,6,0xb12b36,game::ParticleKind::Blood);
    landingRenderer.begin({1280,930});particles.draw(landingRenderer);
    assert(landingRenderer.size()==1);
    const auto airborne=static_cast<const game::Instance*>(landingRenderer.data())[0];
    particles.update(.002f,collision);
    landingRenderer.begin({1280,930});particles.drawStains(landingRenderer);
    assert(landingRenderer.size()==1);
    const auto grounded=static_cast<const game::Instance*>(landingRenderer.data())[0];
    assert(airborne.layer==grounded.layer&&airborne.u==grounded.u&&airborne.v==grounded.v);
    assert(airborne.fx==grounded.fx&&airborne.fy==grounded.fy&&airborne.a==grounded.a);
    assert(std::abs(airborne.w-grounded.w)<.04f&&std::abs(airborne.h-grounded.h)<.04f);
    particles.update(100,collision);
    landingRenderer.begin({1280,930});particles.drawStains(landingRenderer);
    assert(landingRenderer.size()==1);
    assert(static_cast<const game::Instance*>(landingRenderer.data())[0].a<grounded.a);
    particles.update(21,collision);
    landingRenderer.begin({1280,930});particles.drawStains(landingRenderer);
    assert(landingRenderer.size()==0);
    // Expired marks are reclaimed by the amortized sweep.
    for(int i=0;i<120;++i)particles.update(.01f,collision);
    assert(particles.stainCount()==0);
    particles.reset();
    // Separate marks keep their positions and sizes even in the same bucket.
    particles.stain(1280,1190,8);particles.stain(1285,1190,6);
    assert(particles.stainCount()==2);
    particles.reset();
    // Effect emission is bounded, pulses advance in simulation time, and
    // reset clears every pending wave. A dense cut leaves visible marks.
    game::CutEffect effect;
    const collision::CollisionQuad effectCell{0,0,2,2,0x747e54,true};
    const auto effectPose=collision::axisAligned(1279,929,2,2);
    for(int i=0;i<500;++i)
        effect.removedQuad(particles,1,0,game::Robot,14,effectCell,effectPose);
    assert(effect.robotCount()==500&&particles.size()>1000&&particles.size()<=3000);
    assert(particles.stainCount()>0);
    assert(effect.pulseCount()==0);
    for(int i=0;i<180;++i){effect.update(game::FixedDt,particles);particles.update(game::FixedDt,collision);}
    assert(effect.pulseCount()>=2&&effect.pulseCount()<=4);
    assert(particles.size()<=3000&&particles.stainCount()>10);
    effect.reset();particles.reset();
    for(int i=0;i<180;++i)effect.update(game::FixedDt,particles);
    assert(effect.pulseCount()==0&&particles.size()==0);
    // The boundary must distinguish a damaged but living actor from a half
    // actor. Use the actual fine geometry and normal Enemy lifecycle.
    collision.reset();
    game::Enemy half;half.attach(collision);
    const int initial=half.reset(1280,930,0,1,false,0,0);
    assert(initial>0&&half.alive());
    auto& halfWorld=collision.world();
    const auto& halfObject=half.pose();
    for(int c=halfObject.firstChunk;c<halfObject.firstChunk+halfObject.chunkCount;++c)
        halfWorld.remove(c,[](const collision::OrientedQuad&){return true;},
            [](const collision::CollisionQuad&,const collision::OrientedQuad&){});
    int restore=initial/2+1;
    int lastRestored=-1;
    for(int c=halfObject.firstChunk;c<halfObject.firstChunk+halfObject.chunkCount&&restore>0;++c){
        const auto shape=halfWorld.chunks[c].layer2;
        for(int j=shape.first;j<shape.first+shape.count&&restore>0;++j){
            halfWorld.quads[j].alive=true;lastRestored=j;--restore;
        }
    }
    assert(restore==0&&lastRestored>=0);
    half.resolveDefeat(particles);assert(half.alive());
    halfWorld.quads[lastRestored].alive=false;
    half.resolveDefeat(particles);assert(!half.alive());
    for(int c=halfObject.firstChunk;c<halfObject.firstChunk+halfObject.chunkCount;++c){
        const auto shape=halfWorld.activeShape(c);
        for(int j=shape.first;j<shape.first+shape.count;++j)assert(!halfWorld.quads[j].alive);
    }
    // A defeated actor is never drawn or counted again.
    static game::Renderer defeatedRenderer;
    defeatedRenderer.begin({1280,930});half.draw(defeatedRenderer);
    assert(defeatedRenderer.size()==0);
    particles.reset();
    // Test actual normal-play defeat rule on all 55 actors, including cleanup.
    collision.reset();
    static game::Scene scene(collision);scene.reset();
    assert(scene.remaining()==55);
    auto& world=collision.world();
    for(int id=0;id<world.objectCount;++id){
        const auto& object=world.objects[id];if(object.tag!=game::Robot)continue;
        int initialCount=0;
        for(int c=object.firstChunk;c<object.firstChunk+object.chunkCount;++c)
            initialCount+=world.chunks[c].layer2.count;
        for(int c=object.firstChunk;c<object.firstChunk+object.chunkCount;++c)
            world.remove(c,[](const collision::OrientedQuad&){return true;},
                [](const collision::CollisionQuad&,const collision::OrientedQuad&){});
        // Exercise both halves and tiny residuals across the complete crowd.
        int retained=(id%2)?initialCount/2:1;
        for(int c=object.firstChunk;c<object.firstChunk+object.chunkCount&&retained>0;++c){
            const auto shape=world.chunks[c].layer2;
            for(int j=shape.first;j<shape.first+shape.count&&retained>0;++j){
                world.quads[j].alive=true;--retained;
            }
        }
        assert(retained==0);
    }
    scene.resolveDefeats(particles);
    assert(scene.remaining()==0);
    for(int id=0;id<world.objectCount;++id){
        const auto& object=world.objects[id];if(object.tag!=game::Robot)continue;
        for(int c=object.firstChunk;c<object.firstChunk+object.chunkCount;++c){
            const auto shape=world.activeShape(c);
            for(int j=shape.first;j<shape.first+shape.count;++j)assert(!world.quads[j].alive);
        }
    }
    scene.resolveDefeats(particles);assert(scene.remaining()==0);
    collision.reset();scene.reset();assert(scene.remaining()==55);
    particles.reset();
    game::WalkAnimation normal,slow;
    for(int i=0;i<12;++i){
        normal.update(game::FixedDt,true,true);
        slow.update(game::FixedDt*.5f,true,true);
    }
    assert(std::abs(normal.position()-2*slow.position())<1e-8);
    const auto paused=slow.position();
    slow.update(0,true,true);
    assert(slow.position()==paused);

    game::BuildingVisual building({100,200},{10,10,90,90},{2,464,0,100,100});
    TextSink roofSink;
    building.update({109,250});assert(building.roofVisible());
    building.draw(roofSink);assert(roofSink.quads==1);
    building.update({110,250});assert(!building.roofVisible());
    building.draw(roofSink);assert(roofSink.quads==1);
    building.update({170,260});assert(!building.roofVisible());
    building.update({190,250});assert(building.roofVisible());
    building.draw(roofSink);assert(roofSink.quads==2);

    static game::Renderer renderer;
    particles.stain(1280,1190,8);particles.stain(1280,930,10);
    renderer.begin({1280,1060});particles.drawStains(renderer);assert(renderer.size()==2);
    renderer.begin({100,100});particles.drawStains(renderer);assert(renderer.size()==0);
    particles.reset();
    renderer.begin({800,600});renderer.light({800,600},100,0xffaa55,.8f);
    assert(renderer.lightsSize()==1);
    const auto* light=static_cast<const game::LightInstance*>(renderer.lightData());
    assert(light[0].x==480&&light[0].y==270&&light[0].radius==100);
    renderer.light({0,0},10,0xffffff,1);assert(renderer.lightsSize()==1);
    for(double fraction : {0.0,0.25,0.49,0.51,0.75}){
        renderer.begin({800+fraction,600+fraction});
        const auto view=renderer.view();
        assert(view.left==std::round(320+fraction));
        assert(view.top==std::round(330+fraction));
        renderer.texturedQuad(collision::axisAligned(640,640,32,32),{2,0,0,32,32});
        renderer.texturedQuad(collision::axisAligned(672,640,32,32),{2,0,0,32,32});
        assert(renderer.size()==2);
        const auto* instances=static_cast<const game::Instance*>(renderer.data());
        assert(instances[0].x==std::round(instances[0].x));
        assert(instances[0].y==std::round(instances[0].y));
        assert(instances[0].x+instances[0].w==instances[1].x);
        assert(instances[0].y==instances[1].y);
    }
}
