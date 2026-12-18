#pragma once
#include <iomanip>

// Each air column covers 8 x 8 drainage nodes. Fluxes transported between
// columns are multiplied by cell area before mixing, including at face edges.
namespace climate {
constexpr int N=32, cells=6*N*N;
constexpr double stepHours=1./12;
constexpr float heights[]={0,1300,2900,5100};
int region(int node){
    return node/faceCells*N*N+((node/riverN)%riverN)/8*N+node%riverN/8;
}
int adjacent(int f,int x,int y){
    if(x>=0&&x<N&&y>=0&&y<N)return f*N*N+y*N+x;
    return region(nodeAt(cubeDirection(f,x*8+4,y*8+4)));
}
struct Stores {
    float gas=0,liquid=0,soil=0,aquifer=0,channel=0,lake=0;
    float snow[4]{};
    float rain=0,evap=0,melt=0,dormant=0;
};
struct Cell {
    V center{};
    float area=0,ocean=0,pond=0,latitude=0,meanH=0,climate=0;
    float weights[4]{};
    int air[2]{};
    float rate[2]{};
    std::vector<std::pair<int,float>> drains;
};
struct Snapshot {
    double hours=0,remaining=0,sea=0;
    std::vector<Stores> state=std::vector<Stores>(cells);
};
struct Conditions {
    float dormant=0,ocean=0,variation=0,temp=0,cover=0,frozen=0,rain=0,evap=0,soil=0,river=0,lake=0,sea=0,melt=0;
    float4 snow{};
};
float capacity(float temp){return 15.f*expf(.063f*clamp(temp,-35.f,42.f));}
float band(float h,int i){
    if(h<heights[i])return i==0?1.f:clamp((h-heights[i-1])/(heights[i]-heights[i-1]),0.f,1.f);
    return i==3?1.f:clamp((heights[i+1]-h)/(heights[i+1]-heights[i]),0.f,1.f);
}
float packDepth(float4 snow,float h){
    return snow.x*band(h,0)+snow.y*band(h,1)+snow.z*band(h,2)+snow.w*band(h,3);
}
struct Cycle {
    Snapshot data;
    std::vector<Cell> grid=std::vector<Cell>(cells);
    std::vector<Stores> incoming=std::vector<Stores>(cells);
    Atlas graph;
    float oceanArea=1,lastBearing=-1;
    uint64_t revision=0;
    void wind(const Settings& s){
        lastBearing=s.bearing;
        for(int i=0;i<cells;i++){
            int f=i/(N*N),x=i%N,y=i/N%N;
            V d=cubeDirection(f,x*8+4,y*8+4);
            V e=d.cross({0,1,0}).unit();
            V dir=e*sin(rad*s.bearing)+e.cross(d)*cos(rad*s.bearing);
            auto& g=grid[i];
            for(int j=0;j<2;j++){
                V delta=cubeDirection(f,x*8+4+(!j?8:0),y*8+4+(j?8:0))-d;
                double projected=dir.dot(delta.unit());
                int sign=projected>0?1:-1;
                g.air[j]=adjacent(f,x+(!j?sign:0),y+(j?sign:0));
                g.rate[j]=float(abs(projected)*3600/(R*delta.len()));
            }
        }
    }
    void configure(const Settings& s){
        if(!s.network||s.network==graph)return;
        graph=s.network;
        grid.assign(cells,Cell{});
        oceanArea=0;
        for(int k=0;k<worldCells;k++){
            int id=region(k);
            auto& g=grid[id];
            const auto& d=graph->graph[k];
            V n=nodeDirection(k);
            double a=std::max({abs(n.x),abs(n.y),abs(n.z)});
            float w=float(a*a*a);
            g.area+=w;g.meanH+=std::max(0.f,d.ground)*w;
            if(d.ground<=0){g.ocean+=w;oceanArea+=w;continue;}
            if(d.spill-d.ground>24)g.pond+=.21f*w;
            for(int b=0;b<4;b++)g.weights[b]+=w*band(d.ground,b);
            int next=d.downstream;
            if(next<0)continue;
            int dest=graph->graph[next].ground<=0?-1:region(next);
            if(dest==id)continue;
            auto edge=std::find_if(g.drains.begin(),g.drains.end(),[&](auto v){return v.first==dest;});
            if(edge==g.drains.end())g.drains.emplace_back(dest,d.flow);
            else edge->second+=d.flow;
        }
        for(int i=0;i<cells;i++){
            auto& g=grid[i];
            V d=cubeDirection(i/(N*N),(i%N)*8+4,(i/N%N)*8+4);
            g.center=d;g.latitude=float(d.y);g.climate=field(f3(d)*8.34f).y;
            g.ocean/=g.area;g.pond/=g.area;g.meanH/=g.area;
            for(auto& k:g.weights)k/=g.area;
            float total=0;
            for(auto v:g.drains)total+=v.second;
            if(total>0)for(auto& v:g.drains)v.second/=total;
        }
        oceanArea=std::max(1.f,oceanArea);wind(s);++revision;
    }
    void reset(const Settings& s){
        configure(s);data=Snapshot{};
        auto sun=seasons::solar(s,0);
        for(int i=0;i<cells;i++){
            auto& g=grid[i];auto& r=data.state[i];
            float wet=seasons::moisture(s,g.latitude,g.climate);
            float temp=seasons::temp(s,sun,g.center,g.ocean)-g.meanH*.001f*s.lapse;
            float rh=clamp(s.vapor+g.climate*.28f+wet,.12f,1.55f);
            r.gas=capacity(temp)*rh;
            r.liquid=std::max(0.f,s.clouds*s.clouds*2.35f+s.clouds*.76f*g.climate);
            r.soil=s.soilCapacity*(1-g.ocean)*clamp(.53f+s.humidity+wet,.04f,.97f);
            r.aquifer=14*(1-g.ocean);r.channel=2.2f*(1-g.ocean);r.lake=5*(1-g.ocean);
        }
        ++revision;
    }
    double mass()const{
        double total=data.sea;
        for(int i=0;i<cells;i++){
            auto& r=data.state[i];auto& g=grid[i];
            double m=double(r.gas)+r.liquid+r.soil+r.aquifer+r.channel+r.lake;
            for(int b=0;b<4;b++)m+=r.snow[b]*g.weights[b];
            total+=m*g.area;
        }
        return total;
    }
    void step(const Settings& s){
        if(lastBearing!=s.bearing)wind(s);
        constexpr float dt=float(stepHours);
        std::fill(incoming.begin(),incoming.end(),Stores{});
        auto sun=seasons::solar(s,data.hours+stepHours*.5);
        for(int i=0;i<cells;i++){
            auto& r=data.state[i];const auto& g=grid[i];
            float land=std::max(0.f,1-g.ocean);
            float daylight=clamp(seasons::sunlight(s,sun,g.center)*s.power,0.f,1.4f);
            float wet=seasons::moisture(s,g.latitude,g.climate);
            float seaTemp=seasons::temp(s,sun,g.center,g.ocean),temp=seaTemp-s.lapse*.001f*g.meanH;
            float cap=capacity(temp);
            float deficit=clamp(1-r.gas/cap,0.f,1.f);
            float demand=s.evapRate*(.014f+daylight*.32f)*(.45f+.033f*s.wind)
                *clamp(.45f+.024f*temp,.05f,1.6f)*(.18f+deficit);
            float soilMax=land*s.soilCapacity;
            float green=s.solarMode>=.5f?smoothstep(s.budTemp-5,s.budTemp+6,temp):1;
            float soilEv=std::min(r.soil,dt*demand*land*std::min(1.f,r.soil/(soilMax+.001f))*(.54f+.44f*s.trees*green));
            float lakeEv=std::min(r.lake,dt*demand*g.pond);
            float oceanEv=dt*demand*g.ocean;
            r.soil-=soilEv;r.lake-=lakeEv;
            r.evap=(soilEv+lakeEv+oceanEv)/dt;
            // Moist inflow represents exchange with the marine boundary
            // layer. Debit or credit the ocean reservoir for every transfer.
            float exchange=dt*(cap*std::max(.08f,s.vapor+.23f*g.climate+wet)-r.gas)*s.evapRate*(.031f+.0035f*s.wind);
            exchange=std::max(-r.gas,exchange);
            r.gas+=exchange+dt*r.evap;
            data.sea-=double(exchange+oceanEv)*g.area;
            float saturation=cap*(1-.16f*s.clouds);
            float condensed=std::max(0.f,r.gas-saturation)*std::min(1.f,dt*1.35f*s.condense);
            float disperse=std::min(r.liquid,dt*deficit*.65f);
            r.gas+=disperse-condensed;r.liquid+=condensed-disperse;
            float precip=std::max(0.f,r.liquid-.65f)*std::min(1.f,dt*.57f*s.precipRate);
            r.liquid-=precip;r.rain=precip/dt;
            data.sea+=double(precip*g.ocean)*g.area;
            float water=0;r.melt=0;
            for(int b=0;b<4;b++){
                float degrees=seaTemp-s.lapse*heights[b]*.001f;
                float snow=precip*(1-smoothstep(s.freezeAt-1.6f,s.freezeAt+1.6f,degrees));
                r.snow[b]+=snow;
                float melt=std::min(r.snow[b],s.meltRate*dt/24*std::max(0.f,degrees)*(.54f+daylight));
                r.snow[b]-=melt;
                r.melt+=melt*g.weights[b]/dt;
                water+=(precip-snow+melt)*g.weights[b];
            }
            float absorb=std::min(std::max(0.f,soilMax-r.soil),water*std::min(.99f,.37f+s.infiltration*1.9f));
            r.soil+=absorb;
            float overflow=std::max(0.f,r.soil-soilMax);
            r.soil-=overflow;
            float drain=std::max(0.f,r.soil-.62f*soilMax)*dt*.09f;
            r.soil-=drain;r.aquifer+=drain;
            float baseFlow=r.aquifer*dt/s.groundDelay;
            r.aquifer-=baseFlow;
            float runoff=water-absorb+overflow+baseFlow;
            float retained=runoff*clamp(.08f+g.pond*3,.08f,.78f);
            r.lake+=retained;
            float spill=r.lake*dt/s.lakeLag;r.lake-=spill;
            r.channel+=runoff-retained+spill;
            float routed=r.channel*dt/s.riverLag;
            if(!g.drains.empty()){
                r.channel-=routed;
                for(auto [dest,part]:g.drains){
                    float amount=routed*part*g.area;
                    if(dest<0)data.sea+=amount;
                    else incoming[dest].channel+=amount/grid[dest].area;
                }
            }
            for(int k=0;k<2;k++){
                float f=std::min(.35f,s.wind*dt*g.rate[k]);
                int dest=g.air[k];
                float vapor=f*r.gas,cloud=f*r.liquid;
                r.gas-=vapor;r.liquid-=cloud;
                incoming[dest].gas+=vapor*g.area/grid[dest].area;
                incoming[dest].liquid+=cloud*g.area/grid[dest].area;
            }
        }
        for(int i=0;i<cells;i++){
            auto& r=data.state[i];auto& mix=incoming[i];
            r.gas+=mix.gas;r.liquid+=mix.liquid;r.channel+=mix.channel;
        }
        data.hours+=stepHours;++revision;
    }
    void advance(const Settings& s,double hours,int maxSteps=100000){
        if(!graph)return;
        data.remaining+=hours;
        if(maxSteps<=3)data.remaining=std::min(data.remaining,maxSteps*stepHours);
        while(data.remaining+1.e-10>=stepHours&&maxSteps-->0){
            step(s);data.remaining=std::max(0.,data.remaining-stepHours);
        }
    }
    // Chronological stand age remains editable. Only newly grown wood
    // is limited by the local growing season, never the existing skeleton.
    void grow(const Settings& s,float years){
        if(!graph||s.solarMode<.5f||years<=0)return;
        auto sun=seasons::solar(s,data.hours+data.remaining);
        for(int i=0;i<cells;i++){
            const auto& g=grid[i];auto& row=data.state[i];
            float land=std::max(.04f,1-g.ocean);
            if(g.ocean>=.9999f)continue;
            float mean=g.meanH/land;
            float soil=saturate(row.soil/(land*s.soilCapacity));
            auto leaf=seasons::foliage(s,sun,g.center,mean,soil,g.climate,g.ocean);
            row.dormant+=years*.86f*(1-leaf.activity);
        }
    }
    Conditions sample(const Settings& s,V d,double altitude)const{
        Conditions out{};
        if(!graph)return out;
        int f=nodeAt(d)/faceCells;
        double v[]={d.x,d.y,d.z};
        auto xy=[&](int a){return (v[(f/2+a)%3]/abs(v[f/2])+1)*N*.5-.5;};
        double x=xy(1),y=xy(2);
        int ix=int(floor(x)),iy=int(floor(y));x-=ix;y-=iy;
        for(int j=0;j<2;j++)for(int k=0;k<2;k++){
            int i=adjacent(f,ix+k,iy+j);
            float w=float((k?x:1-x)*(j?y:1-y));
            auto& r=data.state[i];auto& g=grid[i];
            float land=std::max(.04f,1-g.ocean);
            out.dormant+=w*r.dormant;out.cover+=w*r.liquid;out.ocean+=w*g.ocean;out.variation+=w*g.climate;
            out.rain+=w*r.rain;out.evap+=w*r.evap;out.melt+=w*r.melt;
            out.soil+=w*clamp(r.soil/(s.soilCapacity*land),0.f,1.f);
            out.river+=w*clamp((r.channel-2.2f*(1-g.ocean))*.146f,-1.f,3.8f);
            out.lake+=w*clamp((r.lake-5.f*(1-g.ocean))*.063f,-1.2f,2.4f);
            out.snow=out.snow+float4{r.snow[0],r.snow[1],r.snow[2],r.snow[3]}*w;
        }
        out.cover=clamp(s.clouds*.65f+.55f*out.cover/(out.cover+.83f),0.f,1.f);
        out.temp=seasons::temp(s,seasons::solar(s,data.hours+data.remaining),d,out.ocean)-s.lapse*.001f*float(altitude);
        out.frozen=1-smoothstep(s.freezeAt-1.6f,s.freezeAt+1.6f,out.temp);
        out.river*=s.levelGain;out.lake*=s.levelGain;
        double longitude=atan2(d.x,-d.z);
        out.sea=float(data.sea/oceanArea*.001+s.tideRange*.5*(1-d.y*d.y)*sin(data.hours*6.28318530718/12.42+longitude*2));
        return out;
    }
};
Cycle system;
bool resetNeeded=true;
void sync(){
    if(!world.network)return;
    if(resetNeeded||system.graph!=world.network){
        system.reset(world);resetNeeded=false;
    }
}
seasons::Sun sky(){return seasons::solar(world,system.data.hours+system.data.remaining);}
seasons::Canopy canopy(V n,float h,const Conditions& c){
    return seasons::foliage(world,sky(),n,h,c.soil,c.variation,c.ocean);
}
Conditions at(V n,double h){return system.sample(world,n,h);}
float stage(const Conditions& c,const FreshWater& bed){
    return std::max(c.sea,bed.stage+(bed.flow>0?c.river:c.lake));
}
}
