// Shared by the DX12 tile baker and CPU collision, trees and runoff.
#ifdef __cplusplus
using std::min;
using std::max;
using std::sqrt;
using std::sin;
float dot(float3 a,float3 b){return a.dot(b);}
float3 cross(float3 a,float3 b){return a.cross(b);}
float lerp(float a,float b,float t){return a+(b-a)*t;}
float saturate(float x){return clamp(x,0.f,1.f);}
#define WATER_SETTINGS const Settings&
#else
struct Reach {float4 start,finish,water;};
#define WATER_SETTINGS Simulation
#endif
struct FreshWater {float bed,stage,wet,flow;};
FreshWater blankBed(float h){
    FreshWater r;r.bed=h;r.stage=-12000.f;r.wet=0;r.flow=0;return r;
}
FreshWater channel(WATER_SETTINGS s,Reach e,float3 n,float h,FreshWater best){
    float q=e.water.x*s.runoffScale;
    bool stream=q>=s.sourceArea;
    bool lake=e.water.y>=s.lakeMin && s.lakeSize>0;
    if(!stream&&!lake)return best;
    float3 a=make3(e.start.x,e.start.y,e.start.z);
    float3 b=make3(e.finish.x,e.finish.y,e.finish.z);
    float3 p=(n-a)*6371000.f;
    float3 dir=(b-a)*(6371000.f/max(1.f,e.water.w));
    float t=saturate(dot(p,dir)/max(1.f,e.water.w));
    float3 across=p-dir*(t*e.water.w);
    float phase=e.water.z;
    if(lake){
        // A flooded depression ends at the spill contour. Restrict its
        // footprint to the neighbourhood of this depression, with headlands.
        float radius=min(20500.f,2900.f+sqrt(e.water.y)*740.f)*s.lakeSize;
        float r2=dot(p,p);
        if(r2<radius*radius*1.8f){
            float delta=sin(dot(p,make3(.00057f,.00029f,.00041f))+phase)
                +.42f*sin(dot(p,make3(-.0014f,.0021f,.00033f)));
            float r=sqrt(r2)/radius+.105f*delta;
            float depth=e.start.w-h;
            float bed=lerp(h,max(h,e.start.w+34.f*(r-.94f)),smoothstep(.72f,.94f,r)*(1.f-smoothstep(1.02f,1.3f,r)));
            if(r<1.24f&&depth> -22.f){
                float weight=1.f-smoothstep(.88f,1.24f,r);
                if(weight>=best.wet){
                    best.bed=bed;best.stage=r<1.02f?e.start.w:-12000.f;
                    best.wet=weight;best.flow=0;
                }
            }
        }
    }
    if(!stream||dot(across,across)>160000000.f)return best;
    float u=6.2831853f*t;
    float sway=sin(3.14159265f*t);
    float bend=s.meander*sway*min(2700.f,e.water.w*.047f)
        *(.74f*sin(u*1.61f+phase)+.23f*sin(u*4.7f+phase*2.f)+.057f*sin(u*12.3f-phase));
    float3 d=across-cross(a,dir)*bend;
    float distance=sqrt(dot(d,d));
    // Point bars grow on the inside of a bend. Smaller ripples along the
    // bank break up the contour without a separate bank mesh.
    float station=t*e.water.w;
    float scallop=sin(station*.0127f+phase)+.42f*sin(station*.0431f-phase)+.16f*sin(station*.188f);
    float asymmetry=sin(u*4.7f+phase*2.f)*clamp(dot(d,cross(a,dir))*.04f,-1.f,1.f);
    float radius=s.riverWidth*clamp(1.38f*sqrt(q),35.f,930.f);
    radius*=1.f+.137f*sin(u*11.f+phase)+.064f*sin(u*29.f+phase)+.048f*scallop;
    float bank=s.bankWidth*clamp(radius*5.f,550.f,3150.f);
    if(distance>=radius+bank)return best;
    float z=lerp(e.start.w,e.finish.w,t);
    float offset=distance-radius;
    float influence=1.f-smoothstep(0.f,bank,offset);
    float depth=clamp(radius*.048f,2.f,24.f);
    float incline=.098f+.061f*asymmetry+.019f*scallop;
    float profile=z+min(28.f,offset*incline)+min(0.f,-depth*(1.f-distance/max(1.f,radius)));
    profile+=smoothstep(4.f,95.f,offset)*(.72f*scallop+.027f*clamp(h-z,-85.f,85.f));
    profile=max(z-depth,profile);
    float bed=lerp(h,profile,influence);
    // Keep only the cut channel wet. Terrain outside its banks may drop
    // below the local water datum on the far side of the valley.
    float weight=influence;
    if(weight>=best.wet && (best.flow>0||best.stage<0||best.bed>=best.stage)){
        best.wet=weight;best.bed=bed;
        best.stage=offset<min(60.f,bank*.19f)?z:-12000.f;
        best.flow=1;
    }
    return best;
}
#undef WATER_SETTINGS
