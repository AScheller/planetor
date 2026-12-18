// BC3 sRGB / relief + BC5 DX normals. Mip selection stays valid inside
// divergent material paths, including clipped leaf and rock silhouettes.
Texture2DArray<float4> albedoRelief:register(t17);
Texture2DArray<float2> tangentXY:register(t18);
struct Finish {float3 rgb;float2 xy;};
Finish scanSurface(float2 uv,float layer,float mip,float2 ray){
    [branch]if(mip<2.8 && sim.detailDepth>0){
        float depth=albedoRelief.SampleLevel(wrapLinear,float3(uv,layer),max(0,mip)).w;
        uv+=ray*(.49-depth)*sim.detailDepth*(1-smoothstep(.6,2.8,mip));
    }
    Finish f;
    f.rgb=albedoRelief.SampleLevel(wrapLinear,float3(uv,layer),mip).rgb;
    f.xy=(2*tangentXY.SampleLevel(wrapLinear,float3(uv,layer),mip)-1)*sim.detailDepth;
    return f;
}
float scanMip(float3 eye,float3 normal,float density){
    float px=length(eye)*2*look.w/weather.w;
    float grazing=max(.16,abs(dot(normal,normalize(eye))));
    return log2(max(.01,px*density*2048*rsqrt(grazing)));
}
void woodlandFloor(float3 eye,float3 up,float amount,float moss,float wet,inout float3 land,inout float3 norm){
    float3 E=normalize(cross(pole.xyz,float3(0,1,0))),N=cross(E,pole.xyz);
    float2 meters=floorPhase.xy+float2(dot(eye,E),dot(eye,N));
    float mip=scanMip(eye,norm,.5);
    float2 ray=float2(dot(eye,E),dot(eye,N))*.013/max(.34*length(eye),abs(dot(norm,eye)));
    Finish soil=scanSurface(meters*.5,2,mip,ray);
    Finish duff=scanSurface(float2(meters.y,-meters.x)*.5,1,mip,float2(ray.y,-ray.x));
    // Windrows of dry material alternate with cooler exposed soil.
    // Sample in ground metres, independently of the two tiled scans.
    float4 bed=field(float3(meters*.43,19.5));
    float patch=bed.y+.42*field(float3(meters*2.35,7.3)).x;
    float fallen=saturate(sim.floorDebris*sim.litter*(.84+.82*phenology.y+.48*(1-phenology.x)-.51*moss+.73*patch));
    float3 rgb=lerp(soil.rgb,duff.rgb,fallen);
    float damp=saturate(.31+.45*wet-.57*patch+.22*bed.z);
    rgb*=lerp(float3(1.19,1.08,.91),float3(.58,.69,.74),damp);
    // Broken sticks on top of the duff. A narrow offset darkens their
    // contact edge. Suppress subpixel widths before temporal filtering.
    [branch]if(mip<3.6 && sim.floorDebris>0){
        float2 cell=meters*2;
        float seed=hash(floor(cell)+512);
        float2 axis=float2(cos(seed*39),sin(seed*39));
        float2 center=frac(cell)-.5;
        float f=dot(center,axis);
        float across=dot(center,float2(-axis.y,axis.x))+.04*abs(f-.16)+.012*sin(f*16);
        float width=.004+.012*frac(seed*62)-.008*f;
        float edge=abs(across)/width;
        float mask=sim.floorDebris*(1-smoothstep(.21,.41,abs(f)))*(1-smoothstep(1.7,3.6,mip));
        rgb*=1-.7*mask*(1-smoothstep(.04,3.2,abs(across-width*.82)/width));
        float3 twig=float3(.139,.077,.034)*(.91+.71*across/width);
        rgb=lerp(rgb,twig,mask*(1-smoothstep(.6,1.1,edge)));
    }
    land=lerp(land,rgb*(1-.39*wet)*(.55+.16*moss),amount);
    float2 xy=lerp(soil.xy,float2(-duff.xy.y,duff.xy.x),fallen);
    float3 offset=E*xy.x+N*xy.y;
    norm=normalize(norm+amount*(offset-up*dot(up,offset))*1.18);
}
void granite(float3 p,float3 eye,float weight,inout float3 color,inout float3 normal){
    float3 w=normal*normal;w*=w;w/=dot(w,1);
    float mip=scanMip(eye,normal,1);
    Finish x=scanSurface(p.yz,3,mip,0);
    Finish y=scanSurface(p.zx,3,mip,0);
    Finish z=scanSurface(p.xy,3,mip,0);
    float3 rgb=w.x*x.rgb+w.y*y.rgb+w.z*z.rgb;
    color=lerp(color,rgb*(.48+4.4*color),weight);
    float3 grad=w.x*float3(0,x.xy)+w.y*float3(y.xy,0).yzx+w.z*float3(z.xy,0);
    normal=normalize(normal+weight*(grad-normal*dot(normal,grad)));
}
