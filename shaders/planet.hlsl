struct Simulation {
#define PARAM(key,label,value,lo,hi,fmt) float key;
#include "parameters.inc"
#undef PARAM
};
cbuffer Controls : register(b1) { Simulation sim; };
#define SHAPE float4(sim.warp,sim.ridges,sim.erosion,sim.rugged)
cbuffer Scene : register(b0) {
    float4 pole;      // sub-camera unit vector, altitude MSL
    float4 look;      // forward, tan half vertical FOV
    float4 side;      // right, aspect
    float4 top;       // up, near plane
    float4 sun;       // light direction, time
    float4 planet;    // sea level bias, relief, continental scale, snow
    float4 weather;   // cloud cover, exposure, width, height
    float4 origin;    // local forest offset
    float4 phase;     // metre-scale material origin, clearance
};
cbuffer History : register(b2) {
    float4 prevLook,prevSide,prevTop,eyeDelta,sampleOffset,outputSize;
    float4 basinU,basinV,basinFace,diagnostic;
    float4 levels; // river, lake, sea, local snow water equivalent
    float4 precip; // intensity, frozen fraction, wetness, cover
    float4 flux; // saturation, liquid input, wide shadow projection offset
    float4 phenology; // leaf retention, amber, flush, hardwood fraction
    float4 season; // growing conditions, local temperature, seasonal heat, motion blend
    float4 floorPhase; // periodic tangent-plane coordinates for the ground
};
Texture2D<float2> contacts:register(t19);
Texture2D<float4> lastFrame : register(t9);
struct Patch { float4 center,du,dv,offset; };
StructuredBuffer<Patch> patches : register(t0);
struct Plant {float4 base,biology;};
StructuredBuffer<Plant> trees : register(t1);
Texture2D<float4> drainage:register(t12);
Texture3D<float4> noiseTex : register(t2);
Texture2D<float4> surface : register(t3);
Texture2D<float> depthTex : register(t4);
Texture2D<float4> hud : register(t5);
SamplerState wrapLinear : register(s0);
static const float R=6371000.;
Texture2D<float4> atmosphereAtlas:register(t15);
float4 column(float3 n,float offset){
    float3 a=abs(n);
    int f=a.x>a.y?(a.x>a.z?0:2):(a.y>a.z?1:2);
    float3 v=f==0?n:(f==1?n.yzx:n.zxy);
    float2 xy=(v.yz/abs(v.x)+1)*16+1;
    xy+=float2(offset,34*(2*f+(v.x<0?1:0)));
    return atmosphereAtlas.SampleLevel(wrapLinear,xy/float2(80,204),0);
}
float snowWater(float4 pack,float h){
    float3 t=saturate((h-float3(0,1300,2900))/float3(1300,1600,2200));
    return lerp(lerp(lerp(pack.x,pack.y,t.x),pack.z,t.y),pack.w,t.z);
}
float4 field(float3 p) {
    float3 t=frac(p);
    return noiseTex.SampleLevel(wrapLinear,(floor(p)+t*t*(3-2*t)+.5)/128.,0)*2-1;
}
float4 tap(int3 p){return noiseTex.Load(int4(p&127,0));}
float4 manualField(float3 p){
    int3 k=int3(floor(p));
    float3 f=smoothstep(0,1,frac(p));
    float4 a=lerp(tap(k),tap(k+int3(1,0,0)),f.x);
    float4 b=lerp(tap(k+int3(0,1,0)),tap(k+int3(1,1,0)),f.x);
    float4 c=lerp(tap(k+int3(0,0,1)),tap(k+int3(1,0,1)),f.x);
    float4 d=lerp(tap(k+int3(0,1,1)),tap(k+int3(1,1,1)),f.x);
    return lerp(lerp(a,b,f.y),lerp(c,d,f.y),f.z)*2-1;
}
#define field manualField
#define make3 float3
#include "terrain.hlsli"
#undef field

struct Vertex {
    float4 pos:SV_Position;
    float3 rel:POSITION;
    float2 data:TEXCOORD;
    float2 canopy:TEXCOORD1;
    float3 river:TEXCOORD2;
    float3 normal:NORMAL;
};
float4 project(float3 p){
    float z=dot(p,look.xyz);
    float2 ndc=float2(dot(p,side.xyz)/side.w,dot(p,top.xyz))/look.w;
    return float4(ndc-sampleOffset.xy*float2(2,-2)*z/weather.zw,top.w,z);
}
// 12 bytes per sample, shared by the camera and sun. Cache slots contain
// planet-fixed elevations and two tangent derivatives, independent of the view.
RWStructuredBuffer<uint3> baked : register(u0);
StructuredBuffer<uint3> resident : register(t8);
#include "riverbed.hlsli"
StructuredBuffer<uint> streamBins:register(t13);
StructuredBuffer<Reach> streamData:register(t14);
uint riverBin(float3 n){
    float3 a=abs(n);
    uint f=a.x>a.y?(a.x>a.z?0:2):(a.y>a.z?1:2);
    float3 v=f==0?n:f==1?n.yzx:n.zxy;
    uint2 xy=uint2(clamp((v.yz/abs(v.x)+1)*128,0,255));
    return (2*f+(v.x<0?1:0))*65536+xy.y*256+xy.x;
}
float3 sphericalOffset(Patch tile,float2 xy) {
    float2 uv=xy/16.-1.;
    float3 d=tile.du.xyz*uv.x+tile.dv.xyz*uv.y;
    float b=2*dot(tile.center.xyz,d)+dot(d,d);
    float len=sqrt(1+b);
    return (d-tile.center.xyz*(b/(1+len)))/len;
}
float3 tangent(float3 n){return normalize(cross(n,abs(n.y)<.8?float3(0,1,0):float3(1,0,0)));}
[numthreads(64,1,1)]
void bakeCS(uint3 id:SV_DispatchThreadID) {
    Patch tile=patches[id.y];
    if(tile.dv.w<.5 || id.x>=1089)return;
    float2 xy=float2(id.x%33,id.x/33);
    float3 n=tile.center.xyz+sphericalOffset(tile,xy);
    float h;
    // Near the eye, many vertices fall inside one 32-bit angular precision
    // cell. Interpolate a fixed cube lattice instead of amplifying roundoff.
    float spacing=exp2(max(0,tile.offset.w-18));
    if(spacing>1){
        float2 start=floor(xy/spacing)*spacing;
        float2 f=frac(xy/spacing);
        float4 H;
        [unroll]for(int k=0;k<4;k++){
            float3 a=tile.center.xyz+sphericalOffset(tile,start+float2(k&1,k>>1)*spacing);
            float3 cube=a/max(max(abs(a.x),abs(a.y)),abs(a.z));
            float3 fixedDir=normalize(round(cube*4194304.));
            H[k]=elevation(fixedDir,sim.sea,sim.relief,sim.scale,SHAPE);
        }
        h=lerp(lerp(H.x,H.y,f.x),lerp(H.z,H.w,f.x),f.y);
    }else h=elevation(n,sim.sea,sim.relief,sim.scale,SHAPE);
    float2 slope=0;
    if(h>0 && tile.center.w<17000){
        float3 u=tangent(n),v=cross(n,u);
        float ds=clamp(tile.center.w*.027,4.,32.);
        slope.x=elevation(normalize(n+u*(ds/R)),sim.sea,sim.relief,sim.scale,SHAPE)-h;
        slope.y=elevation(normalize(n+v*(ds/R)),sim.sea,sim.relief,sim.scale,SHAPE)-h;
        slope/=ds;
    }
    FreshWater fresh=blankBed(h);
    float angle=0;
    uint bin=riverBin(n);
    uint stop=streamBins[bin+1];
    // At orbital LOD a single vertex covers kilometres. Dropping sub-grid
    // channels prevents isolated blue triangles and saves network fetches.
    [loop] for(uint j=tile.center.w>320000?stop:streamBins[bin];j<stop;j++){
        Reach e=streamData[streamBins[j]];
        if(tile.center.w>54000 && e.water.y<sim.lakeMin)continue;
        FreshWater test=channel(sim,e,n,h,fresh);
        if(test.flow>0 && test.wet>0 && (fresh.flow==0 || test.bed!=fresh.bed)){
            float3 dir=e.finish.xyz-e.start.xyz,axis=tangent(n);
            angle=atan2(dot(dir,cross(n,axis)),dot(dir,axis));
        }
        fresh=test;
    }
    // Bed is full precision. Pack local depth, riparian mask and flow azimuth.
    float depth=clamp(fresh.stage-fresh.bed,-36.,1024.);
    uint flow=fresh.flow>0?1+uint(saturate(angle/6.283185+.5)*254):0;
    uint waterBits=f32tof16(depth)|(uint(fresh.wet*255)<<16)|(flow<<24);
    baked[uint(tile.du.w)*1089+id.x]=uint3(asuint(fresh.bed),f32tof16(slope.x)|(f32tof16(slope.y)<<16),waterBits);
}
// The same displacement follows the eye, ground plants, tree roots and
// both shadow and camera surfaces. Never invalidate the global tile cache.
float2 basinCoord(float3 p){
    return float2(basinU.w,basinV.w)+float2(dot(p,basinU.xyz),dot(p,basinV.xyz))/max(.1,1+dot(p,basinFace.xyz));
}
float4 runoff(float2 p){
    float fade=basinFace.w*(1-smoothstep(112,126,max(abs(p.x),abs(p.y))));
    float4 basin=drainage.SampleLevel(wrapLinear,(p+128.5)/256,0);
    basin.y=saturate(basin.y+(.52*flux.x-.276)+.27*flux.y*basin.z);
    basin.z=saturate(basin.z*(1+.75*flux.y));
    return basin*fade;
}
float3 windVector();
float oceanDisplace(float3 worldPos,float waterDepth,float dist,float kind){
    if(waterDepth<=.05||dist>5500||sim.waves<=.001)return 0;
    float fade=smoothstep(.08,4.2,waterDepth)*(1-smoothstep(900,5200,dist));
    if(fade<=.001)return 0;
    float3 pos=worldPos+phase.xyz;
    float3 w=windVector(),a=cross(pole.xyz,w);
    float t=sun.w*sim.waveSpeed;
    float scale=max(.3,sim.waveScale)*(kind>1.5?.48:1.);
    float h=0;
    // 4 multi-directional trochoidal swells for genuine 3D surface motion.
    static const float ang[4]={0.12,-0.58,1.18,-1.42};
    static const float len[4]={42.,25.,14.5,8.2};
    static const float amp[4]={.34,.21,.12,.065};
    [unroll]for(int j=0;j<4;j++){
        float3 dir=w*cos(ang[j])+a*sin(ang[j]);
        float k=6.2831853/(len[j]*scale);
        float phi=dot(dir,pos)*k-sqrt(sim.gravity*k)*t+j*1.91;
        float s=sin(phi);
        // Sharpen crests, flatten troughs like real ocean swells.
        h+=amp[j]*(s+.35*(s*s-.5));
    }
    float windBoost=lerp(.55,1.45,saturate(sim.wind/32.));
    return h*fade*sim.waves*windBoost*(kind>1.5?.32:1.);
}
Vertex terrainVS(uint id:SV_VertexID,uint instance:SV_InstanceID) {
    Patch tile=patches[instance];
    int2 raw=int2(id%35,id/35)-1;
    int2 xy=clamp(raw,0,32);
    float3 delta=sphericalOffset(tile,xy);
    float3 n=tile.center.xyz+delta;
    uint3 data=resident[uint(tile.du.w)*1089+xy.x+xy.y*33];
    float h=asfloat(data.x);
    float3 surfacePoint=tile.offset.xyz+R*delta;
    float4 hydro=0;
    float3 changes=0;
    if(basinFace.w>0 && dot(surfacePoint,surfacePoint)<1.e7){
        float2 coord=basinCoord(surfacePoint);
        hydro=runoff(coord);
        h+=hydro.x;
        float du=runoff(coord+float2(1,0)).x-runoff(coord-float2(1,0)).x;
        float dv=runoff(coord+float2(0,1)).x-runoff(coord-float2(0,1)).x;
        changes=.5*(du*basinU.xyz+dv*basinV.xyz);
    }
    float rawDepth=f16tof32(data.z&65535);
    float depth=rawDepth-hydro.x;
    float riparian=((data.z>>16)&255)/255.;
    float flow=float(data.z>>24);
    float nearField=1-smoothstep(40000,120000,length(surfacePoint));
    float tide=levels.z*nearField;
    if(rawDepth>-36)depth+=nearField*(flow>.5?levels.x:levels.y);
    float skirt=any(raw!=xy)?min(12500.,tile.center.w*.18+8):0;
    float waterSurf=max(h+max(0,depth),tide);
    float waveHeave=0;
    if(skirt==0){
        float camDist=length(surfacePoint-pole.xyz*pole.w);
        if(depth>0 && h+depth>tide)waveHeave=oceanDisplace(surfacePoint+n*waterSurf,depth,camDist,flow>.5?3.:2.);
        else if(h<tide)waveHeave=oceanDisplace(surfacePoint+n*tide,tide-h,camDist,1.);
    }
    Vertex o;
    o.rel=tile.offset.xyz+R*delta+n*(waterSurf+waveHeave-skirt)-pole.xyz*pole.w;
    o.pos=project(o.rel);
    o.river=float3(depth,riparian,flow);
    o.data=float2(h-tide*(1-smoothstep(4,24,abs(h))),hydro.y);o.canopy=hydro.zw;
    float3 u=tangent(n);
    o.normal=normalize(n-changes-u*f16tof32(data.y&65535)-cross(n,u)*f16tof32(data.y>>16));
    return o;
}
float hash(float2 p);
#include "detail.hlsli"
#include "forest.hlsli"
Texture2D<float> sunDepth:register(t7);
SamplerComparisonState shadowFilter:register(s1);
float4 sunProject(float3 p){
    float3 right=normalize(cross(sun.xyz,abs(sun.y)<.8?float3(0,1,0):float3(1,0,0)));
    float3 up=cross(right,sun.xyz);
    float span=clamp(phase.w*3+48,48,2800);
    return float4((float2(dot(p,right),dot(p,up))+flux.zw)/span,.5+dot(p,sun.xyz)/18000,1);
}
float4 terrainShadowVS(uint id:SV_VertexID,uint instance:SV_InstanceID):SV_Position{
    return sunProject(terrainVS(id,instance).rel);
}
Vertex forestShadowVS(uint id:SV_VertexID,uint instance:SV_InstanceID){
    Vertex o=treeVertex(id,instance);o.pos=sunProject(o.rel);return o;
}
// A 12 metre local projection captures blade and grass occlusion at
// ~12 mm per texel. Its light-space origin tracks whole texels.
Texture2D<float> foliageDepth:register(t20);
float4 leafProject(float3 p){
    float3 right=tangent(sun.xyz);
    float3 up=cross(right,sun.xyz);
    float2 xy=float2(dot(p,right),dot(p,up))+floorPhase.zw;
    return float4(xy/6,.5+dot(p,sun.xyz)/128,1);
}
Vertex leafShadowVS(uint id:SV_VertexID,uint instance:SV_InstanceID){
    Vertex o=treeVertex(id,instance);
    o.pos=leafProject(o.rel);
    return o;
}
float localShade(float3 p,float3 normal){
    float4 sc=leafProject(p+normal*.006);
    float fade=smoothstep(.74,.99,max(abs(sc.x),abs(sc.y)));
    float weight=sim.leafShadow*(1-fade)*(1-smoothstep(8,12,phase.w));
    if(weight<=0||abs(sc.z-.5)>.49)return 1;
    float2 uv=sc.xy*float2(.5,-.5)+.5;
    float sum=0;
    [unroll]for(int k=0;k<4;k++){
        float2 tap=float2(k%2,k/2)-.5;
        sum+=foliageDepth.SampleCmpLevelZero(shadowFilter,uv+tap*.00109,sc.z+.012/128);
    }
    return lerp(1,sum*.25,weight);
}
void shadowPS(Vertex i){
    i.data.y=round(i.data.y);
    crownCoverage(i,0);
    if(i.data.y>0)leafMask(i);
    if(i.data.y==-4)frondMask(i);
}
float sunlightAt(float3 p,float3 n){
    if(phase.w>=3000 || sim.shadows==0)return 1;
    float texel=clamp(phase.w*3+48,48,2800)/512.;
    float4 sc=sunProject(p+n*(.64*texel));
    float2 uv=sc.xy*float2(.5,-.5)+.5;
    float fade=smoothstep(.78,.99,max(abs(sc.x),abs(sc.y)));
    if(fade>=1)return 1;
    // Reverse-Z blocker distance estimates the width of the solar disc
    // on the receiver. Keep contacts sharp, broaden higher crown shadows.
    // Average blocker separation, not depth, to keep empty sky texels
    // from cancelling the penumbra of adjacent needles.
    float4 depth=sunDepth.GatherRed(wrapLinear,uv);
    float4 gaps=clamp((depth-sc.z)*18000,0,1.09*texel/(.00465*max(.01,sim.sunSize)));
    float gap=dot(gaps,.25);
    float radius=clamp(.53+gap*.00465*sim.sunSize/texel,.53,1.62)/1024;
    float bias=(.022+texel*.51)/18000.;
    float sum=0;
    [unroll]for(int k=0;k<4;k++){
        float2 tap=float2(k%2,k/2)*2-1;
        sum+=sunDepth.SampleCmpLevelZero(shadowFilter,uv+tap*radius,sc.z+bias);
    }
    return lerp(sum*.25,1,fade);
}
float4 materialPS(Vertex i):SV_TARGET {
    i.data.y=round(i.data.y);
    crownCoverage(i,sampleOffset.z*.375);
    float3 micro=i.rel+pole.xyz*pole.w+phase.xyz;
    float4 m=pineMaterial(i,micro);
    m.rgb*=1-.26*precip.z;
    if(levels.w>.01 && i.data.y!=-3){
        float dust=field(micro*1.25).y;
        float hold=m.w>=.25?.55:m.w==.125?.12:saturate(dot(i.normal,pole.xyz));
        float load=1-exp(-levels.w*.32);
        float mask=smoothstep(.19,.91,load*hold+.42*dust);
        m.rgb=lerp(m.rgb,float3(.69,.78,.85)*(.8+.19*dust),mask);
    }
    return m;
}
[earlydepthstencil]
float4 terrainPS(Vertex i):SV_TARGET {
    float3 p=i.rel+pole.xyz*pole.w;
    float3 n=normalize(pole.xyz+p/R);
    
    float3 norm=normalize(i.normal);
    float slope=1-abs(dot(norm,n));
    float3 micro=p+phase.xyz;
    
    float h=i.data.x;
    float4 climate=field(n*6.28);
    float4 stone=field(n*317.3);
    float4 grit=field(micro*.25);
    float detail=grit.y+.55*field(micro*1).x+.25*field(micro*4).z;
    float belt=0;
    if(sim.solarMode>.5){
        float latitude=abs(n.y);
        float dry=1-smoothstep(.04,.25,abs(latitude-.46));
        belt=sim.zoneStrength*(.23*(1-smoothstep(.08,.37,latitude))-.21*dry+.22*field(n*8.34).y);
    }
    if(diagnostic.x>2.5){
        float mean=sim.airTemp-34*n.y*n.y-max(0,h)*sim.lapse*.001;
        float3 biome=mean< -6?(h>2400?float3(.64,.55,.68):float3(.91,.97,1)):
            mean<2?float3(.41,.6,.66):belt+sim.humidity<-.2?float3(.92,.64,.26):
            mean<8?float3(.06,.35,.38):mean<17?float3(.32,.68,.34):mean<22?float3(.68,.77,.24):float3(.045,.47,.21);
        return float4(h<0||i.river.x>0?float3(.036,.103,.19):biome*(.85+.22*dot(norm,n)+.1*stone.x),0);
    }
    float humidity=belt+sim.humidity+i.data.y*.41+climate.x*.65+climate.y*.27+stone.w*.22;
    float ice=smoothstep(.92,1.055,abs(n.y)+sim.ice+stone.z*.036+climate.z*.064)*saturate(sim.ice*40);
    float snowline=planet.w-abs(n.y)*1400+sim.solarMode*season.z*n.y*1340+climate.w*480+stone.x*320+detail*32;
    if(i.river.x>0 && h+i.river.x>0){
        float d=i.river.x;
        float distW=length(i.rel);
        // Deep, rich alpine/forest river & lake absorption (no pale milky look).
        float3 absorb=exp(-d*float3(.55,.22,.11));
        float3 deepRiver=float3(.002,.014,.024);
        float3 midRiver=float3(.008,.048,.052);
        float3 volume=lerp(deepRiver,midRiver,exp(-d*.28));
        float3 gravel=float3(.14,.112,.068)*(.76+.38*detail+.16*stone.y);
        float cFade=(1-smoothstep(.35,4.2,d))*(1-smoothstep(35,220,distW))*saturate(dot(n,sun.xyz)*3.5);
        float caust=0;
        if(cFade>.01){
            float c1=abs(field(micro*1.25+float3(sun.w*.22,0,-sun.w*.17)).x);
            float c2=abs(field(micro*2.05+float3(-sun.w*.19,0,sun.w*.25)).y);
            caust=pow(saturate(1-min(c1,c2)*2.7),3.2)*cFade;
        }
        float3 bedCol=gravel*(1+.95*caust);
        float3 waterColor=lerp(volume,bedCol,absorb);
        // Fine foaming froth only right against shallow flowing margins.
        float edgeZone=saturate(1-d/.52)*(i.river.z>.5?1:.28);
        float lace=smoothstep(.18,.62,field(micro*2.2-sun.w*.45).x*.55+field(micro*6.4+sun.w*.7).y*.45+.22*edgeZone);
        float bankFoam=edgeZone*edgeZone*lace*sim.foam*.48*(1-smoothstep(140,850,distW));
        waterColor=lerp(waterColor*sim.depthTint,float3(.74,.82,.84),bankFoam);
        return float4(waterColor,i.river.z<.5?2:3+i.river.z/255.);
    }
    humidity+=.34*i.river.y;
    if(h<0) {
        float d=-h;
        float distW=length(i.rel);
        float shelf=exp(-d/max(10.,sim.shelf));
        // Deep dramatic ocean sapphire -> rich emerald shallows -> dark wet sand at shoreline.
        float3 deepSea=float3(.0008,.0075,.026);
        float3 midSea=float3(.0055,.076,.098);
        float3 sea=lerp(deepSea,midSea,pow(shelf,1.85));
        float3 wetSand=float3(.22,.152,.082)*(.85+.25*detail+.16*stone.z);
        float cFade=(1-smoothstep(.45,5.5,d))*(1-smoothstep(55,340,distW))*saturate(dot(n,sun.xyz)*3.5);
        float caust=0;
        if(cFade>.01){
            float c1=abs(field(micro*.95+float3(sun.w*.18,0,-sun.w*.14)).x);
            float c2=abs(field(micro*1.75+float3(-sun.w*.16,0,sun.w*.22)).y);
            caust=pow(saturate(1-min(c1,c2)*2.6),3.2)*cFade;
        }
        float3 absorb=exp(-d*float3(.52,.18,.075));
        sea=lerp(sea,wetSand*(1+1.05*caust),absorb*.95);
        // Organic retreating swash & thin lacy surf crests along the wet beach.
        float shoreBand=1-smoothstep(0.,2.8,d);
        float surf=0;
        if(shoreBand>.005 && sim.foam>0){
            float warp=field(micro*.19).x*2.1+field(micro*.57).y*.65;
            float waveWash=sin(d*3.2-sun.w*sim.waveSpeed*1.85+warp);
            float crest=pow(saturate(.5+.5*waveWash),7);
            float lace=field(micro*1.8+float3(sun.w*.11,0,0)).x*.5+field(micro*5.4-float3(0,0,sun.w*.17)).y*.5;
            float web=smoothstep(.02,.52,lace+.28*shoreBand);
            float swash=saturate(1-d/.36)*smoothstep(-.12,.42,lace+.28);
            float breakers=crest*smoothstep(.12,2.2,d)*(1-smoothstep(1.5,2.8,d))*smoothstep(.04,.48,lace+.18);
            surf=saturate((swash*.85+breakers*.65)*web)*sim.foam*(1-smoothstep(380,2200,distW));
        }
        sea=lerp(sea*sim.depthTint,float3(.82,.88,.90),surf);
        return float4(lerp(sea,float3(.68,.82,.94),ice),ice>=.5?0:1-ice);
    }
    float dist=length(i.rel);
    float4 cliffs=field(micro/128);
    float4 crags=field(micro*.03125+cliffs.xyz*.46);
    float4 cracks=field(micro*.125+crags.yzx*.48);
    float4 rubble=field(micro*.5+cracks.yzx*.29);
    float4 grit2=field(micro*4);
    float fine=1-smoothstep(230,3200,dist);
    float shape=.53*cliffs.y+.31*crags.w+.21*cracks.y+.12*rubble.w+.07*grit2.x*fine;
    float seam=sin(.177*h+5*cliffs.z+2*crags.x+.75*cracks.z);
    float fault=abs(crags.x+.31*cracks.y+.11*rubble.w);
    float fracture=1-smoothstep(.018,.14,fault);
    float bedding=(.2*seam-.25*fracture+.17*cracks.w)*sim.strata;
    float3 grass=lerp(float3(.184,.157,.058),float3(.033,.073,.023),smoothstep(-.4,.28,humidity+.15*shape));
    float arid=smoothstep(.13,.56,-humidity+.19-abs(n.y)*.45);
    float3 sand=float3(.51,.32,.157)*(.92+.26*stone.z+.22*shape);
    float3 rock=lerp(float3(.065,.065,.067),float3(.243,.206,.167),saturate(.49+.41*stone.y+.32*shape));
    rock*=max(.15,1+bedding+.24*crags.z+.16*rubble.w);
    float3 land=lerp(grass,sand,arid);
    float steep=smoothstep(.04,.31,slope+.04*shape);
    float altitude=smoothstep(snowline-980,snowline+80,h);
    float woodline=min(sim.treeLine,planet.w-180)-abs(n.y)*1150;
    float standNoise=field(n*26891).z;
    float canopy=sim.trees*smoothstep(sim.clearing*1.35-.76,sim.clearing*1.35-.31,standNoise)
                 *(1-smoothstep(woodline-180,woodline+130,h))*(1-steep);
    float3 understory=lerp(float3(.072,.049,.022),float3(.024,.052,.021),smoothstep(80,630,dist));
    land=lerp(land,understory*(.96+.45*shape),saturate(canopy*1.3));
    land=lerp(land,rock,saturate(steep+altitude*.88));
    land=lerp(sand*1.09,land,smoothstep(1,sim.sand,h+detail*2));
    float sheltered=dot(norm,windVector());
    float retention=smoothstep(-.095,.095,1-slope-cos(radians(sim.repose)));
    float snowGain=h-snowline+stone.y*290-slope*3100/sim.snowSlope;
    snowGain+=sim.driftLoad*min(1.5,sim.wind/16)*400*sheltered;
    snowGain+=sim.snowDrift*(cliffs.x*240+crags.x*295+cracks.y*168+rubble.w*86+detail*65);
    float snow=max(ice,retention*smoothstep(-175,148,snowGain));
    float packMM=snowWater(column(n,0),h);
    float load=1-exp(-packMM*.42);
    snow=max(snow,retention*smoothstep(.04,.9,load*(1+.48*detail+.24*shape)));
    float soaked=precip.z*(1-smoothstep(30000,95000,dist));
    float wetBeach=(1-smoothstep(0.,1.75,h+.28*detail))*(1-snow);
    land*=1-max(.32*max(sim.wetness,soaked),.42*wetBeach);
    land=lerp(land,lerp(float3(.56,.68,.78),float3(.91,.957,1),.55+.24*shape),snow);
    float3 bump=crags.yzw*.17+cracks.xyz*.16+rubble.zxy*.115+grit2.xyz*.085*fine;
    bump+=sim.strata*(seam*cracks.yxz*.14+fracture*crags.zxy*.23);
    norm=normalize(norm+bump*sim.grain*(1-.82*snow));
    // Layer soil aggregates, fractured mineral plates and centimetre gravel.
    // Fade frequencies as their projected footprint approaches one pixel.
    float3 nearPos=micro;
    if(dist<220){
        float pixelSpan=max(.0001,dist*look.w*2/weather.w);
        float4 aggregate=field(nearPos*2+cracks.xyz*.61);
        float4 soil=field(nearPos*8+aggregate.yzw*.81);
        float4 chip=0,fleck=0;
        [branch]if(pixelSpan<.065)chip=field(nearPos*32+soil.yzw*.72);
        [branch]if(pixelSpan<.016)fleck=field(nearPos*128+chip.zxy*.4);
        float a=1-smoothstep(.04,.19,pixelSpan);
        float b=1-smoothstep(.012,.049,pixelSpan);
        float c=1-smoothstep(.003,.012,pixelSpan);
        float3 fissure=nearPos*.5+aggregate.xyz*.11;
        float joint=abs(field(fissure).x+.28*aggregate.z+.11*soil.y*a);
        float seam=1-smoothstep(.01,.072,joint);
        float granules=soil.y*.35*a+chip.y*.29*b+fleck.z*.31*c;
        float moss=smoothstep(-.32,.56,aggregate.w+.44*soil.x+.23*chip.w*b+humidity);
        float woodland=canopy*(1-snow)*(1-steep);
        float3 duff=lerp(float3(.08,.043,.018),float3(.048,.064,.021),moss);
        land=lerp(land,duff*(1-.34*soaked),saturate(woodland*1.95));
        // Leaf litter accumulates in shallow hollows. Each cell has its own
        // orientation, serrated outline, midrib and warm decomposing edges.
        if(dist<36 && sim.litter>0){
            float3 E=tangent(n),N=cross(n,E);
            float2 plane=float2(dot(micro,E),dot(micro,N));
            float2 cell=plane*6;
            float seed=hash(floor(cell)+65536);
            float2 q=frac(cell)-.5;
            float2 d=float2(cos(seed*6.28),sin(seed*6.28));
            float2 uv=float2(dot(d,q),dot(float2(-d.y,d.x),q));
            float edge=abs(uv.y)*2.1+2.52*uv.x*uv.x+.012*cos(uv.x*91);
            float amount=sim.litter*phenology.w*(.14+.7*phenology.y+.4*(1-phenology.x));
            float mask=(1-.84*sim.scanWeight)*(1-smoothstep(.23,.29,edge))*smoothstep(seed-.04,seed+.04,amount+.28*aggregate.x)*woodland;
            float3 leaf=lerp(float3(.114,.042,.013),float3(.43,.188,.035),seed)*(.74+.24*sign(uv.y));
            leaf*=.87+.34*(1-smoothstep(.0,.015,abs(uv.y)));
            land=lerp(land,leaf,mask*(1-smoothstep(12,36,dist)));
        }
        float strata=abs(sin(h*4.8+2.7*aggregate.y+soil.w*.5));
        float lining=1-smoothstep(.008,.1,strata);
        float rough=(1-.84*snow)*sim.grain;
        float3 highlights=lerp(float3(.101,.078,.065),float3(.25,.219,.172),chip.z*.5+.5);
        float gravel=smoothstep(.49,.65,chip.x+.15*fleck.y*c)*b;
        land=lerp(land,highlights,gravel*.17*(1-snow));
        float close=1-smoothstep(95,220,dist);
        land*=max(.25,1+close*rough*(granules+aggregate.z*.26-steep*(seam*.51+lining*.22)));
        float3 slopeDetail=aggregate.xyz*.21+soil.yzw*a*.26+chip.zxy*b*.24+fleck.yzw*c*.16;
        float surface=sim.scanWeight*(1-smoothstep(18,46,dist))*(1-snow);
        float floorMask=surface*saturate(.31+canopy*2.7)*(1-steep)*smoothstep(3,14,h);
        norm=normalize(norm+close*rough*slopeDetail*(1-.81*floorMask));
        [branch]if(floorMask>.012){
            woodlandFloor(i.rel,n,floorMask,moss,soaked,land,norm);
            // Break the repeating soil scan with connected moss patches
            // along damp depressions and the margins of litter beds.
            float velvet=smoothstep(.22,.74,.53*aggregate.w+.32*soil.x*a+.29*cracks.z+.24*moss);
            float3 forestMoss=lerp(float3(.024,.043,.012),float3(.091,.109,.029),moss);
            forestMoss*=max(.36,1+.33*aggregate.y+.26*chip.z*b);
            land=lerp(land,forestMoss,saturate(velvet*floorMask*(.44+.36*soaked)));
        }
        [branch]if(surface*steep>.12)granite(micro,i.rel,surface*steep,land,norm);
    }
    // Moist soil, silty fans and washed channels below the snow line.
    float runoffMask=smoothstep(.42,.82,i.canopy.x+detail*.055);
    float exposed=(1-snow)*(1-steep*.55);
    float3 silt=lerp(float3(.096,.056,.029),float3(.182,.131,.074),saturate(.5+shape));
    land=lerp(land,silt,i.canopy.y*.74*exposed);
    land=lerp(land,float3(.031,.040,.034)*(.91+.42*detail),.64*runoffMask*exposed);
    land*=1-exposed*(.19*i.data.y+.18*runoffMask);
    float3 faceNormal=cross(ddy(i.rel),ddx(i.rel));
    if(i.river.y>0){
        float3 actual=normalize(faceNormal);
        if(dot(actual,n)<0)actual=-actual;
        norm=normalize(lerp(norm,actual,.74*i.river.y));
        float bar=(1-smoothstep(.03,1.9,-i.river.x+.51*crags.w+.42*detail))*i.river.y;
        float ripples=field(n*67413).x*.51+field(n*128180).w*.37+field(n*435301).z*.25;
        float lineMask=smoothstep(.05,.46,ripples+.13*standNoise);
        land*=1+i.river.y*(.43*ripples-.34*lineMask)*smoothstep(52,540,dist);
        land=lerp(land,float3(.137,.108,.068)*(.95+.41*detail+.33*stone.y),bar*(1-snow));
    }
    // Continue the far canopy beyond the 3-D instance ring. Match the CPU
    // gap threshold and filter stand detail as the projected footprint grows.
    if(dist>310 && dist<48000 && h<woodline+180 && h>sim.sand*.6){
        float cover=smoothstep(sim.clearing*1.35-.74,sim.clearing*1.35-.54,standNoise)
            *smoothstep(310,660,dist)*(1-smoothstep(22000,48000,dist))
            *saturate(sim.trees*1.65)*(1-steep)*(1-snow)*smoothstep(5,62,sim.standAge);
        float4 crown=field(micro*.125);
        float grove=field(micro*.03125).x;
        float3 pine=lerp(float3(.011,.026,.014),float3(.073,.112,.033),
            saturate(.43+.28*grove+.45*crown.z));
        pine=lerp(pine,pine*float3(3.54,.95,.43),phenology.y*phenology.w);
        pine*=.81+.57*crown.x*(1-smoothstep(2800,11000,dist));
        land=lerp(land,pine,cover);
        norm=normalize(norm+cover*crown.yzw*.43*(1-smoothstep(2800,11000,dist)));
    }
    float ao=1-.26*fracture*(1-snow)*steep;
    [branch]if(phase.w<20 && dist<16){
        float3 east=normalize(cross(pole.xyz,float3(0,1,0)));
        float2 uv=float2(dot(i.rel,east),dot(i.rel,cross(east,pole.xyz)))/32+.5;
        float contact=contacts.SampleLevel(wrapLinear,uv,0).r;
        ao*=1-min(.92,contact*sim.occlusion)*(1-smoothstep(10,16,dist));
    }
    return float4(land*ao*(1+.11*stone.z+.14*detail*fine+.085*crags.w),-1-dot(norm,sun.xyz));
}

float4 screenVS(uint id:SV_VertexID):SV_Position {
    return float4(id==2?3:-1,id==1?3:-1,0,1);
}
float3 ray(float2 pixel){
    float2 xy=((pixel+sampleOffset.xy)/weather.zw*2-1)*float2(side.w,-1)*look.w;
    return look.xyz+xy.x*side.xyz+xy.y*top.xyz;
}
float depth(int2 px){return top.w/max(1e-12,depthTex.Load(int3(px,0)));}
float hash(float2 p){
    uint v=(uint)p.x*0x9e3779b9u+(uint)p.y*0xc2b2ae35u;
    v^=v>>16;v*=0x7feb352du;v^=v>>15;v*=0x846ca68bu;return float(v^(v>>16))/4294967296.;
}
float3 derivative(int2 xy,int2 axis,float3 p) {
    float3 a=ray(xy+axis+.5)*depth(xy+axis)-p;
    float3 b=p-ray(xy-axis+.5)*depth(xy-axis);
    return dot(a,a)<dot(b,b)?a:b;
}
// Interleaved screen-space horizon samples gather nearby reflected diffuse light.
float3 bounce(int2 pixel,float3 p,float3 normal,float jitter,out float visibility) {
    float3 light=0;
    float occ=0;
    float range=length(p);
    float farWeight=smoothstep(35,145,range);
    float radius=min(8.,.18*range);
    // Rotate a fixed spiral once per pixel. Ignore depth reads outside
    // the active viewport, including the unused edge at adaptive scales.
    float2 dir=float2(cos(jitter*6.283185),sin(jitter*6.283185));
    [unroll] for(int i=0;i<10;i++){
        int2 q=pixel+int2(round(dir*(1.6+i*i*.48)));
        dir=float2(-.737369*dir.x-.67549*dir.y,.67549*dir.x-.737369*dir.y);
        q=clamp(q,0,int2(weather.zw)-1);
        float3 d=ray(q+.5)*depth(q)-p;
        float len=length(d);
        float w=saturate(dot(normal,d/max(.001,len))-.055)*saturate(1-len/max(.01,radius));
        occ+=w;
        light+=surface.Load(int3(q,0)).rgb*w;
    }
    visibility=saturate(1-occ*lerp(.213,.13,farWeight));
    return light*.054;
}
float traceSun(float3 p,float3 normal,float jitter) {
    float stepLen=max(.11,length(p)*look.w*3/weather.w);
    p+=normal*stepLen*.75;
    float shade=1;
    [loop] for(int i=0;i<18;i++){
        float3 q=p+sun.xyz*(stepLen*(1+jitter*.17));
        float4 clip=project(q);
        float2 uv=clip.xy/clip.w*float2(.5,-.5)+.5;
        if(any(uv<0)||any(uv>=1)||clip.w<0) break;
        float diff=clip.w-depth(int2(uv*weather.zw));
        if(diff>stepLen*.032 && diff<stepLen*2.1) {shade=smoothstep(12,18,(float)i);break;}
        stepLen*=1.34;
    }
    return shade;
}
float cloud(float3 n,float lod){
    float3 p=n*(15.3/sim.size);
    float4 wind=manualField(p*.52);
    p+=wind.xyz*.74;
    float4 f=manualField(p*1.83);
    p+=f.yzw*.43*sim.turbulence;
    float a=f.x*.46+wind.w*.34;
    float amp=.40;
    [loop] for(int i=0;i<11;i++){
        p=p*2.056;
        float4 v=field(p);
        a+=amp*(v.z-.38*abs(v.y));
        amp*=.72;
        if(i>=lod)break;
    }
    float small=field(n*940+float3(sun.w*.005,0,0)).x;
    float local=small*.24+.17*field(n*2310).y+.13*field(n*5321).w+.07*field(n*18000).z;
    float localWeight=1-smoothstep(18000,400000,pole.w);
    float liquid=column(n,40).x;
    float coverage=saturate(precip.w*.65+.55*liquid/(liquid+.83));
    return smoothstep(.32,.98,lerp(a,a*.54+local+.14,localWeight)+coverage*1.04)*saturate(coverage*10);
}
float3 direct(float cosSun) {
    return sim.power*lerp(float3(1,.175,.038),float3(1,.955,.872),smoothstep(-.04,.36,cosSun))*smoothstep(-.085,.06,cosSun);
}
float2 sphere(float3 rd,float height){
    float b=dot(pole.xyz,rd)*(R+pole.w);
    float c=(pole.w-height)*(2*R+pole.w+height);
    float h=b*b-c;
    float d=sqrt(max(h,0));
    return h<0 ? float2(-1,-1) : float2(-b-d,-b+d);
}
float3 normalAt(float3 p){return normalize(pole.xyz*(1+pole.w/R)+p/R);}
float3 water(float3 p,float3 rd,float3 n,float3 base,float3 light,float kind,float directShadow,float cloudShadow){
    float3 pos=p+pole.xyz*pole.w+phase.xyz;
    float dist=length(p);
    bool isOcean=kind<1.5;
    bool isLake=kind>=1.5&&kind<2.5;
    bool isRiver=kind>=2.5;
    float3 wind=windVector(),across=cross(pole.xyz,wind);
    float wavelength=(isOcean?38.:isLake?15.:10.5)*sim.waveScale;
    if(isRiver){
        float angle=(kind-3.5)*6.2831853;
        float3 axis=tangent(n);
        float3 current=axis*cos(angle)+cross(n,axis)*sin(angle);
        pos-=current*(sim.currentSpeed*sun.w);
        wind=current;across=cross(n,wind);
    }
    // Multi-directional cross-swell trochoidal spectrum (no parallel zebra stripes!).
    float pixelWidth=dist*(2*look.w/weather.w);
    float t=sun.w*sim.waveSpeed;
    float3 warp=field(pos*.018+wind*(t*.014)).xyz*4.2+field(pos*.074-across*(t*.022)).yzx*1.25;
    float3 wave=0;
    float crestHeight=0;
    const float unitK=6.2831853/4096;
    // Spread across full 360° with primary swell + cross-swell so waves feel truly 3D.
    static const float angles[10]={0.14,-0.62,1.24,-1.48,0.46,-1.05,1.86,-0.24,0.88,-1.92};
    float amp=.082;
    [unroll]for(int j=0;j<10;j++){
        float a=angles[j]*(isRiver?.55:1.);
        float3 dir=wind*cos(a)+across*sin(a);
        float3 K=unitK*round(dir*(4096/max(.5,wavelength)));
        float k=max(1e-5,length(K));
        float omega=sqrt(sim.gravity*k);
        float phi=dot(K,pos+warp*min(5.5,1.65/k))-omega*t+j*2.399963;
        float filterW=1-smoothstep(.06,.45,pixelWidth/wavelength);
        float s=sin(phi),c=cos(phi);
        // Strong trochoidal crest sharpening creates crisp dark troughs vs bright slopes.
        float steep=(c+.42*(c*c-s*s));
        wave-=K*(steep*filterW*amp/k);
        crestHeight+=max(0,s)*filterW*amp;
        wavelength*=.69;
        amp*=.84;
    }
    // 4-octave advected organic FBM ripple normals across all distances.
    float fbm0=1-smoothstep(.65,12.,pixelWidth);
    float fbm1=1-smoothstep(.14,2.8,pixelWidth);
    float fbm2=1-smoothstep(.035,.65,pixelWidth);
    float fbm3=1-smoothstep(.008,.15,pixelWidth);
    float3 r0=field(pos*.095-wind*(t*.18)+warp*.08).xyz;
    float3 r1=field(pos*.38+across*(t*.31)-wind*(t*.42)).yzx;
    float3 r2=fbm2>0?field(pos*1.55-wind*(t*.52)-across*(t*.27)).zxy:0;
    float3 r3=fbm3>0?field(pos*6.2+across*(t*.48)-wind*(t*.64)).xyz:0;
    wave+=(r0*.075*fbm0+r1*.095*fbm1+r2*.082*fbm2+r3*.065*fbm3);
    // Raindrop ring ripples on nearby water.
    if(precip.x>0 && dist<55){
        float3 u=tangent(n),v=cross(n,u);
        float2 uv=3*float2(dot(pos,u),dot(pos,v));
        float2 delta=frac(uv)-.5;
        float age=frac(hash(floor(uv))+2.6*sun.w);
        float ring=length(delta)-age*.45;
        float impulse=ring*exp(-ring*ring*290)*(1-age);
        wave+=(u*delta.x+v*delta.y)*impulse*(26*precip.x*(1-precip.y)*(1-smoothstep(12,55,dist)));
    }
    // Natural wind gust patches ("cat's paws") on lakes and subtle turbulence on rivers.
    float gustMod=1;
    if(isLake){
        float gust=smoothstep(-.25,.52,field(pos*.016-wind*(t*.015)).z+.42*field(pos*.058).x);
        gustMod=.30+.70*gust;
    }else if(isRiver){
        gustMod=.75+.25*smoothstep(-.25,.55,field(pos*.085).x);
    }
    float waveAmp=sim.waves*(isOcean?1.35:isRiver?.92:.68)*gustMod;
    float3 tangentWave=wave-n*dot(wave,n);
    float3 m=normalize(n+tangentWave*waveAmp);
    if(dot(m,-rd)<.03)m=normalize(m-rd*(.03-dot(m,-rd)));

    // Unpolarized dielectric Fresnel (Air -> Water using sim.ior).
    float ci=saturate(dot(m,-rd)),eta=sim.ior;
    float ct=sqrt(max(0,1-(1-ci*ci)/(eta*eta)));
    float rs=(ci-eta*ct)/(ci+eta*ct),rp=(eta*ci-ct)/(eta*ci+ct);
    float fr=saturate(.5*(rs*rs+rp*rp));
    // Deep water troughs look darker and richer; moderate grazing sky blend prevents milky washout.
    float reflStrength=saturate(fr*sim.reflection*.78);
    float3 r=reflect(rd,m);
    if(dot(r,n)<.01)r=normalize(r+n*(.01-dot(r,n)));

    float sunElev=dot(n,sun.xyz);
    float daylight=smoothstep(-.12,.26,sunElev);
    float dusk=1-smoothstep(-.02,.28,sunElev);
    // Deep, crisp sky reflection dome (rich zenith blue -> clean horizon -> subtle solar glow; no blurry vertical cloud streaks).
    float rElev=saturate(dot(n,r));
    float3 zenithCol=lerp(float3(.018,.062,.165),float3(.032,.118,.285),daylight);
    float3 horizonCol=lerp(float3(.21,.31,.46),float3(.88,.42,.18),saturate(dusk*sim.sunset));
    float3 skyCol=lerp(horizonCol,zenithCol,pow(rElev,.45))*sim.sky;
    float rSun=saturate(dot(r,sun.xyz));
    skyCol+=light*lerp(float3(1,.62,.30),float3(1,.92,.82),1-dusk)*(pow(rSun,14)*.24+pow(rSun,90)*.62)*cloudShadow;
    // Soft subtle overcast tint when cloud cover is high (uniform & natural, no big blotchy stripes).
    float overcast=saturate((sim.clouds-.35)*1.1);
    float3 overcastCol=lerp(float3(.32,.37,.44),float3(.68,.46,.32),saturate(dusk*sim.sunset*.75))*lerp(.35,.82,daylight);
    skyCol=lerp(skyCol,overcastCol,overcast*.38*(1-rElev*.5));
    skyCol*=lerp(.09,1.,daylight);

    // Screen-Space Reflections with 4-step binary refinement for crisp trees, cliffs & mountains.
    float ssrMask=0;
    if(dist<26000 && dot(r,n)>.003){
        float stepT=max(.35,dist*.018);
        float prevT=0;
        [loop] for(int k=0;k<36;k++){
            float4 clip=project(p+r*stepT);
            float2 uv=clip.xy/clip.w*float2(.5,-.5)+.5;
            if(any(uv<=0)||any(uv>=1)||clip.w<0)break;
            int2 cell=int2(uv*weather.zw);
            float gap=clip.w-depth(cell);
            if(gap>0 && gap<stepT*.45){
                float loT=prevT,hiT=stepT;
                [unroll]for(int b=0;b<4;b++){
                    float midT=.5*(loT+hiT);
                    float4 cMid=project(p+r*midT);
                    float2 uvMid=cMid.xy/cMid.w*float2(.5,-.5)+.5;
                    if(all(uvMid>0)&&all(uvMid<1)&&cMid.w>0 && cMid.w>depth(int2(uvMid*weather.zw)))hiT=midT;
                    else loT=midT;
                }
                float4 cHit=project(p+r*hiT);
                float2 uvHit=cHit.xy/cHit.w*float2(.5,-.5)+.5;
                if(all(uvHit>0)&&all(uvHit<1)){
                    int2 hitCell=int2(uvHit*weather.zw);
                    float4 sampleMat=surface.Load(int3(hitCell,0));
                    if(sampleMat.w<.5){
                        float edge=saturate(14*min(min(uvHit.x,1-uvHit.x),min(uvHit.y,1-uvHit.y)))*.88*exp(-.00012*hiT);
                        float shade=sampleMat.w<0?saturate(-1-sampleMat.w):.55;
                        float3 reflCol=sampleMat.rgb*(.20*sim.sky+1.12*shade*directShadow)*daylight;
                        skyCol=lerp(skyCol,reflCol,edge);
                        ssrMask=edge;
                    }
                }
                break;
            }
            prevT=stepT;
            stepT*=1.22;
        }
    }

    // Crisp dual-lobe GGX sun specular (sparkling highlights on wave crests + warm sunset ribbon).
    float3 hVec=normalize(sun.xyz-rd);
    float nh=saturate(dot(m,hVec)),nl=saturate(dot(m,sun.xyz));
    float distRough=smoothstep(30,5500,dist);
    float a1=lerp(.022,.095,distRough),a2=lerp(.10,.24,distRough);
    float d1=(a1*a1)/(3.141593*pow(nh*nh*(a1*a1-1)+1,2));
    float d2=(a2*a2)/(3.141593*pow(nh*nh*(a2*a2-1)+1,2));
    float spec=(d1*.26+d2*.075)*(fr*3.4+.15)*saturate(nl*3.8)*(1-ssrMask*.92)*directShadow;

    // Translucent emerald-turquoise subsurface scattering in backlit & steep wave crests.
    float backLit=pow(saturate(dot(rd,sun.xyz)),3.2)*saturate(1-rElev*.75);
    float crestScatter=saturate(crestHeight*9.5*sim.waves+.32*saturate(1-dot(n,m)*1.05));
    float3 sssColor=isOcean?float3(.012,.22,.195):float3(.022,.145,.115);
    float3 sss=sssColor*light*directShadow*(backLit*.68+.18*saturate(sunElev))*crestScatter*(1-reflStrength);

    // Subtle wind-driven ocean whitecaps on steep breaking crests.
    float whitecap=0;
    if(isOcean && sim.foam>0 && sim.wind>9){
        float windFactor=saturate((sim.wind-9)/34.);
        float steepness=length(tangentWave)*waveAmp;
        float capNoise=field(pos*1.15-wind*(t*.38)).x*.55+field(pos*3.8+across*(t*.31)).y*.45;
        whitecap=smoothstep(.34,.68,steepness*1.35+crestHeight*3.4+capNoise*.26)*windFactor*sim.foam*(1-smoothstep(350,2800,dist));
    }

    // High-contrast liquid composition: rich deep troughs + glowing SSS crests + crisp reflections + GGX sparkle.
    float slopeShade=.25+.95*saturate(dot(m,sun.xyz));
    float3 diffuseLight=(.16*sim.sky*cloudShadow+1.05*slopeShade*directShadow)*daylight;
    float3 body=base*diffuseLight*(1-reflStrength)+sss;
    float3 reflected=skyCol*reflStrength;
    float3 col=body+reflected+spec*light*sim.glint;
    if(whitecap>.002){
        float3 foamCol=float3(.82,.88,.91)*(.24*sim.sky+1.04*saturate(sunElev)*directShadow)*daylight;
        col=lerp(col,foamCol,saturate(whitecap*.62));
    }
    return col;
}
float3 atmosphere(float3 rd,float endT,float3 color,float jitter){
    float2 span=sphere(rd,95000);
    float t0=max(0,span.x),t1=min(endT,span.y);
    t1=max(t0,t1);
    float mu=dot(rd,sun.xyz);
    float3 beta=sim.rayleigh*float3(5.8,13.55,33.1)*1e-6;
    float3 transmit=1,scatter=0;
    float rayPhase=.05968*(1+mu*mu);
    float miePhase=.023/max(.018,pow(abs(1.64-1.6*mu),1.5));
    // Integrate along the finite ray. Squared spacing resolves the dense lower layers.
    const int steps=12;
    [unroll]for(int i=0;i<steps;i++){
        float f=(i+.5)/steps;
        float t=lerp(t0,t1,pole.w<18000?f*f:1-(1-f)*(1-f));
        float ds=(t1-t0)*(pole.w<18000?2*f:2-2*f)/steps;
        float3 x=(R+pole.w)*pole.xyz+t*rd;
        float h=max(0,length(x)-R);
        float s=dot(normalize(x),sun.xyz);
        float2 rho=exp(-h/float2(8100,1650));
        float3 br=beta*rho.x,bm=sim.mie*9e-6*rho.y;
        float3 solar=exp(-(beta*(8100*rho.x)+.01485*sim.mie*rho.y)/max(.045,s+.075));
        solar*=smoothstep(-.09,.025,s+sqrt(h*(2/R)));
        float3 extinction=(br+bm)*ds;
        scatter+=transmit*exp(-extinction*.5)*(br*rayPhase+bm*miePhase)*solar*ds;
        transmit*=exp(-extinction);
    }
    float dusk=(1-smoothstep(-.04,.205,dot(pole.xyz,sun.xyz)))*(1-smoothstep(8000,160000,pole.w));
    scatter*=lerp(float3(1,1,1),float3(1,.32,.195),saturate(dusk*sim.sunset));
    float fogDepth=sim.fog*min(t1-t0,40000)*.000062*exp(-max(0,pole.w+dot(pole.xyz,rd)*min(t1,20000)*.5)/sim.haze);
    fogDepth*=1-smoothstep(12000,55000,pole.w);
    float elevation=dot(pole.xyz,sun.xyz);
    float3 mist=float3(.36,.49,.71)*.55*smoothstep(-.13,.37,elevation)*sim.sky+
        direct(elevation)*(.14+.8*pow(saturate(mu),10));
    color=lerp(color,mist,1-exp(-fogDepth));
    return color*transmit+scatter*sim.power*lerp(8.,4.7,smoothstep(8000,180000,pole.w));
}
#include "clouds.hlsli"
float3 aerial(float3 rd,float distance,float jitter,float3 color){
    if(phase.w>260 || pole.w>6400)return color;
    float t=min(185.,distance);
    float sunCos=dot(sun.xyz,pole.xyz);
    float above=dot(rd,pole.xyz);
    float scatter=0;
    float strength=sim.groundMist*(1-smoothstep(35,260,phase.w))*lerp(.27,1,smoothstep(0,320,pole.w));
    if(sim.shadows>0 && sim.shafts>0 && sunCos>0){
        // Project the ray once. Eight stratified samples integrate short
        // paths and longer rays keep the original sampling density.
        float3 origin=sunProject(0).xyz;
        float3 slope=sunProject(rd*t).xyz-origin;
        float refine=smoothstep(22,46,t);
        // Interleave a second series without moving the first eight taps
        // when a surface crosses the near sampling boundary.
        int count=refine>0?16:8;
        [loop] for(int i=0;i<count;i++){
            float u=((i&7)+frac(jitter+(i>=8?.5:0)))*.125;
            float s=t*u;
            float3 pos=origin+slope*u;
            int2 uv=int2((pos.xy*float2(.5,-.5)+.5)*1024);
            float d=sunDepth.Load(int3(uv,0));
            float weight=i>=8?.5*refine:1-.5*refine;
            scatter+=step(d,pos.z)*exp(-s*max(.001,above*.085))*weight*.125;
        }
    }
    float toward=saturate(dot(rd,sun.xyz));
    float3 haze=direct(sunCos)*float3(1,.82,.59)*sim.shafts*scatter*(.13+.59*pow(toward,7)+.61*pow(toward,26));
    haze+=float3(.098,.126,.165)*sim.sky*smoothstep(-.12,.24,sunCos);
    // Integrate an exponential layer along the view ray, including grazing angles.
    float q=clamp(above*t/34,-1.7,8);
    float path=t*(abs(q)<.001?1-.5*q:(1-exp(-q))/q);
    // Separate shaded trunks from successive sunlit layers in the mist.
    float nearForest=(1-smoothstep(15,100,phase.w))*smoothstep(3,27,t);
    return lerp(color,haze,1-exp(-strength*path*(.0038+.0016*nearForest)));
}
float3 film(float3 x){return saturate(x*(2.51*x+.03)/(x*(2.43*x+.59)+.14));}
// GGX microfacets with Schlick-Smith masking. Includes the cosine term.
float rockGlint(float3 m,float3 v,float nl){
    float3 h=normalize(v+sun.xyz);
    float nv=max(.001,dot(m,v)),nh=saturate(dot(m,h));
    float r=max(.16,sim.roughness*(1-.57*max(sim.wetness,precip.z)));
    float a2=r*r*r*r,denom=nh*nh*(a2-1)+1;
    float D=a2/(3.141593*denom*denom);
    float k=(r+1)*(r+1)*.125;
    float F=.04+.96*pow(1-saturate(dot(v,h)),5);
    return min(.48,D*F*nl/(4*lerp(nv,1,k)*lerp(nl,1,k)));
}
float4 composePS(float4 frag:SV_Position):SV_TARGET{
    int2 px=int2(frag.xy);
    float3 v=ray(frag.xy),rd=normalize(v);
    float z=depth(px),endT=1e10;
    float jitter=frac(hash(frag.xy)+.625*sampleOffset.z);
    float3 color=0;
    if(z<2e8){
        float3 p=v*z;
        endT=length(p);
        float3 n=normalAt(p);
        float4 mat=surface.Load(int3(px,0));
        if(diagnostic.x>2.5)return float4(mat.rgb,1);
        float s=dot(sun.xyz,n);
        float3 light=direct(s);
        float cover=groundCover(p,n,s);
        float shadow=1-cover*sim.cloudShade;
        if(mat.w>.5){
            float directShadow=shadow;
            if(endT<2800 && s>-.02 && sim.shadows>0){
                directShadow*=lerp(1,sunlightAt(p,n),sim.shadows);
            }
            color=water(p,rd,n,mat.rgb,light,mat.w,directShadow,shadow);
        }
        else {
            float3 dx=derivative(px,int2(1,0),p);
            float3 dy=derivative(px,int2(0,1),p);
            float3 m=normalize(cross(dy,dx));
            if(dot(m,rd)>0)m=-m;
            float visibility=1;
            float3 indirect=0;
            if(endT<160000){
                indirect=bounce(px,p,m,jitter,visibility);
                if(s>-.02){
                    float occlusion=sunlightAt(p,n);
                    [branch]if(phase.w<12 && sim.leafShadow>0 && sim.shadows>0 && endT<24 && occlusion>.001)
                        occlusion=min(occlusion,localShade(p,dot(m,sun.xyz)>0?m:-m));
                    float farShadow=max(smoothstep(162,218,endT),smoothstep(66,104,phase.w));
                    [branch]if(farShadow>0)occlusion=lerp(occlusion,min(occlusion,traceSun(p,m,jitter)),farShadow);
                    shadow*=lerp(1,occlusion,sim.shadows);
                }
            }
            float sky=smoothstep(-.18,.37,s);
            // Integrate an upper sky and a warm ground hemisphere. A
            // vertical trunk receives both, a leaf sees some through its back.
            float skyward=saturate(.5+.5*dot(n,m));
            float3 skylight=float3(.147,.189,.274)*sim.sky*sky;
            float3 earthLight=float3(.084,.073,.052)*sim.bounce*light*saturate(s*2.7);
            float3 ambient=lerp(earthLight,skylight,.25+.75*skyward);
            ambient=lerp(ambient,skylight*.92,smoothstep(65,150,endT));
            // Block cool skylight below the canopy, retaining a softer
            // green bounce from the leaves above. Direct light uses PCF.
            [branch]if(phase.w<64&&endT<61&&(mat.w<=.125||mat.w>=.25)){
                float3 east=normalize(cross(pole.xyz,float3(0,1,0)));
                float2 st=float2(dot(p,east),dot(p,cross(east,pole.xyz)))/128+.5;
                float cover=contacts.SampleLevel(wrapLinear,st,0).g;
                cover*=1-smoothstep(37,61,endT);
                cover*=1-smoothstep(43,64,phase.w);
                float blocked=saturate(cover*sim.occlusion);
                ambient*=1-float3(.54,.44,.60)*blocked;
                // Diffuse green throughfall and reflected soil warm the
                // shaded side of bark without lifting direct highlights.
                float3 leafFill=light*float3(.043,.060,.029)*phenology.x;
                ambient+=sim.bounce*blocked*(leafFill*(.55+.45*skyward)+earthLight*.37);
                ambient+=sim.bounce*(1-shadow)*earthLight*.31*(1-smoothstep(35,61,endT));
            }
            float diffuse=dot(m,sun.xyz);
            float sheen=0;
            if(mat.w<0)diffuse=lerp(-1-mat.w,diffuse,.13*smoothstep(20,120,endT));
            else if(mat.w>.25){
                float packed=round((mat.w-.25)*4096)-1;
                float incident=fmod(packed,64)*(2./63)-1;
                sheen=floor(packed/64)*(.056/14)*sim.waxLayer;
                float rim=pow(saturate(dot(rd,sun.xyz)),4);
                float forward=sim.transmission*saturate(-incident)*(.49+.76*rim);
                float front=saturate(incident*.91+.095);
                // Chlorophyll transmits more green and yellow than blue.
                float3 thin=float3(1.17,1.08,.56);
                color=mat.rgb*((ambient*1.35*sim.floorLight+indirect*light*sim.bounce)*saturate(1-(1-visibility)*sim.occlusion)
                          +1.34*light*(front+forward*thin)*shadow);
                color+=light*shadow*sheen;
            }else if(mat.w>.125&&mat.w<.25){
                float code=round((mat.w-.125)*8192)-1;
                float exposure=fmod(code,32)/31.;
                float opening=floor(code/32)/30.;
                float forward=saturate(dot(rd,sun.xyz));
                float glow=forward*forward*forward*forward;
                float thin=sim.needleLight*(.063+glow*(.59+.83*glow))*(.12+.78*exposure);
                float3 transmission=float3(1.31,1.11,.48)*thin;
                float front=.05+.93*exposure+.036*abs(diffuse);
                float shelter=saturate((1-opening)*sim.occlusion);
                // Diffuse sky through gaps and chlorophyll-filtered bounce
                // inside the crown, independent of the direct shadow term.
                ambient=lerp(ambient,skylight,.44+.41*opening);
                ambient*=sim.floorLight*(1.71-shelter*1.12);
                ambient+=sim.bounce*light*float3(.042,.068,.024)*shelter*phenology.x;
                color=mat.rgb*((ambient+indirect*light*sim.bounce)*saturate(1-(1-visibility)*sim.occlusion)
                              +1.34*light*(front+transmission)*shadow);
                float gloss=exposure*opening;
                color+=sim.waxLayer*light*shadow*gloss*gloss*(.003+.022*glow);
            }else if(mat.w==.25)diffuse=.24+.50*abs(diffuse)+.63*sim.needleLight*pow(saturate(dot(rd,sun.xyz)),4);
            if(mat.w<=.125||mat.w==.25){
                if(mat.w>0)ambient*=1.5*sim.floorLight;
                else if(endT<100 && phase.w<80)ambient*=sim.floorLight;
                color=mat.rgb*((ambient+indirect*light*sim.bounce)*saturate(1-(1-visibility)*sim.occlusion)+1.34*light*saturate(diffuse)*shadow);
            }
            if(mat.w<0 && endT<24000 && diffuse>0){
                float spec=rockGlint(m,-rd,saturate(diffuse));
                color+=spec*light*shadow*(1-smoothstep(8000,24000,endT));
            }
        }
    }else{
        float d=length(rd-sun.xyz);
        color=float3(1,.76,.52)*(85*(1-smoothstep(.004,.006,d/sim.sunSize))+.0005/(d*d+.0001));
        float3 starDir=normalize(ray(frag.xy-sampleOffset.xy));
        float2 chart=starDir.xy/max(.01,abs(starDir.z));
        float star=hash(floor(chart*1130)+131072);
        color+=smoothstep(.9993,1,star)*.18*sim.stars*max(smoothstep(8000,96000,pole.w),.076*(1-smoothstep(-.24,-.05,dot(sun.xyz,pole.xyz))));
    }
    float physicalEnd=endT;
    color=skyLayers(rd,endT,color,jitter,frag.xy);
    if(endT>0)color=atmosphere(rd,endT,color,jitter);
    color=aerial(rd,physicalEnd,jitter,color);
    if(precip.x>0){
        float ext=precip.x*lerp(.00095,.004,precip.y);
        float daylight=smoothstep(-.16,.41,dot(pole.xyz,sun.xyz));
        float3 mist=float3(.28,.337,.402)*daylight*sim.sky;
        color=lerp(mist,color,exp(-ext*min(physicalEnd,1450)));
    }
    float night=sim.nightFill*(1-smoothstep(-.19,.015,dot(sun.xyz,pole.xyz)))*(1-smoothstep(16000,125000,pole.w));
    if(night>.001){
        float3 blue=float3(.09,.18,.39);
        float3 nightSky=blue*(.061+.11*pow(1-saturate(dot(rd,pole.xyz)),4));
        if(z<2e8){
            float3 albedo=surface.Load(int3(px,0)).rgb;
            float nocturnal=.38+.62*saturate(dot(normalize(cross(ddy(v*z),ddx(v*z))),normalize(pole.xyz+.7*side.xyz)));
            float3 litNight=(albedo+.011)*blue*.54*nocturnal;
            color+=night*lerp(litNight,nightSky,1-exp(-physicalEnd*.00048));
        }else color+=night*nightSky;
    }
    color*=1+.59*(1-smoothstep(15,100,phase.w))*smoothstep(80,400,pole.w);
    color*=float3(1+sim.warmth*.27,1,1-sim.warmth*.28);
    color=lerp(dot(color,float3(.2126,.7152,.0722)),color,sim.saturation);
    float3 result=pow(film(max(0,color)*weather.y),1/2.2);
    result=saturate((result-.36)*sim.contrast+.36);
    // Optional scientific views. Inspect the drainage cells even under
    // a closed canopy by projecting the visible surface onto the catchment.
    if(diagnostic.x>.5 && diagnostic.x<2.5 && basinFace.w>0 && z<2e8){
        float2 at=basinCoord(v*z+pole.xyz*pole.w);
        float4 hydro=runoff(at);
        float3 tint;
        if(diagnostic.x<1.5){
            tint=lerp(float3(.82,.59,.28),float3(.08,.38,.28),saturate(hydro.y*1.6));
            tint=lerp(tint,float3(.26,.87,1),smoothstep(.34,.8,hydro.z));
        }else{
            float3 signTint=hydro.x<0?float3(.99,.33,.13):float3(.1,.79,.87);
            tint=lerp(float3(.28,.29,.32),signTint,1-exp(-abs(hydro.x)*1.6));
        }
        float weight=1-smoothstep(103,120,max(abs(at.x),abs(at.y)));
        float shade=saturate(.31+dot(result,float3(.28,1.02,.1)));
        result=lerp(result,tint*shade,weight*.92);
    }
    return float4(result,1);
}
Texture2D<float4> image : register(t6);
float3 readColor(int2 p){
    return image.Load(int3(clamp(p,0,int2(weather.zw)-1),0)).rgb;
}
float luma(float3 c){return dot(c,float3(.21,.72,.07));}
struct Resolved { float4 display:SV_TARGET0;float4 temporal:SV_TARGET1; };
Resolved resolvePS(float4 frag:SV_Position) {
    float2 coord=frag.xy*weather.zw/outputSize.xy;
    int2 px=int2(coord);
    float3 result=readColor(px);
    if(outputSize.x>weather.z){
        result=image.SampleLevel(wrapLinear,clamp(coord,.5,weather.zw-.5)/outputSize.xy,0).rgb;
    }
    float3 l=readColor(px+int2(-1,0)),r=readColor(px+int2(1,0));
    float3 u=readColor(px+int2(0,-1)),d=readColor(px+int2(0,1));
    float4 values=float4(luma(l),luma(r),luma(u),luma(d));
    float2 gradient=abs(values.xz-values.yw);
    float range=max(max(values.x,values.y),max(values.z,values.w))-min(min(values.x,values.y),min(values.z,values.w));
    float3 along=lerp((l+r)*.5,(u+d)*.5,gradient.x/(.001+gradient.x+gradient.y));
    result=lerp(result,along,.47*smoothstep(.04,.24,range));
    // Reproject from this pixel's unjittered center into the preceding camera.
    // Log depth keeps precision from the forest floor out to orbit.
    float z=depth(px);
    bool sky=z>2e8;
    float3 direction=ray(coord-sampleOffset.xy);
    float3 p=direction*(sky?1e9:z)+eyeDelta.xyz;
    float prevZ=dot(p,prevLook.xyz);
    float2 tc=float2(dot(p,prevSide.xyz)/prevSide.w,-dot(p,prevTop.xyz))/(prevZ*prevLook.w)*.5+.5;
    float3 lo=min(result,min(min(l,r),min(u,d)));
    float3 hi=max(result,max(max(l,r),max(u,d)));
    float3 local=(l+r+u+d)*.25;
    float3 mean=local* .55+result*.45;
    
    if(sky&&pole.w<85000 && range<.19){
        float3 diagonals=readColor(px+int2(-1,-1))+readColor(px+int2(1,-1))
                        +readColor(px+int2(-1,1))+readColor(px+int2(1,1));
        result=(result*4+local*8+diagonals)/16.;
    }
    if(eyeDelta.w>0 && prevZ>0 && all(tc>0) && all(tc<1)){
        float4 old=lastFrame.SampleLevel(wrapLinear,clamp(tc,.5/weather.zw,1-.5/weather.zw),0);
        float dz=abs(old.a-(sky?32.:log2(prevZ)));
        float speed=length(tc*outputSize.xy-frag.xy);
        float depthWeight=1-smoothstep(.04,.23,dz);
        float delta=abs(luma(old.rgb)-luma(mean));
        float3 spread=(hi-lo)*.12+(sky?.035:.012);
        float3 history=clamp(old.rgb,lo-spread,hi+spread);
        float trust=(1-smoothstep(.055,.46,delta))*(.93-.21*saturate(speed*.035));
        trust*=lerp(sky?0:lerp(.19,.035,season.w),1,depthWeight);
        // Silhouette pixels alternate depth layers across the subpixel sequence.
        // On a stationary camera, integrate those coverage changes as well.
        float still=(1-smoothstep(.01,.21,speed))*(1-saturate(length(eyeDelta.xyz)*6));
        still*=1-smoothstep(.041,.15,abs(sampleOffset.w));
        // A stationary camera does not imply static foliage. At time-lapse
        // rates use clipped history and shorten the blend for nearby growth.
        float growthMotion=sky?0:saturate(diagnostic.y*outputSize.y*sim.growthRate/max(12,z));
        still*=1-saturate(9*growthMotion);
        trust*=1-.62*growthMotion;
        float accumulation=min(eyeDelta.w/(eyeDelta.w+1),lerp(.94,.70,saturate(delta*2)*saturate(abs(sampleOffset.w)*20)));
        result=lerp(lerp(result,history,trust),lerp(result,old.rgb,accumulation),still);
    }
    Resolved o;
    o.temporal=float4(result,sky?32.:log2(z));
    result+=.14*clamp(result-local,-.1,.1);
    float3 bloom=0;
    [unroll]for(int k=0;k<12;k++){
        float angle=k*2.39996;
        int2 off=int2(float2(cos(angle),sin(angle))*(2+k*1.1));
        bloom+=max(0,readColor(px+off)-.78);
    }
    result+=bloom*.031*sim.bloom;
    float2 uv=frag.xy/outputSize.xy-.5;
    result*=1-sim.vignette*dot(uv,uv);
    o.display=float4(result,1);
    return o;
}

// Rectangles are scissored in display pixels after weather and TAA.
// Moving a window changes only its four root constants and scissor.
ByteAddressBuffer toolSurface:register(t21);
float4 panelPS(float4 frag:SV_Position):SV_TARGET{
    int2 q=int2(frag.xy)-int2(pole.xy);
    float3 rgb;
    [branch]if(pole.w==0)rgb=hud.Load(int3(q,0)).rgb;
    else{
        // Helper lanes at odd scissor edges must stay inside the raw buffer.
        q=clamp(q,0,int2(pole.zw)-1);
        uint bgr=toolSurface.Load(4*(uint(q.y)*uint(pole.z)+uint(q.x)));
        rgb=float3((bgr>>16)&255,(bgr>>8)&255,bgr&255)/255.;
    }
    return float4(rgb,all(abs(rgb-float3(13,22,32)/255.)<.001)?.97:1);
}

// Instanced local precipitation, depth tested against the resolved scene.
// The origin wraps at a multiple of the weather box. No dynamic vertex buffer.
uint shuffleBits(uint v){
    v^=v>>16;v*=0x7feb352du;v^=v>>15;v*=0x846ca68bu;return v^(v>>16);
}
struct Drop {
    float4 pos:SV_Position;
    float2 uv:TEXCOORD;
    nointerpolation float2 optics:TEXCOORD1;
};
Drop rainVS(uint id:SV_VertexID,uint instance:SV_InstanceID){
    Drop o=(Drop)0;
    uint seed=shuffleBits(instance+457);
    float4 random=float4(seed,shuffleBits(seed+9),shuffleBits(seed+17),shuffleBits(seed+62))*2.3283064e-10;
    bool flake=(seed&65535)<precip.y*65536;
    float3 wind=windVector();
    float3 velocity=wind*min(6.,sim.wind*(flake?.11:.26))-pole.xyz*(flake?.83+random.w:5.7+3.1*random.w);
    float3 pos=random.xyz*32+velocity*sun.w-phase.xyz-pole.xyz*pole.w;
    if(flake)pos+=cross(pole.xyz,wind)*(.28*sin(sun.w*1.65+random.x*67));
    pos=32*(frac(pos/32)-.5);
    float z=dot(pos,look.xyz);
    if(z<.55||z>16){o.pos.w=1;return o;}
    float2 xy=float2(dot(pos,side.xyz),dot(pos,top.xyz))/z;
    float2 ndc=xy/(look.w*float2(side.w,1));
    if(any(abs(ndc)>1.14)){o.pos.w=1;return o;}
    float2 travel=float2(dot(velocity,side.xyz),dot(velocity,top.xyz))-xy*dot(velocity,look.xyz);
    float pixels=outputSize.y/(2*z*look.w);
    float radius=flake?clamp(pixels*(.005+.009*random.w),.78,5):clamp(pixels*.0018,.61,1.3);
    float span=flake?radius:clamp(length(travel)*pixels*.006,2,30);
    float2 dir=travel/max(.01,length(travel));
    float2 uv=quadUV(id)*2-1;
    float2 shift=dir*(uv.y*span)+float2(-dir.y,dir.x)*(uv.x*radius);
    o.pos=float4((ndc+2*shift/outputSize.xy)*z,top.w,z);
    o.uv=uv;
    o.optics=float2((1-smoothstep(11,16,z))*smoothstep(.55,1.75,z)*(.6+.4*random.w),flake?1:0);
    return o;
}
float4 rainPS(Drop i):SV_TARGET{
    int2 pixel=int2(i.pos.xy*weather.zw/outputSize.xy);
    clip(depth(pixel)-rcp(i.pos.w));

    float a=saturate(1-dot(i.uv,i.uv));
    float light=smoothstep(-.16,.41,dot(pole.xyz,sun.xyz));
    float3 color=lerp(float3(.65,.75,.83),float3(.97,.987,1),i.optics.y)*(.18+.82*sqrt(light));
    return float4(color,a*i.optics.x*lerp(.30,.92,i.optics.y));
}
