#pragma once
// Planet-fixed cube coordinates. Each output cell depends on a finite upstream
// neighborhood, so two independently solved windows agree in the overlap.
constexpr int basinWidth=256;
constexpr double basinPitch=16.;
using BasinKey=std::array<float,24>;
BasinKey basinKey(const Settings& s){
    return {s.sea,s.relief,s.scale,s.warp,s.ridges,s.erosion,s.rugged,
        s.rainfall,s.stormSteps,s.infiltration,s.evaporation,s.erodibility,s.carry,s.settling,s.incision,
        s.sourceArea,s.runoffScale,s.riverWidth,s.meander,s.bankWidth,s.lakeSize,s.lakeMin,s.rootGrip,s.trees};
}
struct BasinFrame {
    V normal,u,v;
    int x,y;
    V offset(V d)const{
        double k=d.dot(normal);
        if(k<.45)return {10000000.,10000000.,0};
        return {d.dot(u)*R/(k*basinPitch)-x,d.dot(v)*R/(k*basinPitch)-y,0};
    }
    V direction(int i,int j)const{
        return (normal*R+u*((x+i)*basinPitch)+v*((y+j)*basinPitch)).unit();
    }
    static BasinFrame around(V d){
        V axes[]={{1,0,0},{0,1,0},{0,0,1}};
        int f=abs(d.x)>abs(d.y)?(abs(d.x)>abs(d.z)?0:2):(abs(d.y)>abs(d.z)?1:2);
        BasinFrame b{axes[f]*(d.dot(axes[f])<0?-1.:1.),axes[(f+1)%3],axes[(f+2)%3],0,0};
        V p=b.offset(d);
        b.x=int(round(p.x/48))*48;b.y=int(round(p.y/48))*48;
        return b;
    }
};
struct Basin {
    BasinFrame frame;
    BasinKey key;
    uint32_t seed;
    Atlas atlas;
    // Bed displacement in metres, root-zone moisture, accumulated flow, deposition.
    std::vector<float4> cells;
    std::vector<float> grade;
    // Keep source elevations for the next window, including its halo.
    std::vector<float> raw;
    int rawWidth=0;
    double eroded=0,deposited=0,suspended=0;
    float slope(V d)const{
        V p=frame.offset(d);
        if(abs(p.x)>=125||abs(p.y)>=125)return 0;
        return grade[int(p.x+128.5)+256*int(p.y+128.5)];
    }
    float4 sample(V d)const{
        V p=frame.offset(d);
        if(abs(p.x)>=126||abs(p.y)>=126)return {};
        double x=p.x+128,y=p.y+128;
        int idx=int(x)+256*int(y);
        float a=float(x-int(x)),b=float(y-int(y));
        auto row=[&](int i){return cells[i]*(1-a)+cells[i+1]*a;};
        return (row(idx)*(1-b)+row(idx+256)*b)*(1-smoothstep(112,126,float(std::max(abs(p.x),abs(p.y)))));
    }
};
using Catchment=std::shared_ptr<const Basin>;
struct SoilCell {
    float base=0,bed=0,shore=0,grip=0,water=0,load=0,soaked=0,flow=0,eroded=0,settled=0;
};
Catchment solveBasin(BasinFrame frame,Settings s,Catchment previous={}){
    int steps=int(round(s.stormSteps)),pad=2*steps+2,w=basinWidth+2*pad;
    auto result=std::make_shared<Basin>();
    result->atlas=s.network;result->frame=frame;result->key=basinKey(s);result->seed=s.seed;
    result->cells.resize(basinWidth*basinWidth);result->grade.resize(basinWidth*basinWidth);
    std::vector<SoilCell> soil(w*w);
    std::vector<float> head(w*w),incoming(w*w),transport(w*w);
    result->rawWidth=w;result->raw.resize(w*w);
    bool reuse=previous&&frame.normal.dot(previous->frame.normal)>.99&&previous->seed==s.seed
        &&std::equal(result->key.begin(),result->key.begin()+7,previous->key.begin());
    for(int y=0;y<w;y++)for(int x=0;x<w;x++){
        auto& c=soil[y*w+x];
        bool hit=false;
        if(reuse){
            int span=previous->rawWidth;
            int u=x+frame.x-previous->frame.x+(span-w)/2;
            int v=y+frame.y-previous->frame.y+(span-w)/2;
            if(u>=0&&v>=0&&u<span&&v<span){
                c.base=previous->raw[v*span+u];hit=true;
            }
        }
        V dir=frame.direction(x-pad-128,y-pad-128);
        if(!hit)c.base=s.height(dir);
        result->raw[y*w+x]=c.base;
        auto surface=inland(s,dir,c.base);
        c.base=std::max(surface.bed,surface.stage);
        c.shore=surface.wet;
        if(c.shore>0&&surface.bed>surface.stage){
            float grove=field(f3(dir)*26891.f).z;
            c.grip=s.rootGrip*s.trees*c.shore*smoothstep(-.4f,.3f,grove);
        }
    }
    // A storm step represents a geomorphic interval. Route the water and its
    // suspended load together. Read a frozen hydraulic head, never in-place
    // downstream heights. Each step can propagate information by two cells.
    int offsets[]={-w-1,-w,-w+1,-1,1,w-1,w,w+1};
    float inverse[]={.70710678f,1,.70710678f,1,1,.70710678f,1,.70710678f};
    std::vector<float> lengths(w*w);
    for(int y=0;y<w;y++)for(int x=0;x<w;x++){
        double u=(frame.x+x-pad-128)*basinPitch/R,v=(frame.y+y-pad-128)*basinPitch/R;
        lengths[y*w+x]=float(basinPitch*pow(1+u*u+v*v,-.75));
    }
    for(int t=0;t<steps;t++){
        for(int i=0;i<w*w;i++){
            auto& c=soil[i];
            c.water+=c.base>0?s.rainfall*.001f:0;
            float absorbed=c.water*s.infiltration;
            c.soaked=c.soaked*(1-s.evaporation*.26f)+absorbed;
            c.water=(c.water-absorbed)*(1-s.evaporation);
            head[i]=c.base+c.bed+c.water;
            incoming[i]=transport[i]=0;
        }
        for(int y=1;y<w-1;y++)for(int i=y*w+1;i<(y+1)*w-1;i++){
            auto& c=soil[i];
            float weights[8],sum=0,steepest=0;
            for(int j=0;j<8;j++){
                float drop=std::max(0.f,head[i]-head[i+offsets[j]])*inverse[j];
                steepest=std::max(steepest,drop);
                weights[j]=drop*drop*drop;
                sum+=weights[j];
            }
            float slope=steepest/lengths[i];
            float flux=std::min(c.water*.91f,steepest*.45f);
            if(c.base<=0)flux=0;
            c.flow+=flux;
            // Accelerated stream power, limited by the drop to the next cell.
            float capacity=s.carry*flux*sqrtf(std::min(2.f,slope))*7.f*s.incision;
            float pickup=std::min(steepest*.21f,std::max(0.f,capacity-c.load)*s.erodibility*(1-c.grip));
            pickup=std::min(pickup,std::max(0.f,18+c.bed));
            float settling=std::max(0.f,c.load-capacity)*s.settling;
            if(c.base<=0)settling=c.load;
            c.bed+=settling-pickup;c.load+=pickup-settling;
            c.eroded+=pickup;c.settled+=settling;
            if(sum<=1e-20f||flux<=0)continue;
            float moved=c.load*(flux/c.water);
            c.water-=flux;c.load-=moved;
            float inv=1/sum;
            for(int j=0;j<8;j++){
                int k=i+offsets[j];
                float share=weights[j]*inv;
                incoming[k]+=share*flux;
                transport[k]+=share*moved;
            }
        }
        for(int i=0;i<w*w;i++){
            soil[i].water+=incoming[i];soil[i].load+=transport[i];
        }
    }
    for(auto& c:soil){
        result->eroded+=c.eroded;result->deposited+=c.settled;result->suspended+=c.load;
    }
    for(int y=0;y<256;y++)for(int x=0;x<256;x++){
        auto& c=soil[(y+pad)*w+x+pad];
        int i=(y+pad)*w+x+pad;
        auto height=[&](int k){return soil[k].base+soil[k].bed;};
        result->grade[y*256+x]=hypotf(height(i+1)-height(i-1),height(i+w)-height(i-w))/(2*lengths[i]);
        float water=c.soaked+.33f*c.water+.103f*c.shore;
        // Scale accumulated flux by total rain to distinguish converging
        // channels from a wet hillslope even in a prolonged storm.
        float reference=.08f+steps*s.rainfall*.0045f;
        result->cells[y*256+x]={c.bed,water/(water+.086f),c.flow/(c.flow+reference),c.settled/(c.settled+.22f)};
    }
    return result;
}
Catchment basin;
std::future<Catchment> pendingBasin;
uint64_t basinVersion=0;
void drainBasin(){
    if(pendingBasin.valid())pendingBasin.get();
    basin.reset();++basinVersion;
}
float bedChange(V n){
    return basin?basin->sample(n).x:0;
}
bool updateBasin(V n,double alt){
    auto key=basinKey(world);
    auto matches=[&](const Catchment& p){return p&&p->atlas==world.network&&p->key==key&&p->seed==world.seed;};
    auto publish=[](Catchment p){
        bool edit=!basin||!p||basin->atlas!=p->atlas||basin->key!=p->key||basin->frame.normal.dot(p->frame.normal)<.99;
        basin=std::move(p);++basinVersion;
        if(edit)refreshForest=true;
    };
    bool enabled=alt<14000&&world.stormSteps>=.5f&&world.rainfall>0;
    if(pendingBasin.valid()&&(!streaming||pendingBasin.wait_for(std::chrono::seconds(0))==std::future_status::ready)){
        auto next=pendingBasin.get();
        if(enabled&&matches(next)&&next->frame.offset(n).len()<110)publish(std::move(next));
    }
    if(!enabled){
        if(basin)publish({});
        return false;
    }
    V p=basin?basin->frame.offset(n):V{1e8,0,0};
    BasinFrame wanted=BasinFrame::around(n);
    bool sameFace=basin&&wanted.normal.dot(basin->frame.normal)>.99;
    if(matches(basin)&&sameFace&&std::max(abs(p.x),abs(p.y))<=32)return true;
    if(!streaming)publish(solveBasin(wanted,world,basin));
    else if(!pendingBasin.valid())pendingBasin=std::async(std::launch::async,solveBasin,wanted,world,basin);
    return bool(basin);
}
