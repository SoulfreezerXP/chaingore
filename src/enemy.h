#pragma once

#include "collision_handler.h"
#include "player_animation.h"
#include "crowd_mask.h"
#include "particle_system.h"

namespace game {
// A short patrol, using the existing destructible humanoid shape.
// No combat AI; damaged geometry remains at the contact position.
class Enemy {
    CollisionHandler* collision=nullptr;
    int id=-1;
    double homeX=0;
    int direction=1;
    double homeY=0,range=18;
    float speed=36;
    bool vertical=false,legacy=false;
    int variant=0,initialCells=0;
    bool defeated=false;
    // Playtest rule: resolve defeat as soon as at least half the material is gone.
    static constexpr int DefeatDivisor=2;
    WalkAnimation animation;
public:
    constexpr Enemy()=default;
    void attach(CollisionHandler& handler){collision=&handler;}
    int resetRegression(int x,int y,int facing){
        legacy=true;defeated=false;vertical=false;range=18;speed=36;
        homeX=x-12;homeY=y-14;direction=facing;
        int cells=0;
        id=collision->world().addGridObject({homeX,double(y-14)},Robot,24,28,2,true,[&](int localX,int localY)->U{
            const int px=localX/2,py=localY/2;
            const bool head=py<5&&px>=3&&px<=8,body=py>=4&&py<=10&&px>=2&&px<=9;
            const bool arms=py>=5&&py<=9&&(px<2||px>9);
            const bool legs=py>=11&&((px>=2&&px<=4)||(px>=7&&px<=9));
            if(!(head||body||arms||legs))return 0;
            ++cells;
            if(head){
                if(py<2||px==3||px==8)return 0x49332b;
                return py==2&&(px==4||px==7)?0x40312c:py==4?0xb47756:0xe1b08a;
            }
            if(arms)return py>=8?0xc38d68:0x66765a;
            if(legs)return py==13?0x292c30:0x3e4650;
            if(px==2||px==9||py==10)return 0x3a4836;
            return (px+py)%4==0?0x81916d:0x58694b;
        });
        return cells;
    }
    int reset(int x,int y,int type,int facing,bool walkVertical,float walkSpeed,double patrolRange){
        legacy=false;defeated=false;homeX=x;homeY=y;variant=type;direction=facing;
        vertical=walkVertical;speed=walkSpeed;range=patrolRange;animation.reset();
        animation.update(float(type)*.035f,true,speed>0);
        constexpr U colors[]={0x747e54,0x596f88,0x986047,0x786080};
        int cells=0;
        id=collision->world().addGridObject({double(x),double(y)},Robot,52,52,2,true,[&](int lx,int ly)->U{
            if(!(CrowdMask[variant][ly/2]&(1u<<(lx/2))))return 0;
            ++cells;return colors[variant];
        },{26,26});
        initialCells=cells;
        if(id>=0)face();
        return cells;
    }
    const Object& pose() const{return collision->world().objects[id];}
    bool valid() const{return id>=0;}
    void face(){
        const double fx=vertical?0:direction,fy=vertical?direction:0;
        const double a=vertical?(direction>0?HalfPi:3*HalfPi):(direction>0?0:Pi);
        auto& world=collision->world();const auto old=pose();
        world.setPose(id,old.position,a,fx,fy);
        if(world.visit(world.objectBounds(id),id,[&](int chunk){
            const int tag=world.objects[world.chunks[chunk].objectId].tag;
            return (tag==PlayerTag||isTerrain(tag))&&world.objectOverlapsChunk(id,chunk);
        }))world.setPose(id,old.position,old.rotation,old.cosine,old.sine);
    }
    double animationPosition() const{return animation.position();}
    SpriteFrame frame() const{
        const int index=speed>0?1+walkSequence.frames[animation.index()]:0;
        return {3,index*52,variant*52,52,52};
    }
    bool alive() const{
        if(!valid()||defeated)return false;
        if(!legacy)return true;
        if(!damaged())return true;
        const auto& w=collision->world();const auto& o=pose();
        for(int i=o.firstChunk;i<o.firstChunk+o.chunkCount;++i){
            const auto shape=w.chunks[i].layer2;
            for(int j=shape.first;j<shape.first+shape.count;++j)if(w.quads[j].alive)return true;
        }
        return false;
    }
    // Resolve gameplay defeat independently from the remaining collision pixels.
    void resolveDefeat(ParticleSystem& particles){
        if(legacy||!valid()||defeated||!damaged())return;
        auto& world=collision->world();
        const auto& o=pose();
        int remaining=0;
        for(int c=o.firstChunk;c<o.firstChunk+o.chunkCount;++c){
            const auto shape=world.chunks[c].layer2;
            for(int j=shape.first;j<shape.first+shape.count;++j)if(world.quads[j].alive)++remaining;
        }
        if(remaining*DefeatDivisor>initialCells)return;
        defeated=true;
        int fragments=0;
        for(int c=o.firstChunk;c<o.firstChunk+o.chunkCount;++c)
            world.remove(c,[](const OrientedQuad&){return true;},
                [&](const CollisionQuad& q,const OrientedQuad& part){
                    const int fragment=fragments++;
                    if(fragment%3!=0)return;
                    const float x=float(part.center.x),y=float(part.center.y);
                    particles.emit(x,y,float((x-o.position.x)*5),float((y-o.position.y)*5),
                        .45f+float(fragment%4)*.08f,4+float(fragment%5),q.color,ParticleKind::Debris);
                });
        particles.stain(float(o.position.x),float(o.position.y),18);
    }
    bool damaged() const{
        const auto& o=pose();
        for(int i=o.firstChunk;i<o.firstChunk+o.chunkCount;++i)
            if(collision->world().chunks[i].fineActive)return true;
        return false;
    }
    void update(float dt){
        if(!valid()||defeated||damaged()||speed<=0)return;
        const auto p=pose().position;
        const double d=direction*speed*dt;
        const WorldCoordinates next{p.x+(vertical?0:d),p.y+(vertical?d:0)};
        const double distance=vertical?next.y-homeY:next.x-homeX;
        if(absolute(distance)>range){
            direction=-direction;if(!legacy)face();return;
        }
        const Bounds limits=legacy?Bounds{0,0,WorldWidth-24,WorldHeight-28}:Bounds{26,26,WorldWidth-26,WorldHeight-26};
        const bool moved=collision->tryMove(id,next,limits,[&](int tag){return isTerrain(tag)||(!legacy&&tag==PlayerTag);});
        if(!moved){direction=-direction;if(!legacy)face();}
        if(!legacy)animation.update(dt*.65f,moved,true);
    }
    template<class Target>
    void draw(Target& target) const{
        if(!valid()||defeated)return;
        const auto& world=collision->world();
        const auto& o=pose();
        if(!intersects(world.objectBounds(id),target.view()))return;
        const auto image=frame();
        if(!legacy&&!damaged()){target.sprite(o.position,o.cosine,o.sine,image);return;}
        for(int chunk=o.firstChunk;chunk<o.firstChunk+o.chunkCount;++chunk){
            const auto shape=world.chunks[chunk].layer2;
            for(int i=shape.first;i<shape.first+shape.count;++i){
                const auto& q=world.quads[i];
                if(!q.alive)continue;
                if(legacy)target.quad(world.worldQuad(chunk,q),q.color);
                else {
                    const auto& c=world.chunks[chunk];
                    target.texturedQuad(world.worldQuad(chunk,q),{image.layer,image.x+int(c.offset.x+q.x),image.y+int(c.offset.y+q.y),int(q.width),int(q.height)});
                }
            }
        }
    }
};
} // namespace game
