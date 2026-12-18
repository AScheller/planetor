#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include <cassert>
#include <future>
#include <memory>
#include <chrono>
#include <string>
#include <stdexcept>
using std::clamp;
using std::abs;
constexpr double R=6371000., rad=3.141592653589793/180.;
template<class T> struct Vec {
    T x,y,z;
    Vec operator+(Vec b)const{return {x+b.x,y+b.y,z+b.z};}
    Vec operator-(Vec b)const{return {x-b.x,y-b.y,z-b.z};}
    Vec operator*(T k)const{return {x*k,y*k,z*k};}
    T dot(Vec b)const{return x*b.x+y*b.y+z*b.z;}
    Vec cross(Vec b)const{return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
    T len()const{return std::sqrt(dot(*this));}
    Vec unit()const{return *this*(T(1)/len());}
};
using V=Vec<double>;
using float3=Vec<float>;
float3 f3(V p){return {float(p.x),float(p.y),float(p.z)};}
float3 make3(float x,float y,float z){return {x,y,z};}
struct float4 {
    float x,y,z,w;
    float4 operator+(float4 v)const{return {x+v.x,y+v.y,z+v.z,w+v.w};}
    float4 operator*(float t)const{return {x*t,y*t,z*t,w*t};}
};
float4 pack(V v,float w=0){return {float(v.x),float(v.y),float(v.z),w};}
float smoothstep(float a,float b,float t){t=clamp((t-a)/(b-a),0.f,1.f);return t*t*(3-2*t);}
uint32_t mix32(uint32_t v){
    v^=v>>16;v*=0x7feb352du;v^=v>>15;v*=0x846ca68bu;return v^(v>>16);
}
constexpr int N=128, grid=32;
std::vector<uint32_t> lattice(N*N*N);
void drainPlacement();
namespace climate {extern bool resetNeeded;}
void generate(uint32_t seed){
    climate::resetNeeded=true;
    drainPlacement();
    for(uint32_t i=0;i<lattice.size();++i) lattice[i]=mix32(i+seed*0x9e3779b9u);
}
float4 fetch(int x,int y,int z){
    uint32_t v=lattice[(x&127)+((y&127)<<7)+((z&127)<<14)];
    return float4{float(v&255),float((v>>8)&255),float((v>>16)&255),float(v>>24)}*(2.f/255.f)+float4{-1,-1,-1,-1};
}
float4 field(float3 p){
    int x=int(floorf(p.x)),y=int(floorf(p.y)),z=int(floorf(p.z));
    float a=smoothstep(0,1,p.x-x),b=smoothstep(0,1,p.y-y),c=smoothstep(0,1,p.z-z);
    auto row=[&](int j,int k){return fetch(x,j,k)*(1-a)+fetch(x+1,j,k)*a;};
    return (row(y,z)*(1-b)+row(y+1,z)*b)*(1-c)+(row(y,z+1)*(1-b)+row(y+1,z+1)*b)*c;
}
#include "../shaders/terrain.hlsli"
struct Simulation {
#define PARAM(key,label,value,lo,hi,fmt) float key=float(value);
#include "../shaders/parameters.inc"
#undef PARAM
};
static_assert(sizeof(Simulation)==176*sizeof(float));
struct Network;
struct Settings:Simulation {
    std::shared_ptr<const Network> network;
    float liveSoil=0;
    uint32_t seed=1847;
    float height(V n)const{return elevation(f3(n),sea,relief,scale,{warp,ridges,erosion,rugged});}
} world;
bool streaming=false, refreshForest=true;
#include "rivers.h"
#include "seasons.h"
#include "cycle.h"
#include "basin.h"
struct Camera {
    double lat=18,lon=0,alt=15300000,heading=0,pitch=90;
    V up,east,north,forward,right,top;
    double ground=0;
    void update(){
        lat=clamp(lat,-89.99999,89.99999);
        lon=std::remainder(lon,360.);
        pitch=clamp(pitch,-89.,90.);
        double l=lon*rad,t=lat*rad,h=heading*rad,p=pitch*rad;
        up={cos(t)*sin(l),sin(t),-cos(t)*cos(l)};
        east={cos(l),0,sin(l)};
        north=east.cross(up);
        right=east*cos(h)-north*sin(h);
        forward=up.cross(right)*(-cos(p))-up*sin(p);
        top=forward.cross(right);
        auto water=inland(world,up,world.height(up));
        ground=std::max({0.f,climate::stage(climate::at(up,0),water),water.bed+bedChange(up)});
        alt=clamp(alt,ground+double(world.clearance),65000000.);
    }
    void travel(double x,double z){
        V d=(up*(R+alt)+right*x+right.cross(up)*z).unit();
        lat=asin(d.y)/rad; lon=atan2(d.x,-d.z)/rad;
    }
    V light()const{
        if(world.solarMode>=.5f)return climate::sky().direction;
        double a=world.azimuth*rad,e=world.sun*rad;
        return up*sin(e)+(east*sin(a)+north*cos(a))*cos(e);
    }
} cam;
struct Patch {float4 center,du,dv,offset;};
struct Tree {float4 base,biology;};
std::vector<Patch> patches;
std::vector<Tree> trees,groundCover;
constexpr size_t maxPatches=16384;
double fovTan=.41421356, aspect=16./9.;
int deepest=0;
void tile(V p,V u,V v,int depth,double lodScale) {
    if(patches.size()>=maxPatches)return;
    double inv=1/p.len(),w=u.len()*inv*R;
    V n=p*inv,offset=(n-cam.up)*R;
    double bound=1.9*w+9300;
    double horizon=sqrt(cam.alt*(2*R+cam.alt))+sqrt(9200*(2*R+9200));
    V delta=offset-cam.up*cam.alt;
    if(delta.len()>horizon+bound) return;
    double z=delta.dot(cam.forward);
    double tx=aspect*fovTan;
    if(z < -bound || abs(delta.dot(cam.right))>tx*z+bound*sqrt(1+tx*tx)
        || abs(delta.dot(cam.top))>fovTan*z+bound*sqrt(1+fovTan*fovTan))return;
    // Extrude the patch radially from the sea to the highest allowed peak.
    // Reject only if both endpoints lie outside the same side plane.
    if(w<50000) {
        double radius=w*2.15+1;
        V peak=delta+n*9100;
        for(double sign:{-1.,1.}){
            V plane=cam.forward*tx+cam.right*sign;
            if(std::max(delta.dot(plane),peak.dot(plane)) < -radius*plane.len())return;
        }
    }
    // A near-vertical ray can see only a small fraction of a column. Clip
    // both ends of that column before refining its four children.
    if(w<50000){
        double radius=w*2.15+1;
        V peak=delta+n*9100;
        for(double sign:{-1.,1.}){
            V plane=cam.forward*fovTan+cam.top*sign;
            if(std::max(delta.dot(plane),peak.dot(plane)) < -radius*plane.len())return;
        }
    }
    double d=hypot(offset.len(),cam.alt-cam.ground);
    if((depth<3 || w>std::max(6.,d*.155/lodScale)) && depth<21 && patches.size()+4<=maxPatches) {
        for(int i:{-1,1})for(int j:{-1,1})tile(p+u*(.5*i)+v*(.5*j),u*.5,v*.5,depth+1,lodScale);
        return;
    }
    deepest=std::max(depth,deepest);
    patches.push_back({pack(n,w),pack(u*inv),pack(v*inv),pack(offset,depth)});
}
void selectTerrain(bool simulate=true){
    if(simulate){
        ensureNetwork();
        climate::sync();
        float anomaly=climate::at(cam.up,cam.ground).soil-.53f;
        if(abs(anomaly-world.liveSoil)>.08f){
            world.liveSoil=anomaly;refreshForest=true;
        }
        double clearance=cam.alt-cam.ground;
        auto old=basinVersion;
        updateBasin(cam.up,cam.alt);
        if(old!=basinVersion){
            cam.update();
            if(clearance<100)cam.alt=cam.ground+std::max(double(world.clearance),clearance);
        }
    }
    fovTan=tan(rad*world.fov*.5);
    V x{1,0,0},y{0,1,0},z{0,0,1};
    double lodScale=std::max(.05,double(world.quality));
    for(int attempt=0;attempt<6;attempt++){
        patches.clear();deepest=0;
        for(double s:{-1.,1.}){
            tile(x*s,y,z*s,0,lodScale);tile(y*s,z,x*s,0,lodScale);tile(z*s,x,y*s,0,lodScale);
        }
        if(patches.size()<maxPatches-16)break;
        lodScale*=.72;
    }
    // Near-first submission lets early depth reject shaded mountain slopes.
    auto distanceSquared=[](const Patch& t){
        auto a=t.offset;return a.x*a.x+a.y*a.y+a.z*a.z;
    };
    std::sort(patches.begin(),patches.end(),[&](const Patch& a,const Patch& b){
        return distanceSquared(a)<distanceSquared(b);
    });
}
// Extra ring of vertices folds down along the four edges, covering LOD transitions.
std::vector<uint16_t> indices(){
    std::vector<uint16_t> data;
    for(int y=0;y<grid+2;y++)for(int x=0;x<grid+2;x++){
        int i=x+y*(grid+3),j=i+grid+3;
        for(int k:{i,j,i+1,i+1,j,j+1})data.push_back(uint16_t(k));
    }
    return data;
}
V forestOrigin{};
V floorOrigin{};
struct Stand {
    V anchor;
    std::vector<Tree> items;
};
std::future<Stand> pendingTrees,pendingFloor;
void drainRoots();
void drainPlacement(){
    drainRoots();
    drainNetwork();
    drainBasin();
    if(pendingTrees.valid())pendingTrees.get();
    if(pendingFloor.valid())pendingFloor.get();
}
// Only the single pendingFloor worker accesses this ring. Cache rejected
// sites too. Store absolute coordinates in double precision, then repack
// relative to the new anchor so a handoff never moves a stone or a fern.
struct FloorCache{
    struct Site{uint64_t version=0;int x=0,y=0;V position{};float size=0,moisture=0;};
    std::vector<Site> cells=std::vector<Site>(192*192);
    int misses=0;
};
FloorCache coverCache;
Stand scatter(Camera camera,Settings settings,Catchment catchment,FloorCache& cache,uint64_t version){
    V n=camera.up;
    Stand out{n,{}};
    out.items.reserve(19150);
    cache.misses=0;
    double row=camera.lat*rad*R;
    for(int y=-78;y<=78;y++){
        int iy=int(floor(row))+y;
        double radius=std::max(1.,R*cos(floor(iy/512.)*512/R));
        double col=camera.lon*rad*radius;
        for(int x=-78;x<=78;x++){
            int ix=int(floor(col))+x;
            uint32_t seed=mix32(mix32(ix)^uint32_t(iy)^mix32(settings.seed));
            bool stone=float(seed&255)<settings.stones*69;
            if(!stone&&float((seed>>8)&255)>=settings.grass*255)continue;
            double X=ix+((seed>>16)&255)/255.,Y=iy+(seed>>24)/255.;
            if((X-col)*(X-col)+(Y-row)*(Y-row)>78*78)continue;
            auto& site=cache.cells[((iy%192+192)%192)*192+(ix%192+192)%192];
            if(site.version==version&&site.x==ix&&site.y==iy){
                if(site.size)out.items.push_back({pack(site.position-n*R,site.size),{site.moisture,0,0,0}});
                continue;
            }
            ++cache.misses;
            site={version,ix,iy};
            double lat=Y/R,lon=X/radius;
            V d{cos(lat)*sin(lon),sin(lat),-cos(lat)*cos(lon)};
            auto shore=inland(settings,d,settings.height(d));
            float h=shore.bed;
            if(h<shore.stage+.6f)continue;
            if(h<.24f||(!stone&&(h<settings.sand*.7||h>settings.snow-abs(d.y)*1400-350)))continue;
            float size=(.65f+.91f*float(mix32(seed)&255)/255)*(stone?-settings.stoneSize:settings.grassHeight);
            if(stone){
                float q=float(mix32(seed^9812)&65535)/65535;
                float outcrop=smoothstep(.22f,.84f,field(f3(d)*87113.f).x);
                size=-settings.stoneSize*(.18f+q*q*(1.43f+4.4f*outcrop*settings.outcropGain));
            }
            float moisture=.4f;
            if(!stone){
                auto water=catchment?catchment->sample(d):float4{};
                moisture=clamp(.17f+.31f*shore.wet+.78f*water.y+.14f*water.w+settings.humidity+settings.liveSoil*.5f,0.f,1.f);
                float health=clamp((.36f+moisture)*settings.fertility,.13f,1.35f);
                if(float(mix32(seed^41)>>24)>255*health)continue;
                size*=sqrtf(health);
            }
            site.position=d*(R+h);site.size=size;site.moisture=moisture;
            out.items.push_back({pack(site.position-n*R,size),{moisture,0,0,0}});
        }
    }
    return out;
}
#include "growth.h"
#include "roots.h"
// Placement runs from immutable snapshots. Keep the existing stand visible
// during flight. Seed changes fence both jobs before rewriting the lattice.
int mapMode=0;
void forest(){
    if(mapMode==3)return;
    // A changed site invalidates the pending stand, but never wait for it
    // during navigation. Keep the last complete stand until its replacement.
    static uint64_t revision=1;
    static uint64_t treeVersion=0,floorVersion=0;
    if(refreshForest)++revision;
    auto update=[&](auto build,std::future<Stand>& pending,V& anchor,std::vector<Tree>& items,double radius,bool enabled){
        auto& version=(&items==&trees)?treeVersion:floorVersion;
        if(!enabled){
            anchor={};items.clear();
            return;
        }
        auto accept=[&](Stand result){
            anchor=result.anchor;
            items=std::move(result.items);
        };
        if(pending.valid() && (!streaming||pending.wait_for(std::chrono::seconds(0))==std::future_status::ready)){
            auto ready=pending.get();
            if(version==revision)accept(std::move(ready));
        }
        if(version==revision&&(anchor-cam.up).len()*R<radius)return;
        if(!streaming){
            version=revision;
            accept(build(cam,world,basin));
        }else if(!pending.valid()){
            version=revision;
            pending=std::async(std::launch::async,build,cam,world,basin);
        }
    };
    double clearance=cam.alt-cam.ground;
    auto buildFloor=[v=revision](Camera eye,Settings s,Catchment soil){return scatter(eye,s,soil,coverCache,v);};
    update(buildFloor,pendingFloor,floorOrigin,groundCover,9,clearance<80&&(world.grass>0||world.stones>0));
    update(placeTrees,pendingTrees,forestOrigin,trees,65,clearance<810&&world.trees>.01&&cam.ground<world.treeLine+850);
    updateRoots(revision);
    refreshForest=false;
}
