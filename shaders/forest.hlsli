#include "growth.hlsli"
Texture2D<float4> boughs:register(t10);
struct Strip {float4 start,end,axis;};
StructuredBuffer<Strip> specimens:register(t16);
float4 atlasLevel(float2 uv,uint tile,float mip){
    float extent=512*exp2(-mip);
    float2 p=float2(tile%4,tile/4)*extent+clamp(uv*extent,.5,extent-.5);
    p.y+=2048-4*extent;
    return boughs.SampleLevel(wrapLinear,p/2048,0);
}
float4 spray(float2 uv,float seed,float dist,float type){
    uint tile=uint(seed*1.999)+(type==2||type==4?2:0)+(type>=3?4:0);
    float scale=2*look.w*900/weather.w;
    float mip=clamp(log2(max(1,dist*scale*(type>=3?.033:.16))),0,5);
    float4 a=atlasLevel(uv,tile,floor(mip));
    [branch]if(mip==0||mip==5)return a;
    return lerp(a,atlasLevel(uv,tile,min(5,floor(mip)+1)),frac(mip));
}
// Near and distant crowns use complementary samples in the overlap.
// Offset by one of eight stratified phases for the temporal resolve.
// Keep the shadow map static so a stationary sun does not flicker.
void crownCoverage(Vertex i,float shift){
    if(i.data.y!=-3 && (i.river.z<0||i.river.z>1)){
        float mask=frac(shift+52.982*frac(dot(floor(i.pos.xy),float2(.06711056,.00583715))));
        clip(i.river.z<0?mask+i.river.z:i.river.z-1-mask);
    }
}
float4 leafMask(Vertex i){
    float dist=length(i.rel);
    float2 pos=i.canopy;
    if(i.data.y<3){
        float skew=sin(pos.x*8+i.normal.z*17)*.09;
        pos.y+=skew*pos.x;
    }
    float4 b=spray(pos,frac(i.normal.z+i.data.y*.41),dist,i.data.y);
    float wood=b.z;
    if(i.data.y<3){
        float edge=abs(pos.y*2-1);
        float mask=1-smoothstep(.57,1,edge+max(0,pos.x-.67)*.79);
        b.x*=mask;wood*=mask;
    }
    float threshold=lerp(.60,.17,saturate(sim.foliage+.14*smoothstep(12,85,dist)));
    float leaf=b.x;
    if(i.data.y==2||i.data.y==4){
        float retained=saturate(phenology.x+.29*(i.normal.x-.5)*4*phenology.x*(1-phenology.x));
        leaf*=smoothstep(-.075,.075,retained-b.w/max(.01,b.x));
    }
    clip(max(leaf-threshold,wood-.185));
    return float4(b.y/max(.03,b.x),wood>leaf*.86&&leaf<threshold+.07,leaf,1);
}
// The same procedural tree is evaluated for the camera and sun passes.
float3 windVector(){
    float3 E=normalize(cross(pole.xyz,abs(pole.y)>.9999999?float3(1,0,0):float3(0,1,0)));
    float a=radians(sim.bearing);
    return E*sin(a)+cross(E,pole.xyz)*cos(a);
}
float2 quadUV(uint vertex){
    uint i=vertex%6;
    return float2(i==1||i==4||i==5,i==2||i==3||i==5);
}
// The C++ index grid addresses seven cross sections, three vertices per
// section. Station zero is the petiole. All angles are seed-stable.
float3 bladePoint(Strip s,uint raw,float seed,float scale,bool pine,out float2 uv,out float type,out float3 normal){
    uint leaf=raw/21, blade=leaf%16, station=(raw%21)/3;
    float r=frac(seed*.173+leaf*.618034);
    float t=(blade+r)/16;
    float3 shoot=s.end.xyz-s.start.xyz;
    float3 stem=normalize(shoot);
    float3 width=normalize(cross(stem,float3(0,0,1)));
    float3 over=cross(width,stem);
    float x=station==0?0:station==1?.094:station==2?.236:station==3?.429:station==4?.64:station==5?.845:1;
    float side=float(raw%3)-1;
    uv=float2(x,.5+.5*side);
    normal=over;
    if(blade==0){
        type=-6;
        return s.start.xyz+shoot*x+(side*scale*(.038-.028*x))*width;
    }
    float alternate=blade%2?1:-1;
    float roll=(r-.55)*2.87+(pine?blade*2.39996:0);
    float3 dir=normalize(stem*(.13+.84*t)+alternate*(width*cos(roll)+over*sin(roll)));
    float3 across=normalize(cross(dir,over));
    float3 face=cross(across,dir);
    float span=scale*(.56+.61*frac(r*13.7))*sim.bladeLength*sim.leafSize;
    float retain=pine?1:saturate((phenology.x-r)*14+.5);
    float3 p=s.start.xyz+shoot*t;
    float phase=seed+blade*2.13+sun.w*(2.3+.9*r);
    float breeze=sim.sway*min(1.7,sim.wind/13)*sin(phase);
    float twist=sim.leafTwist*((frac(r*9.31)-.5)*1.23+.19*breeze);
    float angle=twist*x;
    float3 lateral=across*cos(angle)+face*sin(angle);
    float3 up=face*cos(angle)-across*sin(angle);
    // Camber, asymmetry and gravity vary along the midrib. Derivatives
    // of the bent centreline keep the lighting continuous over each join.
    float arch=sim.leafBend*(.16+.33*r);
    float drop=sim.leafBend*(.09+.32*frac(11*r));
    float bend=arch*x*(1-x)+.068*breeze*x*x;
    float3 rib=dir*x+face*bend-float3(0,0,drop*x*x);
    float3 slope=dir+face*(arch*(1-2*x)+.136*breeze*x)-float3(0,0,2*drop*x);
    float u=saturate((x-.09)*1.099);
    float shape=sqrt(saturate(4*u*(1-u)))*(1.26-.59*u);
    float breadth=(.211+.138*r)*shape*(1+side*.12*sin(7*x+seed));
    breadth=station==0?.014:station==1?.028:station==6?.002:breadth;
    if(pine)breadth=.034*(1-.96*x);
    float cup=(.16+.38*frac(19*r))*sim.leafBend;
    float ripple=.049*sin(24*x+seed+side);
    float3 offset=(side*lateral+abs(side)*(cup+ripple)*up)*breadth;
    normal=normalize(cross(lateral+up*(side*cup*1.35),slope+side*breadth*twist*up));
    type=pine?-8:-7;
    return p+span*retain*(rib+offset);
}
// Fifteen pairs of pinnae follow the curved rachis. The two remaining
// strips span its lower and upper halves. All coordinates are plant-local.
float fernFade(float distance){
    float limit=min(8,sim.macroRange);
    return 1-smoothstep(.78-sim.lodBlend,1,distance/limit);
}
float3 fernPoint(uint raw,float seed,float3 U,float3 V,float fade,out float3 normal,out float2 uv,out float type){
    uint frond=raw/672, blade=(raw/21)%32;
    float x=((raw%21)/3)/6., side=float(raw%3)-1;
    float a=seed+frond*2.399963;
    float r=frac(a*17.178+blade*.618034);
    float3 dir=U*cos(a)+V*sin(a), across=cross(dir,pole.xyz);
    float f=.52+.57*frac(seed+a*1.71);
    float flutter=.09*sim.sway*min(2,sim.wind/12)*sin(sun.w*1.76+a);
    float3 wind=windVector()*flutter;
    bool stem=blade<2;
    float t=stem?(blade+x)*.5:.103+.858*((blade-2)*.5+.2*r)/15;
    float3 axis=dir*(.12+1.25*t*t)*f+pole.xyz*(-.25+f*(2.5*t-1.74*t*t))+wind*t*t;
    float3 forward=normalize(dir*(2.5*t*f)+pole.xyz*(f*(2.5-3.48*t))+wind*2*t);
    float3 up=normalize(cross(across,forward));
    if(dot(up,pole.xyz)<0)up=-up;
    normal=up;
    uv=float2(x,.5+.5*side);
    type=-9;
    if(stem){
        type=-10;
        uv.x=t;
        return axis+across*(.0075-.005*t)*side*fade;
    }
    float signX=(blade%2)?1:-1;
    float length=.147*sqrt(saturate(4*t*(1-t)))*(.82+.34*r)*fade;
    float lift=(.18+.26*r)*sim.leafBend;
    float3 travel=across*signX+forward*(.37+.65*t);
    float3 rib=travel*x+up*(lift*x*(1-x)-.12*x*x);
    float3 breadth=normalize(cross(up,travel));
    float profile=(.026+.16*sqrt(saturate(4*x*(1-x))))*(1-.45*x);
    float twist=sim.leafTwist*(r-.5)*.54*x;
    normal=normalize(up-breadth*(twist+.42*side)-normalize(travel)*(lift*(1-2*x)-.24*x));
    return axis+length*(rib+profile*(breadth*side+up*(side*twist+.32*abs(side))));
}
float frondMask(Vertex i){
    float x=abs(2*i.canopy.x-1);
    float leaf=frac(19*i.canopy.y-1.74*x+.43*i.normal.x-.52*x*x);
    float mask=max(.045-x,.49-.27*x-abs(leaf-.5)-.066*frac(x*8));
    clip(mask-i.river.y*.52);
    return leaf;
}
float4 outcropPoint(uint base,uint block,uint cell,uint x,uint y){
    uint ring=block==0?cell/8+y:(cell/6+y)*2;
    if(block>0&&ring==4)ring=5;
    uint edge=block==0?(cell%8+x)%8:((cell%6+x)*8/6)%8;
    return specimens[base+ring*8+edge].start;
}
Vertex treeVertex(uint id,uint instance) {
    uint raw=id;
    bool hero=origin.w==3000,individual=origin.w==4000,bush=origin.w==5000;
    bool tuftDetail=origin.w==6000;
    bool fineStone=origin.w==7000;
    bool fern=origin.w==8000;
    bool grassGrid=origin.w==9000;
    if(fern||grassGrid)id=1500;
    else if(fineStone)id=1800+(raw/54)*6+raw%6;
    else if(tuftDetail)id=1500+raw%180;
    else if(hero)id=raw<882?0:raw-882+126;
    else if(bush)id=1500;
    else if(individual)id=126;
    else id+=uint(origin.w);
    if(id>=2200)instance*=2;
    float4 tree=trees[instance].base;
    float4 bio=trees[instance].biology;
    if(id>=2200){
        // Each joint shares its tangent with the next span.
        Vertex root;
        float3 a=tree.xyz+origin.xyz-pole.xyz*pole.w;
        float3 b=bio.xyz+origin.xyz-pole.xyz*pole.w;
        float2 uv=quadUV(id-2200);
        float4 joint=lerp(trees[instance+1].base,trees[instance+1].biology,uv.y);
        float3 axis=joint.xyz;
        float3 u=normalize(cross(axis,pole.xyz));
        float3 v=cross(u,axis);
        float angle=((id-2200)/6+uv.x)*.785398163;
        float3 side=cos(angle)*u+sin(angle)*v*.79;
        float r=lerp(tree.w,bio.w,uv.y)*(1-smoothstep(.72,1,length(lerp(a,b,uv.y))/max(.1,sim.rootRange)));
        root.rel=lerp(a,b,uv.y)+side*r;
        root.pos=project(root.rel);root.normal=normalize(side);
        root.data=float2(r,-5);root.canopy=float2(angle,joint.w);root.river=0;
        return root;
    }
    float3 rootPos=tree.xyz+origin.xyz;
    // The stand and floor buffers recenter independently. Their local
    // coordinates must never reset the wind at a streaming boundary.
    // Use whole wave cycles per 4096 m wrap of the planet coordinates.
    float3 windPosition=rootPos+phase.xyz;
    float3 foot=rootPos-pole.xyz*pole.w;
    float range=length(foot);
    float closeWidth=min(.62,sim.lodBlend*(1.36+.32*season.w));
    float macro=1-smoothstep(1-closeWidth,1,range/sim.macroRange);
    if(basinFace.w>0)foot+=pole.xyz*runoff(basinCoord(rootPos)).x;
    float seed=id>=1500?tree.w*137.21:bio.x*1201.73;
    float3 U=normalize(cross(pole.xyz,abs(pole.y)<.8?float3(0,1,0):float3(1,0,0)));
    float3 V=cross(pole.xyz,U);
    float3 lean=U*(frac(seed*2)-.5)+V*(frac(seed*7)-.5);
    float3 axis=pole.xyz+lean*(.068+.195*frac(seed*.811));
    float size=tree.w*(1-smoothstep(530,770,length(foot)));
    if(id>=1500){
        Vertex plant;plant.river=0;
        float3 offset,bladeNormal=0;
        uint corner=id%3;
        float h=corner==2?1:0;
        plant.canopy=0;
        if(fern){
            float2 uv;float type;
            offset=fernPoint(raw,seed,U,V,fernFade(range),bladeNormal,uv,type);
            offset*=.63+.37*phenology.x;
            plant.data=float2(uv.x,type);
            plant.canopy=uv;
            plant.river.x=frac(floor(raw/21.)*.381966+seed);
        }else if(id>=1800){
            uint k=(id-1800)/6;
            uint family=frac(seed*1.94)<sim.slabMix?0:1+uint(frac(seed*.31)*2);
            uint variant=uint(frac(seed*.91)*8)*3+family;
            uint block=k<40?0:1+(k-40)/12;
            uint cell=block==0?k:(k-40)%12;
            float2 uv=quadUV(id);
            uint start=3056+((variant+block*7)%24)*48;
            float4 chip;
            if(fineStone){
                uint sub=(raw/6)%9;
                uv=(float2(sub%3,sub/3)+uv)/3;
                float4 low=lerp(outcropPoint(start,block,cell,0,0),outcropPoint(start,block,cell,1,0),uv.x);
                float4 high=lerp(outcropPoint(start,block,cell,0,1),outcropPoint(start,block,cell,1,1),uv.x);
                chip=lerp(low,high,uv.y);
                // Displace in object space so a shared edge stays watertight.
                float4 dent=field(chip.xyz*4.17+float(variant));
                float amount=1-smoothstep(.72,1,length(foot)/sim.macroRange);
                amount*=smoothstep(45,76,-tree.w*weather.w/(2*look.w*max(.01,length(foot))));
                chip.xyz*=1+amount*sim.stoneBreak*(.065*dent.z+.032*dent.x-.032*abs(dent.y));
            }else chip=outcropPoint(start,block,cell,uint(uv.x),uint(uv.y));
            // Moisture encourages rounding and lichen, with fixed contacts at the base.
            float rounding=sim.stoneRound*(.81+.19*flux.x);
            float3 rounded=normalize(chip.xyz)*float3(.82,.74,chip.w==0?.43:.77);
            chip.xyz=lerp(chip.xyz,rounded,rounding);
            float a=seed+block*2.39;
            float3 dir=U*cos(a)+V*sin(a);
            float3 local=dir*chip.x+cross(pole.xyz,dir)*chip.y+pole.xyz*chip.z;
            float radius=block==0?1:lerp(.18,.47,frac(a*.93))*sim.chipSize;
            offset=local*radius+dir*(block==0?0:1.04)+pole.xyz*(block==0?-sim.stoneBurial:-.064);
            plant.data=float2(chip.z,-3);
            plant.river.z=block>0?1:0;
            plant.canopy=float2(chip.w,frac(seed));
        }else if(bush || (id<1680 && frac(seed*3.13)<sim.shrubCover*(.05+.28*bio.x))){
            uint variant=uint(frac(seed*.91)*8);
            uint shoot=raw/336;
            uint index=bush?(shoot/2)*6+2+(shoot%2)*2:(id-1500)/6;
            Strip blade=specimens[2816+variant*30+index];
            float2 uv=quadUV(id);
            float4 bone=lerp(blade.start,blade.end,uv.x);
            float3 q=bone.xyz+blade.axis.xyz*bone.w*(uv.y*2-1)*(blade.axis.w>0?sim.leafSize:1);
            float3 dir=U*cos(seed)+V*sin(seed);
            float scale=(.65+1.38*frac(seed*.67))*(.84+.32*bio.x);
            float type=blade.axis.w;
            if(bush){
                float3 localNormal;
                q=bladePoint(blade,raw,seed,.169,false,uv,type,localNormal);
                plant.river.z=1+max(.00001,macro);
                bladeNormal=dir*localNormal.x+cross(pole.xyz,dir)*localNormal.y+pole.xyz*localNormal.z;
                plant.river.x=frac(floor(raw/21.)*.381966+seed);
            }else if(type==2){
                plant.river.z=-macro;
                plant.river.x=dot(dir*q.x+cross(pole.xyz,dir)*q.y,sun.xyz);
            }
            // Vary the points of emergence from a shared root clump.
            // A branch and its detailed leaves use the same parent ID.
            float parent=floor(index/6.);
            float angle=parent*2.399963+seed;
            float3 base=(U*cos(angle)+V*sin(angle))*(.055+.133*frac(angle*2.331));
            offset=(base+dir*q.x+cross(pole.xyz,dir)*q.y+pole.xyz*(q.z-.135))*scale;
            offset+=windVector()*(.061*sim.sway*q.z*sin(sun.w*1.52+seed));
            plant.data=float2(q.z,type);
            plant.canopy=uv;
        }else if(id<1680 && bio.x>.44 && frac(seed*1.72)<.27){
            // Moist sites support a low rosette of arching, pinnate fronds.
            uint frond=(id-1500)/18;
            float2 uv=quadUV(id);
            float t=(floor(((id-1500)%18)/6.)+uv.y)/3.;
            float a=seed+frond*2.399963;
            float3 dir=U*cos(a)+V*sin(a);
            float f=.52+.57*frac(seed+a*1.71);
            float width=.27*sqrt(saturate(4*t*(1-t)))+.009;
            float flutter=.09*sim.sway*min(2,sim.wind/12)*sin(sun.w*1.76+a);
            offset=dir*(.12+1.25*t*t)*f+pole.xyz*(-.25+f*(2.5*t-1.74*t*t))
                +cross(dir,pole.xyz)*width*(uv.x-.5)+windVector()*flutter*t*t;
            offset*=.63+.37*phenology.x;
            plant.river.y=fernFade(range);
            plant.data=float2(t,-4);plant.canopy=float2(uv.x,t);
        }else{
            // A tuft has several centres. Local torsion rolls each blade
            // independently, with stiffer growth towards the centre.
            bool near=id<1680;
            uint blade=grassGrid?raw/21:tuftDetail?20+raw/9:near?(id-1500)/9:(id-1680)/3;
            float a=blade*2.399963+seed;
            float3 dir=U*cos(a)+V*sin(a);
            float reach=frac(a*21.371);
            float sideWeight=corner==2?0:corner-.5;
            if(grassGrid){
                uint row=(raw%21)/3;
                h=row<=3?.57*(row/3.):.57+.43*((row-3)/3.);
                sideWeight=(float(raw%3)-1)*.5;
            }else if(near){
                uint v=(id-1500)%9;
                float2 uv=quadUV(v);
                h=v<6?uv.y*.57:(v==8?1:.57);
                sideWeight=v<6?uv.x-.5:(v==8?0:v-6.5);
            }
            float pulse=sin(sun.w*1.6+dot(windPosition,round(windVector()*123.86))*(6.2831853/4096)+seed*.05);
            float3 bend=dir*(.18+.58*reach)+windVector()*(.23*sim.sway*min(2,sim.wind/12)*pulse);
            float az=(blade%4)*1.571+seed;
            float fringe=step(38,blade);
            float3 root=(U*cos(az)+V*sin(az))*(.12+.67*frac(az*17.71))+dir*(.085+fringe*reach);
            float3 ribbon=cross(dir,pole.xyz)+dir*(h-.43)*1.3;
            float tall=.79+.51*frac(27.281*a)-.48*reach-.17*fringe;
            float ribbonBlend=1-smoothstep(1-closeWidth,1,range/max(16,sim.macroRange));
            // Preserve silhouettes and petiole positions throughout the handoff.
            // Extra blades lose coverage instead of retracting into the soil.
            if(blade>=10){
                float coverage=blade>=20?macro:ribbonBlend;
                if(coverage<=0||(grassGrid&&blade>=60))return (Vertex)0;
                plant.river.z=1+coverage;
            }
            offset=root+pole.xyz*(-.23+h*tall-h*h*reach*.33)
                   +bend*h*h+ribbon*sideWeight*(.049-.03*h);
            if(grassGrid){
                // Blend the curved seven-station ribbon to the two coarse
                // spans at the exact same base, bend and tip stations.
                float smoothBlade=1-smoothstep(.55,1,range/min(6,sim.macroRange));
                float3 baseRibbon=ribbon-dir*(h*1.3);
                float3 base=baseRibbon*sideWeight*.049;
                float3 mid=pole.xyz*(.57*tall-.57*.57*reach*.33)+bend*.57*.57
                    +(baseRibbon+dir*(.57*1.3))*sideWeight*.0319;
                float3 tip=pole.xyz*(tall-reach*.33)+bend;
                float3 coarse=h<.57?lerp(base,mid,h/.57):lerp(mid,tip,(h-.57)/.43);
                float3 ridge=cross(dir,pole.xyz);
                float torsion=sim.leafTwist*(.91*frac(seed+a*8.13)-.46)*h;
                ribbon=normalize(ridge+dir*((h-.43)*1.3+torsion));
                float taper=(1-h*h)*(.035+.019*frac(a*77));
                float3 width=taper*(sideWeight*ribbon+.21*abs(sideWeight)*dir);
                float3 curve=pole.xyz*(h*tall-h*h*reach*.33)+bend*h*h+width;
                curve+=sim.leafBend*dir*(h*h*h-h*h)*(.59*reach);
                offset=root-pole.xyz*.23+lerp(coarse,curve,smoothBlade);
            }
            if(near && blade<10){
                // Converge to exactly the triangle used by the far grass.
                float3 end=root+pole.xyz*(tall-.23-reach*.33)+bend;
                float3 base=root+pole.xyz*(-.23)+ribbon*sideWeight*.049;
                base-=dir*(h*1.3)*sideWeight*.049;
                offset=lerp(lerp(base,end,h),offset,ribbonBlend);
            }
            float3 tangent=normalize(pole.xyz*(tall-.66*h*reach)+bend*(2*h));
            bladeNormal=normalize(cross(ribbon,tangent)+ribbon*(sideWeight*.66));
            plant.river.xy=float2(frac(seed),bio.x);
            plant.data=float2(h,-2);
            plant.canopy=float2(sideWeight,frac(27.281*a));
        }
        if(tuftDetail&&plant.data.y!=-2)offset=0;
        float fade=1-smoothstep(43,66,length(foot));
        plant.rel=foot+abs(tree.w)*offset*fade;
        plant.pos=project(plant.rel);
        plant.normal=(bush||fern||plant.data.y==-2)?bladeNormal:float3(frac(seed),bio.x,1);
        return plant;
    }
    // Seed cohorts establish at different times in canopy gaps. The
    // growth equation is evaluated at the scene age, independent of FPS.
    float age=max(0,sim.standAge-42*pow(1-bio.x,3));
    float maturity=development(age,bio.y,sim.growthRate);
    float health=saturate(bio.y);
    size*=maturity;
    float burial=min(1.05,size*.172);
    foot-=pole.xyz*burial;
    float2 uv=quadUV(id);
    bool hardwood=frac(seed*.717)<phenology.w;
    float width=sim.treeWidth*sim.crownSpread*(.9+.38*frac(seed*.37))*(1.15-.15*maturity)*(.87+.22*health);
    Vertex o;o.river=0;
    float3 bladeNormal=0;
    float overlap=min(.65,sim.lodBlend*(1.32+.30*season.w));
    float distant=smoothstep(1-overlap,1,range/sim.nearTrees);
    float3 p=0;
    float h=0;
    float type=0;
    if(id>=1200){
        if(distant==0)return (Vertex)0;
        float a=(id-1200)/6*1.04719755+seed;
        h=uv.y;type=hardwood?4:3;
        p=axis*h+(U*cos(a)+V*sin(a))*width*(uv.x*2-1)*(hardwood?.42:.243);
    }else if(id<126){
        float rootH=min(.32,burial/max(.1,size));
        float ring=floor(id/42.)+uv.y;
        float edge=(id%42)/6+uv.x;
        float a=edge*.8975979+seed;
        float flare=.41+.75*frac(seed*.38+(edge%7)*.61803);
        float radius=ring==0?.021+.013*flare:ring==1?.015+.006*flare:ring==2?.011:.0015;
        h=ring==0?0:ring==1?rootH:ring==2?rootH+.057:(hardwood?.79:.985);
        if(hero){
            uint band=raw/126;
            float edge21=(raw%126)/6+quadUV(raw).x;
            uv.x=edge21/21;
            float theta=uv.x*6.2831853;
            a=theta+seed;
            float r=band+quadUV(raw).y;
            float base=rootH+.057;
            float tip=hardwood?.79:.985;
            h=r<1?0:r==1?rootH*.68:r==2?rootH:r==3?rootH+.018:r==4?base:lerp(base,tip,(r-4)/3);
            float rib=pow(saturate(.51+.49*sin(theta*5+seed+.41*r)),2);
            float flare16=.011+.012*exp(-max(0,h-rootH)*54)*(.6+rib);
            radius=r==0?.034+.01*rib:r<=3?flare16:lerp(.011,.0015,(r-4)/3);
            radius*=1+.066*sin(theta*3+seed+h*12)+.045*cos(theta*7+seed-h*6);
        }else uv.x=edge/7.;
        type=-1;
        o.river=float3(size*h,a,0);
        float3 radial=(U*cos(a)+V*sin(a))*radius;
        if(hero && macro<1){
            // Every third edge lines up with a coarse corner. Interpolate
            // on its chord, including the seven original basal flares.
            float corner=uv.x*7;
            float j=floor(corner);
            float2 angles=(j+float2(0,1))*.8975979+seed;
            float2 flare7=.41+.75*frac(seed*.38+fmod(j+float2(0,1),7)*.61803);
            float2 r0=.021+.013*flare7,r1=.015+.006*flare7;
            float2 radii=h<rootH?lerp(r0,r1,h/max(rootH,.0001)):
                h<rootH+.057?lerp(r1,.011,(h-rootH)/.057):
                lerp(.011,.0015,(h-rootH-.057)/((hardwood?.79:.985)-rootH-.057));
            float2 weights=float2(1-frac(corner),frac(corner))*radii;
            float3 chord=U*dot(cos(angles),weights)+V*dot(sin(angles),weights);
            radial=lerp(chord,radial,macro);
        }
        p=axis*h+radial*(.68+.46*maturity)*(hardwood?1.26:1);
    }else{
        uint variant=uint(frac(seed*.13)*8)+(hardwood?8:0);
        uint index=(id-126)/6;
        uint spray=raw/336;
        if(individual)index=hardwood?(spray/5)*16+6+(spray%5)*2:min(43,spray)*4+2;
        Strip strip=specimens[variant*176+index];
        type=strip.axis.w;
        float4 bone=lerp(strip.start,strip.end,uv.x);
        float3 q=bone.xyz+strip.axis.xyz*bone.w*(uv.y*2-1)*(type>0?sim.leafSize:1);
        if(individual){
            float bladeScale=(hardwood?.129:.091)/max(3.,size);
            q=bladePoint(strip,raw,seed,bladeScale,!hardwood,uv,type,bladeNormal);
            if(!hardwood&&spray>=44)q=0;
            bone.xyz=q;
            o.river.x=frac(floor(raw/21.)*.381966+seed);
        }
        h=q.z;
        float3 dir=U*cos(seed)+V*sin(seed);
        if(individual)bladeNormal=normalize(dir*bladeNormal.x+cross(pole.xyz,dir)*bladeNormal.y+pole.xyz*width*bladeNormal.z);
        float reach=length(bone.xy)*width;
        float load=sim.limbLoad*(1+.67*saturate(levels.w*.17))/sim.stiffness;
        float sag=min(.128,(hardwood?.85:3.1)*reach*reach*reach*load);
        p=axis*h+(dir*q.x+cross(pole.xyz,dir)*q.y)*width-pole.xyz*sag;
    }
    // A persistent direction of growth flattens one side of the crown.
    // Apply this deformation to both levels and to each attached leaf.
    if(id>=126){
        float3 spread=p-axis*h;
        float3 prevailing=U*frac(seed*.731)+V*(frac(seed*.339)-.5);
        float lateral=dot(spread,prevailing);
        float lift=(frac(seed*.167)-.5)*(hardwood?.57:.27);
        p+=prevailing*(lateral*(frac(seed*.81)*.44-.28))+pole.xyz*(lateral*lift);
    }
    // Both representations share a tree-space gradient. A card turning
    // edge-on should not turn its entire branch from sunlit to dark.
    if(type>0&&!individual){
        float3 radial=(p-axis*h)/max(.01,width*(hardwood?.38:.23));
        o.river.x=dot(radial,sun.xyz);
    }
    // The branch attachment and the trunk share a permanent centreline.
    // LOD weights only affect coverage, never the pose of the skeleton.
    float collar=min(.32,burial/max(.1,size))+.057;
    float tipH=hardwood?.79:.985;
    float u=saturate((h-collar)/(tipH-collar));
    float2 curve=frac(float2(.613,.827)*seed)-.5;
    float arc=lerp(collar*(1-collar),tipH*(1-tipH),u)*saturate(h/collar);
    p+=arc*(hardwood?.28:.12)*(curve.x*U+curve.y*V);
    float3 wind=windVector();
    float gust=sin(dot(windPosition,round(wind*33.25))*(6.2831853/4096)-sun.w*sim.wind*.051);
    float flutter=.72*gust+.52*sin(seed+sun.w*1.6*sqrt(sim.stiffness));
    float flex=u;
    p+=wind*sim.sway*min(2.2,sim.wind*sim.wind/256)*.014*flutter*flex/sim.stiffness;
    p+=(U*bio.z+V*bio.w)*(sim.phototropism*flex*(.47+.53*maturity));
    o.rel=foot+size*p;
    o.pos=project(o.rel);
    o.normal=float3(frac(seed*.281),.72*frac(seed*.67)+.28*health,frac(seed*.37));
    if(type==1||type==2)o.normal.z=frac(o.normal.z+floor(id/6.)*.381966);
    if(individual)o.normal=bladeNormal;
    if(individual)o.river.z=1+max(.00001,macro*(1-distant));
    else if(id>=1200)o.river.z=1+distant;
    else if(distant>0)o.river.z=-distant;
    o.data=float2(h,type);o.canopy=uv;
    return o;
}
Vertex forestVS(uint id:SV_VertexID,uint instance:SV_InstanceID){return treeVertex(id,instance);}
float4 pineMaterial(Vertex i,float3 micro){
    if(i.data.y==-10){
        float3 stem=float3(.073,.124,.016)*(.54+.68*i.canopy.x);
        return float4(stem,.25);
    }
    if(i.data.y==-7||i.data.y==-8||i.data.y==-9){
        float x=i.canopy.x,signedY=2*i.canopy.y-1,y=abs(signedY);
        float seed=i.river.x;
        bool pine=i.data.y==-8;
        float px=max(1e-4,fwidth(x));
        float py=max(1e-4,fwidth(signedY));
        float along=saturate((x-.095)*1.105);
        float tooth=frac((i.data.y==-9?14:24)*x+seed*3+.19*sign(signedY));
        float serration=sim.leafMargin*(1-smoothstep(.008,.04,px))*(.074*tooth+.024*sin(76*x+seed));
        if(i.data.y==-9)serration=sim.leafMargin*(.31*tooth+.12*sin(72*x+seed));
        if(!pine)clip(1-y-serration*smoothstep(.1,.23,x));
        // All texture coordinates move with the blade. Wide features survive
        // minification. Fine capillaries and pores fade below a pixel.
        float2 st=float2(x,signedY*.33);
        float4 cloud=field(float3(st*7,seed*243));
        float4 fleck=field(float3(st*40,seed*107));
        float4 pores=field(float3(st*153,seed*181));
        float detail=1-smoothstep(.002,.012,px);
        float veinPhase=(6.3+3*seed)*(along-.164*y-.051*y*y)+seed*.4+.094*cloud.x;
        float vein=abs(frac(veinPhase)-.5);
        float capillary=abs(frac(4*veinPhase+y*4.8+.38*fleck.y)-.5);
        float thickness=lerp(.043,.008,along);
        float mid=1-smoothstep(thickness,thickness+max(.021,py),y);
        float veins=(1-smoothstep(.014,.064+px,vein))*(1-y*y)*(1-smoothstep(.008,.043,px));
        float net=(1-smoothstep(.008,.09,capillary))*detail;
        float freckle=smoothstep(.54,.84,fleck.w+.28*cloud.x+.19*pores.y+.24*y);
        float edge=smoothstep(.87,.99,y);
        float richness=.44+.45*seed+.24*cloud.w+.16*fleck.y;
        float3 tint=lerp(float3(.012,.036,.011),float3(.098,.166,.031),saturate(richness));
        float newGrowth=saturate(phenology.z+.28*cloud.y+.22*x);
        tint*=lerp(float3(.94,.97,1.08),float3(1.36,1.17,.82),newGrowth);
        float amber=smoothstep(.28,.92,phenology.y+.18*seed+.49*sim.autumn);
        tint=lerp(tint,float3(.46,.081+.15*seed,.011),amber);
        if(pine)tint=float3(.034,.079,.031)*(.71+.5*seed);
        if(i.data.y==-9){
            tint=lerp(float3(.018,.063,.008),float3(.074,.141,.019),seed);
            tint=lerp(float3(.097,.058,.022),tint,saturate(phenology.x-.42*phenology.y));
        }
        float variation=sim.leafPigment*(.28*cloud.y+.21*fleck.x+.13*pores.w*detail);
        float3 rgb=tint*(.68+.46*x+variation);
        rgb=lerp(rgb,float3(.17,.089,.018),saturate(sim.leafPigment*freckle*(.14+.38*seed)));
        float ribs=sim.veinGain*(mid*(.32-.19*along)+veins*.133+net*.045);
        rgb+=float3(.21,.24,.046)*(ribs+.044*edge);
        // Keep curved normals through the G-buffer. The reserved alpha range
        // holds 64 quantized incidence values and 15 levels of cuticle sheen.
        float3 n=normalize(i.normal);
        float3 eye=-normalize(i.rel);
        // Emboss the midrib and angled veins in the local tangent plane.
        float3 dx=ddx(i.rel),dy=ddy(i.rel);
        float3 tx=cross(dy,n),ty=cross(n,dx);
        float det=dot(dx,tx);
        float relief=.0011*ribs;
        float3 grad=ddx(relief)*tx+ddy(relief)*ty;
        n=normalize(n-grad*sign(det)/max(abs(det),max(1e-8,3*length(grad))));
        n=normalize(n+(.048*cloud.xyz+.038*fleck.xyz+.021*pores.xyz*detail));
        n*=dot(n,eye)<0?-1:1;
        float cosine=dot(n,sun.xyz);
        float3 halfway=normalize(sun.xyz+eye);
        float shine=pow(saturate(dot(n,halfway)),lerp(32,71,precip.z));
        float fresnel=pow(1-saturate(dot(n,eye)),4);
        shine*=smoothstep(.0,.21,cosine)*(.71+.31*fleck.z+.58*precip.z+2.1*fresnel);
        shine+=.14*fresnel*saturate(dot(n,pole.xyz)+.36);
        float packed=round(saturate(.5+.5*cosine)*63)+64*round(saturate(shine)*14);
        return float4(rgb,.25+(packed+1)/4096.);
    }
    if(i.data.y==-5){
        float a=i.canopy.x;
        float3 fibrous=float3(cos(a),sin(a),i.canopy.y);
        float4 scales=field(fibrous*float3(6,6,2.4)+field(micro*1.6).xyz*.42);
        float4 fibre=field(micro*64+scales.xyz);
        float grooves=1-smoothstep(.02,.18,abs(scales.z+.37*fibre.x));
        float3 wood=lerp(float3(.047,.023,.011),float3(.108,.058,.031),saturate(.49+.43*scales.x+.28*fibre.y));
        float moss=smoothstep(.12,.83,field(micro*2).y+.18*fibre.w)*saturate(dot(i.normal,pole.xyz));
        wood=lerp(wood,float3(.035,.062,.015),moss)*sim.bark*(1-.49*grooves);
        [branch]if(length(i.rel)<16){
            Finish rind=scanSurface(float2(a*.15915494,i.canopy.y),0,scanMip(i.rel,i.normal,1.5),0);
            wood=lerp(wood,rind.rgb*sim.bark*(.81-.32*moss),sim.scanWeight*.8);
        }
        return float4(wood*(.42+.58*saturate(dot(i.normal,pole.xyz))),-1-dot(normalize(i.normal+fibre.xyz*.13),sun.xyz));
    }
    if(i.data.y==-4){
        float x=abs(2*i.canopy.x-1);
        float leaf=frondMask(i);
        float ridge=1-smoothstep(.01,.08,abs(leaf-.5));

        float3 green=lerp(float3(.009,.025,.009),float3(.075,.134,.027),i.data.x);
        green=lerp(float3(.097,.058,.022),green,saturate(phenology.x-.42*phenology.y));
        green*=.82+.41*field(micro*13).y;
        return float4(green*(.66+.48*leaf+.36*i.normal.x+sim.veinGain*(.47*step(x,.06)+.26*ridge)),.25);
    }
    if(i.data.y==-2){
        float hue=saturate(.31*phenology.y+.22*(1-phenology.x)-.24*phenology.z+sim.dryGrass+.64*(.5-i.river.y)+.42*field(micro*.45).x+.51*(i.river.x-.5));
        float3 grass=lerp(float3(.038,.097,.012),float3(.189,.148,.047),hue);
        float edge=1-.28*abs(i.canopy.x);
        float veins=sin(i.canopy.x*38+6*i.canopy.y)*.055+sin(i.canopy.x*81)*.031;
        float ridge=1-smoothstep(.012,.098,abs(i.canopy.x));
        float body=.64+.44*i.canopy.y+sim.veinGain*(veins+.19*ridge);
        grass*=edge*body*lerp(.42,1.31,i.data.x);
        float3 normal=normalize(i.normal);
        float front=dot(normal,i.rel)<0?1:-1;
        float cosine=dot(normal,sun.xyz)*front;
        float packed=round(saturate(.5+.5*cosine)*63);
        return float4(grass,.25+(packed+1)/4096.);
    }
    if(i.data.y==-3){
        float4 m=field(micro*4);
        float4 g=field(micro*16+m.xyz);
        float4 speck=field(micro*64+g.xyz*.6);
        float3 mineral=lerp(float3(.067,.062,.059),float3(.174,.157,.141),i.normal.x);
        float3 rock=lerp(mineral,float3(.048,.065,.025),smoothstep(.16,.76,m.x+.26*g.x)*.52);
        float crack=1-smoothstep(.017,.068,abs(m.y+.2*g.y+.071*speck.w));
        float veins=sin(6.283185/sim.bedSpacing*dot(micro,pole.xyz)+m.w*1.7+.51*g.z);
        rock*=lerp(.81,1.08,smoothstep(-.78,-.31,veins));
        rock=lerp(rock,float3(.21,.173,.123),.26*i.canopy.y);
        rock*=max(.15,.92+.38*m.z+.31*g.w+.34*speck.x-.44*crack*sim.stoneBreak);
        float3 norm=normalize(cross(ddy(i.rel),ddx(i.rel)));
        if(dot(norm,i.rel)>0)norm=-norm;
        float surface=sim.scanWeight*(1-smoothstep(14,32,length(i.rel)));
        [branch]if(surface>.01)granite(micro,i.rel,surface,rock,norm);
        float moss=smoothstep(.21,.72,m.z+.38*g.x+.16*speck.y+.52*(flux.x-.47));
        rock=lerp(rock,float3(.054,.067,.027)*(.79+.6*g.z),saturate(sim.stoneMoss*moss*(.64+.55*dot(norm,pole.xyz))));
        float dust=smoothstep(sim.snow-250,sim.snow+150,pole.w+dot(i.rel,pole.xyz)+1400*abs(pole.y)+g.z*100);
        dust=max(dust,saturate(levels.w*.3+g.x*.25-.08));
        rock=lerp(rock,float3(.7,.78,.85),dust*smoothstep(.64,.94,dot(norm,pole.xyz)));
        return float4(rock*lerp(.27+.73*smoothstep(-.59,.31,i.data.x),.54+.46*smoothstep(-.32,.26,i.data.x),i.river.z),-1-dot(normalize(norm+sim.stoneBreak*(g.xyz*.22+speck.xyz*.17)),sun.xyz));
    }
    float2 uv=i.canopy;
    if(i.data.y==-6){
        float edge=1-abs(2*uv.y-1);
        float bark=.77+.31*field(micro*9).x+.22*field(micro*28).y;
        return float4(float3(.103,.061,.039)*sim.bark*bark*(.41+.67*edge),.125);
    }
    [branch]if(i.data.y>0){
        float4 b=leafMask(i);
        float light=saturate(.12+.78*b.x+.24*i.normal.x+.12*i.data.x);
        bool shrub=i.data.y==2 && i.normal.z>.99999;
        if(shrub)light*=.79;
        bool hardwood=i.data.y==2||i.data.y==4;
        float3 color=lerp(float3(.012,.029,.017),float3(.118,.157,.068),light*light);
        if(hardwood){
            float3 green=lerp(float3(.016,.039,.012),float3(.169,.222,.056),light*light);
            green*=lerp(float3(1,1,1),float3(1.38,1.34,.83),phenology.z);
            float3 gold=lerp(float3(.295,.046,.008),float3(.77,.37,.036),saturate(i.normal.x*.82+.32*light));
            float amber=smoothstep(.22,.91,phenology.y+.31*(i.normal.x-.47)+.56*sim.autumn);
            color=lerp(green,gold*(.22+.95*light),amber);
        }
        float footprint=length(i.rel)*2*look.w/weather.w;
        // World-space clusters group foliage into light-catching tips
        // and cool shaded interiors, including on the distant crowns.
        float4 group=field(micro*.5);
        float4 sprayDetail=field(micro*2.75);
        float clumps=sprayDetail.x*(1-smoothstep(.12,.45,footprint));
        float fine=0;
        [branch]if(footprint<.085)
            fine=field(micro*13).z*(1-smoothstep(.018,.085,footprint));
        float crown=saturate(i.data.x);
        float side=i.river.x;
        float outer=saturate(.34+.68*abs(side)+.46*(light-.5)+.39*group.w);
        float height=smoothstep(.22,.96,crown);
        // Sky aperture is independent of sun direction. Use shoot density,
        // branch height and gaps at the scale of a whole branch cluster.
        float opening=saturate((shrub?.06:.19)+.47*height+.31*(light-.5)
                              +.23*group.x+.12*clumps+.15*group.w);
        opening=lerp(opening,.5+.5*opening,outer*.33);
        float incidence=dot(sun.xyz,pole.xyz);
        float exposure=saturate(.41+.52*side+(crown-.57)*incidence*1.05
                              +.22*clumps+.29*group.x+.19*(light-.5));
        exposure*=.51+.49*opening;
        float fresh=saturate(.70*i.normal.y+.30*height+.17*group.z);
        color*=lerp(float3(1.17,.87,.72),float3(.83,1.07,1.22),fresh);
        float3 shadowTint=hardwood?float3(.62,.80,1.08):float3(.58,.78,1.06);
        color*=lerp(shadowTint,float3(1.13,1.07,.94),opening);
        color*=(.85+.32*i.normal.y)*lerp(.54,1.31,crown);
        color*=max(.15,.94+.29*clumps+.18*fine+.22*(light-.5)+.21*group.y);
        // Binary16 spacing is 1/8192 in this interval. Leave both endpoints free.
        return float4(lerp(color,float3(.062,.036,.021),b.y),b.y>.5?.125:(.125+(1+round(31*exposure)+32*round(30*opening))/8192.));
    }
    float tuft=field(micro*2.4).y;
    float needle=field(micro*13).z;
    {
        float a=uv.x*6.283185;
        float3 cylinder=float3(cos(a),sin(a),i.data.x*13);
        float4 curl=field(cylinder*2);
        float4 plates=field(float3(cylinder.xy*6,cylinder.z*1.92)+curl.xyz*.63);
        float4 rough=field(float3(cylinder.xy*15,cylinder.z*4)+plates.xyz*.58);
        float fissure=abs(plates.x+.37*rough.y+.17*needle);
        float groove=smoothstep(.025,.23,fissure);
        float3 bark=lerp(float3(.047,.024,.014),float3(.166,.098,.057),saturate(.6+.31*curl.x+.39*rough.z));
        bark*=sim.bark*(.4+.71*groove)*(.86+.38*tuft+.36*needle);
        float lichen=smoothstep(.45,.7,tuft+.33*needle+.21*rough.w);
        bark=lerp(bark,float3(.168,.181,.113),lichen*.42);
        float moss=(1-smoothstep(.07,.38,i.data.x))*smoothstep(-.3,.57,tuft+.44*rough.z);
        bark=lerp(bark,float3(.045,.059,.013),moss);
        float weight=sim.scanWeight*(1-smoothstep(16,40,length(i.rel)));
        [branch]if(weight>.001){
            float3 U=tangent(pole.xyz),V=cross(pole.xyz,U);
            float3 N=U*cos(i.river.y)+V*sin(i.river.y);
            float3 T=cross(pole.xyz,N),B=-pole.xyz;
            float2 st=float2(uv.x+i.normal.x,-i.river.x*.56+i.normal.z);
            st.y/=sim.barkScale;
            float mip=scanMip(i.rel,N,.64/sim.barkScale);
            float2 ray=float2(dot(i.rel,T),dot(i.rel,B))*.009/max(.36*length(i.rel),abs(dot(i.rel,N)));
            Finish grain=scanSurface(st,0,mip,ray);
            float growth=saturate(moss*.69+.34*lichen+.19*flux.x);
            float3 tint=lerp(float3(.61,.67,.67),float3(.97,.82,.71),i.normal.x);
            tint=lerp(tint,float3(.45,.65,.25),growth);
            // Moist recesses stay dark. Raised flakes pick up the sky.
            float ridge=saturate(.54+dot(grain.xy,float2(.48,-.39))+.26*curl.z);
            float3 albedo=lerp(grain.rgb,dot(grain.rgb,float3(.21,.72,.07)),.23);
            float3 wood=albedo*tint*sim.bark*(.97+.19*tuft+.28*ridge);
            // Ridges weather to grey, damp furrows retain deeper pigment.
            float exposed=saturate((ridge-.31)*1.6-.42*growth);
            wood=lerp(wood,dot(wood,float3(.26,.64,.1))*float3(1.09,1.08,1.03),exposed*.37);
            wood*=.8+.26*groove+.12*ridge;
            wood*=lerp(float3(.79,.84,.83),float3(1.09,1.05,1.02),ridge);
            float3 face=normalize(N+.97*(T*grain.xy.x+B*grain.xy.y)*weight);
            return float4(lerp(bark,wood,weight),-1-dot(face,sun.xyz));
        }
        return float4(bark,.125);
    }

}
