// Density in a curved tropospheric layer. The weather field is shared with the
// orbital representation while convection and edge breakup are evaluated in 3D.
float3 weatherOffset(){return -windVector()*(sun.w*sim.wind);}
float cloudField(float3 x,float height,float weatherBias,bool fine){
    float z=(height-sim.base)/sim.thickness;
    if(z<=0||z>=1)return 0;
    float3 q=x*(.00036/sim.size);
    
    float4 cell=field(q*.61+sim.convection*sun.w*float3(.002,.006,.003));
    float4 body=field(q*1.07+cell.yzw*.52);
    float4 detail=field(q*2.83+body.xyz*.34);
    // Convective cells have flat, damp bases and taper into detached lobes.
    float convection=smoothstep(-.58,.69,cell.x+.39*body.w);
    float billow=.43*body.w+.36*cell.x+.16*detail.z;
    float erosion=.066*abs(detail.x);
    if(fine){
        float4 d=field(q*6.28+detail.yzw*.91);
        float4 w=field(q*15.3+d.xyz);
        erosion+=sim.edge*(.084*d.z+.06*w.w+.025*field(q*37+d.yzx).x);
    }
    float profile=smoothstep(.008,.139,z)*(1-smoothstep(.27+.28*convection,1,z));
    float mass=billow+weatherBias+.32*profile-.311-sim.turbulence*erosion;
    mass+=.092*(1-abs(detail.y+body.x*.4))-.046;
    return smoothstep(-.12,.32,mass)*profile;
}
float4 cumulus(float3 rd,float endT,float jitter,out float front){
    float2 outer=sphere(rd,sim.base+sim.thickness);
    float2 inner=sphere(rd,sim.base);
    front=0;
    if(outer.y<=0)return 0;
    float start=max(0,outer.x),stop=min(endT,outer.y);
    if(pole.w<sim.base)start=max(start,inner.y);
    else if(inner.x>0)stop=min(stop,inner.x);
    if(start>=stop||start>145000)return 0;
    stop=min(stop,start+60000);
    float sunCos=dot(sun.xyz,pole.xyz);
    float mu=dot(rd,sun.xyz);
    float forward=.092/pow(1.63-1.56*mu,1.32);
    float broad=.25/pow(1.20-.87*mu,1.35);
    float3 solar=direct(sunCos+.029)*(.58+max(0,sunCos)*1.12);
    float3 ambient=lerp(float3(.062,.066,.096),float3(.37,.51,.73),smoothstep(-.045,.4,sunCos));
    ambient*=smoothstep(-.16,.045,sunCos)*sim.sky;
    float3 drift=weatherOffset();
    float3 eye=pole.xyz*(R+pole.w);
    float3 center=eye+rd*((start+stop)*.5);
    float4 macro=field((center+drift)*.000031);
    float weatherBias=(sim.clouds-.47)*1.15+.041+macro.z*.19;
    float T=1;
    float3 radiance=0;
    float steps=round(sim.steps);
    float span=stop-start;
    float adaptive=smoothstep(4400,20000,span)*.62;
    float dt=span/steps;
    float sunStep=sim.thickness*.143;
    [loop] for(int i=0;i<steps;i++){
        float f=(i+.5+.86*(frac(jitter+i*.381966)-.5))/steps;
        float t=start+span*lerp(f,f*f,adaptive);
        dt=(span/steps)*lerp(1,2*f,adaptive);
        float3 x=eye+rd*t;
        float h=length(x)-R;
        float z=saturate((h-sim.base)/sim.thickness);
        float3 samplePoint=x+drift*(1+.18*z);
        float density=cloudField(samplePoint,h,weatherBias,true);
        if(density<.004)continue;
        float s0=cloudField(samplePoint+sun.xyz*sunStep,h+sunCos*sunStep,weatherBias,false);
        float s1=cloudField(samplePoint+sun.xyz*(2.68*sunStep),h+sunCos*(2.68*sunStep),weatherBias,false);
        float s2=cloudField(samplePoint+sun.xyz*(5.8*sunStep),h+sunCos*(5.8*sunStep),weatherBias,false);
        float optical=(s0+1.35*s1+1.84*s2+.33*density)*1.32*sim.density;
        float light=exp(-optical);
        float multiple=exp(-optical*.29);
        float powder=1-exp(-density*4.6);
        float3 scattered=solar*((.84+forward)*light+(.23+broad)*multiple)*(.82+.24*powder);
        scattered+=ambient*(.26+.73*z)*(.57+.43*multiple);
        float opacity=1-exp(-density*sim.density*.00225*dt);
        radiance+=T*opacity*scattered*(1-sim.storm*.84);
        front+=T*opacity*t;
        T*=1-opacity;
        if(T<.013)break;
    }
    front/=max(.0001,1-T);
    float fade=saturate(sim.clouds*12)*(1-smoothstep(65000,145000,start));
    return float4(radiance*fade,(1-T)*fade);
}
float groundCover(float3 p,float3 n,float s){
    if(sim.clouds<=0||sim.density<=0||sim.cloudShade<=0)return 0;
    float3 x=(R+pole.w)*pole.xyz+p;
    float h=length(x)-R;
    float dh=sim.base+sim.thickness*.49-h;
    if(dh<=0)return 0;
    float3 cloudPos=x+sun.xyz*dh/max(.12,s)+weatherOffset();
    float distant=0;
    [branch]if(pole.w>60000)distant=cloud(normalize(cloudPos),5);
    if(pole.w>142000)return distant*saturate(sim.density);
    float bias=(sim.clouds-.47)*1.15+.041+field(cloudPos*.000031).z*.19;
    float cover=cloudField(cloudPos,sim.base+sim.thickness*.49,bias,false);
    float penumbra=cloudField(cloudPos-sun.xyz*sim.thickness*.26,sim.base+sim.thickness*(.49-.26*s),bias,false);
    cover=saturate(.67*cover+.55*penumbra);
    return lerp(cover,distant,smoothstep(60000,142000,pole.w))*saturate(sim.clouds*12)*saturate(sim.density);
}
// Below the cloud base the sky is coherent across adjacent rays. Integrate
// radiance and extinction once per 2x2 quad, before the full-res depth test.
Texture2D<float4> skyVolume:register(t11);
float4 volumePS(float4 frag:SV_Position):SV_TARGET{
    float3 rd=normalize(ray(frag.xy*2));
    float jitter=frac(hash(frag.xy)+.625*sampleOffset.z);
    float dist=0;
    float4 layer=cumulus(rd,1e10,jitter,dist);
    if(layer.a<.0005)return 0;
    return float4(atmosphere(rd,dist,layer.rgb/layer.a,.5)*layer.a,layer.a);
}
float3 skyLayers(float3 rd,inout float endT,float3 color,float jitter,float2 pixel){
    if(sim.clouds==0||sim.density==0)return color;
    float upper=sim.base+sim.thickness+2100;
    float2 high=sphere(rd,upper);
    float t=high.x>0?high.x:high.y;
    if(t>0&&t<endT&&sim.cirrus>0&&pole.w<85000){
        float3 pos=(R+pole.w)*pole.xyz+rd*t+weatherOffset()*1.7;
        float3 d=windVector();
        float3 curl=pos-d*dot(pos,d)*.84;
        float4 a=field(curl*.00021);
        float wisp=field(curl*.001+a.xyz*.67).x+.5*field(curl*.0024+a.xyz).w;
        float wisps=smoothstep(.09,.88,a.w+.32*wisp)*sim.cirrus*sim.clouds;
        color=lerp(color,direct(dot(normalize(pos),sun.xyz)+.045),saturate(wisps*sim.density));
    }
    [branch]if(pole.w<sim.base){
        float entry=sphere(rd,sim.base).y;
        if(entry<=0||endT<entry)return color;
        float2 uv=clamp(pixel*.5,.5,ceil(weather.zw*.5)-.5)/ceil(outputSize.xy*.5);
        float4 layer=skyVolume.SampleLevel(wrapLinear,uv,0);
        if(layer.a<.001)return color;
        float3 mixed=layer.rgb+atmosphere(rd,endT,color,.5)*(1-layer.a);
        endT=0;
        return mixed;
    }
    float farBlend=smoothstep(39000,120000,pole.w);
    float alpha=0,dist=0;
    float3 layer=0;
    if(farBlend<1){
        float4 vol=cumulus(rd,endT,jitter,dist);
        layer=vol.rgb;
        alpha=vol.a;
    }
    if(farBlend>0){
        float2 shell=sphere(rd,sim.base+.5*sim.thickness);
        float at=shell.x;
        if(at>0 && at<endT){
            float3 n=normalAt(rd*at+weatherOffset());
            float lod=clamp(14-log2(max(1,at/12000)),5,10);
            float a=cloud(n,lod);
            float s=dot(n,sun.xyz);
            float occlusion=cloud(normalize(n+sun.xyz*.00067),lod);
            float3 c=(1-sim.storm*.64)*direct(s+.038)*(.26+1.04*saturate(s+.23))*(1-.6*occlusion);
            c+=sim.sky*float3(.15,.21,.33)*smoothstep(-.17,.23,s);
            float opacity=saturate(a*.83*sim.density);
            layer=lerp(layer,c*opacity,farBlend);
            dist=alpha>.001?lerp(dist,at,farBlend):at;
            alpha=lerp(alpha,opacity,farBlend);
        }
    }
    if(alpha>.001){
        // Integrate clear sky beyond the deck separately to avoid dark edges.
        float3 background=atmosphere(rd,endT,color,jitter);
        float3 lit=atmosphere(rd,dist,layer/alpha,jitter);
        endT=0;
        return lerp(background,lit,alpha);
    }
    return color;
}
