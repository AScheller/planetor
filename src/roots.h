#pragma once
// Only the visible woody skeleton gets geometry. Fine roots contribute to
// resource uptake via the footprint in growth.h, without allocating meshes.
struct RootSpan {float4 base,biology,startAxis,endAxis;};
static_assert(sizeof(RootSpan)==sizeof(Tree)*2);
struct RootStand {
    V anchor;
    std::vector<RootSpan> segments;
    uint64_t revision;
    float age;
};
RootStand exposedRoots(Camera eye,Settings s,Catchment soil,std::vector<Tree> sites,uint64_t revision){
    RootStand out{eye.up,{},revision,s.standAge};
    out.segments.reserve(sites.size()*48);
    for(auto tree:sites){
        auto bio=tree.biology;
        float age=std::max(0.f,s.standAge-42*powf(1-bio.x,3));
        float maturity=development(age,bio.y,s.growthRate);
        float height=maturity*tree.base.w;
        if(height<1.6f)continue;
        V anchor=eye.up*R+V{tree.base.x,tree.base.y,tree.base.z};
        V n=anchor.unit(),u=n.cross(abs(n.y)<.8?V{0,1,0}:V{1,0,0}).unit(),v=n.cross(u);
        float basal=height*(.0063f+.0074f*maturity)*s.rootGirth;
        float length=clamp(height*.185f,1.f,5.6f)*s.rootReach;
        auto sample=[&](V d){return soil?soil->sample(d):float4{};};
        auto position=[&](V d,float radius,float t){
            auto water=sample(d);
            auto bed=inland(s,d,s.height(d));
            double exposed=std::min(.17f,std::max(0.f,-water.x)*s.rootExpose);
            double burial=t*(s.rootDepth-exposed*(1-t))+.27*smoothstep(.72f,1,t);
            double crest=radius*(.26-.84*t);
            return (d-eye.up)*R+d*(bed.bed+water.x+crest-burial);
        };
        // Adjacent spans use the same end frame and radius. This welds
        // their rings and keeps longitudinal bark grooves continuous.
        auto segment=[&](V a,V b,float r,float r1,int previous){
            if(out.segments.size()>=32768)return -1;
            V dir=(b-a).unit();
            V start=dir;
            float distance=0;
            if(previous>=0){
                auto& last=out.segments[previous];
                auto f=last.endAxis;
                start=(V{f.x,f.y,f.z}+dir).unit();
                last.endAxis=pack(start,f.w);
                distance=f.w;
            }
            int id=int(out.segments.size());
            out.segments.push_back({pack(a,r),pack(b,r1),pack(start,distance),pack(dir,float(distance+(b-a).len()))});
            return id;
        };
        uint32_t seed=uint32_t(bio.x*65536);
        auto rand01=[&](){seed=mix32(seed+89);return float(seed&65535)/65535;};
        int count=int(5+3*rand01());
        for(int k=0;k<count;k++){
            double angle=6.283185*(bio.x+k/double(count))+.31*(rand01()-.5);
            V forward=u*cos(angle)+v*sin(angle);
            double stride=length*(.6+.6*rand01())/7;
            V d=n;
            float width=basal*(.37f+.44f*rand01()),r=width;
            V prev=position(n,r,0);
            int last=-1;
            for(int step=1;step<=7;step++){
                float t=step/7.f;
                V side=n.cross(forward);
                float diff=sample((d+side*(4/R)).unit()).y-sample((d-side*(4/R)).unit()).y;
                forward=(forward+side*(.88*(rand01()-.5)+s.rootWater*diff)).unit();
                d=(d+forward*(stride/R)).unit();
                float radius=width*(1-.96f*t);
                V end=position(d,radius,t);
                last=segment(prev,end,r,radius,last);
                if((step==2||step==4)&&rand01()<s.rootSplit){
                    V fork=(forward*.65+side*(rand01()<.5?1.:-1.)).unit();
                    V branch=d,a=end;int twig=-1;
                    for(int i=1;i<=3;i++){
                        branch=(branch+fork*(stride*.82/R)).unit();
                        float thick=radius*(.53f-i*.16f);
                        V b=position(branch,thick,t+(1-t)*i/3.f);
                        twig=segment(a,b,thick+radius*.16f,thick,twig);
                        a=b;fork=(fork+forward*(.31*rand01())).unit();
                    }
                }
                prev=end;r=radius;
            }
        }
    }
    return out;
}
RootStand rootStand{};
std::future<RootStand> pendingRoots;
void drainRoots(){
    if(pendingRoots.valid())pendingRoots.get();
    rootStand={};
}
void updateRoots(uint64_t revision){
    if(pendingRoots.valid()&&(!streaming||pendingRoots.wait_for(std::chrono::seconds(0))==std::future_status::ready)){
        auto done=pendingRoots.get();
        if(done.revision==revision)rootStand=std::move(done);
    }
    if(world.rootRange<=0||trees.empty()||cam.alt-cam.ground>world.rootRange+6){
        rootStand={};return;
    }
    Settings growing=world;
    growing.standAge=std::max(0.f,world.standAge-climate::at(cam.up,cam.ground).dormant);
    if(pendingRoots.valid()||(rootStand.revision==revision&&(cam.up-rootStand.anchor).len()*R<6&&
        abs(rootStand.age-growing.standAge)<2))return;
    V offset=(forestOrigin-cam.up)*R;
    std::vector<Tree> nearby;
    for(const auto& site:trees){
        auto a=site.base;
        V p=offset+V{a.x,a.y,a.z};
        if((p-cam.up*cam.ground).len()<=world.rootRange+10)nearby.push_back({pack(p,a.w),site.biology});
    }
    if(streaming)pendingRoots=std::async(std::launch::async,exposedRoots,cam,growing,basin,std::move(nearby),revision);
    else rootStand=exposedRoots(cam,growing,basin,std::move(nearby),revision);
}
