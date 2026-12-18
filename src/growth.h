#pragma once
#include "../shaders/growth.hlsli"
struct Seedling {
    V position{};
    float height=0,resource=0,priority=0;
    uint32_t seed=0;
};
float siteQuality(const Settings& s,float4 water,float slope,float h,float latitude){
    float moisture=clamp(.17f+.78f*water.y+.12f*water.w+s.humidity+s.liveSoil*.5f,0.f,1.f);
    float drought=(1-smoothstep(.04f,.59f,moisture))*(1-.74f*s.droughtTolerance);
    float drainage=1-.49f*smoothstep(.75f,1.f,water.y);
    // Species selection follows the long-term thermal belt. Daily cold
    // affects foliage and growth, without instantly shrinking mature wood.
    float temperature=s.solarMode>=.5f?s.airTemp-34*latitude*latitude-h*s.lapse*.001f:24-abs(latitude)*25-h*.0065f;
    float season=.24f+.76f*smoothstep(-7,9,temperature);
    float rooting=1-.86f*smoothstep(.32f,1.08f,slope);
    float topsoil=clamp(1+.36f*water.w+.24f*std::min(water.x,0.f),.24f,1.36f);
    return clamp((1-.83f*drought)*drainage*season*rooting*topsoil*s.fertility,.025f,1.5f);
}
Stand placeTrees(Camera camera,Settings settings,Catchment catchment){
    V n=camera.up;
    Stand out{n,{}};
    out.items.reserve(33000);
    auto frame=BasinFrame::around(n);
    V a=frame.normal,b=frame.u,c=frame.v;
    constexpr double spacing=8.;
    int X=int(n.dot(b)*R/(n.dot(a)*spacing)),Y=int(n.dot(c)*R/(n.dot(a)*spacing));
    constexpr int radius=112,width=radius*2+1;
    std::vector<Seedling> stand(width*width);
    // Establish a cohort from stable, jittered seed sites, including a two-cell
    // halo so a tree's competitors do not change when the player moves.
    for(int j=0;j<width;j++)for(int i=0;i<width;i++){
        int x=X+i-radius,y=Y+j-radius;
        uint32_t seed=mix32(mix32(x)^uint32_t(y)^settings.seed);
        if(float(seed&255)>=settings.trees*256)continue;
        V dir=(a*R+b*((x+((seed>>8)&255)/255.)*spacing)+c*((y+((seed>>16)&255)/255.)*spacing)).unit();
        V local=(dir-n)*R;
        if(local.dot(local)>880*880)continue;
        float density=field(f3(dir)*26891.f).z;
        if(density<settings.clearing*1.35f-.68f)continue;
        auto shore=inland(settings,dir,settings.height(dir));
        float h=shore.bed;
        if(h<=shore.stage+.6f)continue;
        auto water=catchment?catchment->sample(dir):float4{};
        // Approximate buried fine roots by a footprint. The outer taps
        // supply water on a dry patch with access to a nearby wet bank.
        if(catchment){
            double probe=4.5*settings.rootReach/R;
            float peak=water.y;
            for(V side:{b,c,b*(-1.),c*(-1.)})
                peak=std::max(peak,catchment->sample((dir+side*probe).unit()).y);
            water.y+=.43f*settings.rootWater*(peak-water.y);
        }
        water.y=std::max(water.y,shore.wet*.65f);
        float surface=h+water.x;
        if(surface<settings.sand*.6||surface>std::min(settings.treeLine,settings.snow-180.f)-abs(dir.y)*1150+density*160)continue;
        float slope=catchment?catchment->slope(dir):0;
        float quality=siteQuality(settings,water,slope,surface,float(dir.y));
        if(float(mix32(seed^113)>>24)>255*smoothstep(.025f,.44f,quality))continue;
        float potential=(14.f+float(seed>>24)*.046f+4*density)*settings.treeSize;
        float juvenile=float(mix32(seed^9861)&65535)/65535;
        potential*=.43f+.57f*smoothstep(.03f,.32f,juvenile);
        float rank=.44f+.55f*float(mix32(seed^619)&65535)/65536.f;
        stand[j*width+i]={local+dir*h,potential,quality,rank,seed};
    }
    V U=n.cross(abs(n.y)<.8?V{0,1,0}:V{1,0,0}).unit(),Vaxis=n.cross(U);
    for(int j=2;j<width-2;j++)for(int i=2;i<width-2;i++){
        const auto& tree=stand[j*width+i];
        if(!tree.height)continue;
        float shade=0,roots=0;
        V gap{};
        float leader=tree.height*tree.priority;
        for(int dy=-2;dy<=2;dy++)for(int dx=-2;dx<=2;dx++){
            if(!dx&&!dy)continue;
            const auto& other=stand[(j+dy)*width+i+dx];
            if(!other.height)continue;
            V d=other.position-tree.position;
            float d2=float(d.dot(d));
            if(d2>225)continue;
            float overlap=1-smoothstep(0,144,d2);
            float area=std::min(225.f,120*settings.rootReach*settings.rootReach);
            roots+=(1-smoothstep(0,area,d2))*.17f;
            float taller=smoothstep(-6,8,other.height*other.priority-leader);
            float blocked=overlap*(.16f+.84f*taller);
            shade+=blocked;
            gap=gap-d*(blocked/sqrtf(.1f+d2));
        }
        float light=1/(1+shade*(1.12f-.88f*settings.shadeTolerance));
        float uptake=tree.resource/(1+settings.competition*roots);
        float vigor=clamp(uptake*(.34f+.66f*light),.04f,1.5f);
        if(vigor<.14f&&float(mix32(tree.seed^305)>>24)/255>vigor*7.f)continue;
        float height=tree.height*(.65f+.35f*sqrtf(vigor));
        float angle=float(atan2(gap.dot(Vaxis),gap.dot(U)));
        float bend=float(std::min(1.,gap.len()))*.115f;
        // Never derive branch identity from growing height. Encode a stable
        // seed, vigor and the gap vector in the instance.
        float genetic=float(mix32(tree.seed^619)&65535)/65536.f;
        out.items.push_back({pack(tree.position,height),
            {genetic,vigor,float(cos(angle)*bend),float(sin(angle)*bend)}});
    }
    return out;
}
