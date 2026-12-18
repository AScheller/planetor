#pragma once
#include <filesystem>
#include <fstream>
#include <queue>
#include <bit>
#include <numeric>
#include <tuple>

// A directed acyclic drainage graph on all six faces. Heights in metres,
// discharge in equivalent square kilometres of contributing catchment area.
constexpr int riverN=256,faceCells=riverN*riverN,worldCells=6*faceCells;
struct Drain {
    float ground,spill,flow;
    int downstream;
};
struct Reach {float4 start,finish,water;};
static_assert(sizeof(Drain)==16&&sizeof(Reach)==48);
using ReliefKey=std::array<uint32_t,8>;
ReliefKey reliefKey(const Settings& s){
    auto bits=[](float v){return std::bit_cast<uint32_t>(v);};
    return {s.seed,bits(s.sea),bits(s.relief),bits(s.scale),bits(s.warp),bits(s.ridges),bits(s.erosion),bits(s.rugged)};
}
uint64_t digest(const void* ptr,size_t n){
    uint64_t value=14695981039346656037ull;
    auto data=static_cast<const unsigned char*>(ptr);
    for(size_t i=0;i<n;++i)value=(value^data[i])*1099511628211ull;
    return value;
}
V cubeDirection(int face,int x,int y){
    double a=(2.*x+1)/riverN-1,b=(2.*y+1)/riverN-1,c=face%2?-1:1;
    return (face<2?V{c,a,b}:face<4?V{b,c,a}:V{a,b,c}).unit();
}
V nodeDirection(int i){return cubeDirection(i/faceCells,i%riverN,(i/riverN)%riverN);}
int nodeAt(V d){
    int f=abs(d.x)>abs(d.y)?(abs(d.x)>abs(d.z)?0:2):(abs(d.y)>abs(d.z)?1:2);
    double v[]={d.x,d.y,d.z};
    auto index=[&](int a){return clamp(int((1+v[a%3]/abs(v[f]))*(riverN/2)),0,riverN-1);};
    return (f*2+(v[f]<0))*faceCells+index(f+2)*riverN+index(f+1);
}
int neighbor(int cell,int dx,int dy){
    int x=cell%riverN+dx,y=(cell/riverN)%riverN+dy,face=cell/faceCells;
    if(x>=0&&x<riverN&&y>=0&&y<riverN)return cell+dy*riverN+dx;
    return nodeAt(cubeDirection(face,x,y));
}
struct Network {
    ReliefKey key;
    std::vector<Drain> graph;
    std::vector<uint32_t> bins;
    std::vector<Reach> reaches;
    bool fromDisk=false,saved=false;
    int outlets=0,wetNodes=0;
    std::filesystem::path file;
    void route(const Settings& s){
        graph.resize(worldCells);
        auto evaluate=[&](int first,int end){
            for(int i=first;i<end;i++){
                V n=nodeDirection(i);
                float h=s.height(n);
                double l=std::max({abs(n.x),abs(n.y),abs(n.z)});
                double km=2.*R/(1000*riverN);
                float climate=clamp(.97f+.58f*field(f3(n)*6.28f).x-.27f*float(abs(n.y)),.23f,1.8f);
                graph[i]={h,std::max(0.f,h),h>0?float(km*km*l*l*l)*climate:0.f,h<=0?-1:-2};
            }
        };
        std::future<void> workers[3];
        int block=worldCells/4;
        for(int i=0;i<3;i++)workers[i]=std::async(std::launch::async,evaluate,i*block,(i+1)*block);
        evaluate(3*block,worldCells);
        for(auto& task:workers)task.get();
        // Priority flood starts at ocean cells. Each parent has already
        // been removed from the heap, including on flat lake spill paths.
        // At equal spill height spread outward from the outlet instead of
        // sorting a whole lake by cube-face memory address. Prefer deep
        // parts of the old valley and short crossings on flooded flats.
        using Entry=std::tuple<float,float,int>;
        std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> todo;
        for(int i=0;i<worldCells;i++)if(graph[i].ground<=0){
            for(auto delta:std::array<std::pair<int,int>,4>{{{1,0},{0,1},{-1,0},{0,-1}}})
                if(graph[neighbor(i,delta.first,delta.second)].ground>0){todo.emplace(0.f,0.f,i);break;}
        }
        if(todo.empty()){
            int k=int(std::min_element(graph.begin(),graph.end(),[](auto& a,auto& b){return a.ground<b.ground;})-graph.begin());
            graph[k].downstream=-1;todo.emplace(graph[k].spill,0.f,k);
        }
        std::vector<int> order;
        while(!todo.empty()){
            auto [level,cost,u]=todo.top();todo.pop();
            order.push_back(u);
            for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){
                int k=neighbor(u,i,j);
                auto& node=graph[k];
                if(node.downstream!=-2)continue;
                node.downstream=u;
                node.spill=std::max(level,node.ground);
                float crossing=(i*j==0?1.f:1.41f)*(.93f+.14f*(mix32(k^s.seed)&255)/255);
                float resistance=1/(1+.002f*(node.spill-node.ground));
                todo.emplace(node.spill,node.spill>level?0.f:cost+crossing*resistance,k);
            }
        }
        for(auto it=order.rbegin();it!=order.rend();++it){
            auto& cell=graph[*it];
            if(cell.downstream>=0)graph[cell.downstream].flow+=cell.flow;
        }
    }
    void index(){
        // Compressed sparse spatial lookup for both CPU placement and GPU
        // tile baking. No full-planet scan during navigation.
        std::vector<std::pair<uint32_t,uint32_t>> ids;
        for(int i=0;i<worldCells;i++){
            const auto& d=graph[i];
            if(d.downstream<0){if(d.flow>0)++outlets;continue;}
            if(d.flow<899&&d.spill-d.ground<3)continue;
            int dest=d.downstream;
            V a=nodeDirection(i),b=nodeDirection(dest);
            float sink=d.spill-d.ground;
            if(sink>=24)++wetNodes;
            uint32_t id=uint32_t(reaches.size());
            reaches.push_back({pack(a,d.spill),pack(b,graph[dest].spill),
                {d.flow,sink,float(mix32(i^key[0])&65535)*.00009587f,float((a-b).len()*R)}});
            std::array<int,50> included{};
            int count=0;
            for(int anchor:{i,dest}){
                int r=anchor==i&&sink>=3?2:1;
                for(int y=-r;y<=r;y++)for(int x=-r;x<=r;x++){
                    int k=neighbor(anchor,x,y);
                    if(std::find(included.begin(),included.begin()+count,k)!=included.begin()+count)continue;
                    included[count++]=k;ids.emplace_back(k,id);
                }
            }
        }
        bins.resize(worldCells+1+ids.size());
        for(auto [k,id]:ids)++bins[k+1];
        bins[0]=worldCells+1;
        std::partial_sum(bins.begin(),bins.begin()+worldCells+1,bins.begin());
        std::vector<uint32_t> cursor(bins.begin(),bins.begin()+worldCells);
        for(auto [k,id]:ids)bins[cursor[k]++]=id;
        if(reaches.empty())reaches.push_back({});
    }
    bool read(){
        std::ifstream in(file,std::ios::binary);
        ReliefKey check{};uint64_t checksum=0;
        if(!in.read((char*)&check,sizeof(check))||check!=key||!in.read((char*)&checksum,8))return false;
        graph.resize(worldCells);
        if(!in.read((char*)graph.data(),worldCells*sizeof(Drain))||checksum!=digest(graph.data(),worldCells*sizeof(Drain)))return false;
        for(const auto& d:graph)if(d.downstream< -1||d.downstream>=worldCells||!std::isfinite(d.spill+d.ground+d.flow))return false;
        return true;
    }
    void save(){
        std::error_code ec;
        std::filesystem::create_directories(file.parent_path(),ec);
        auto temp=file;temp+=".tmp";
        std::ofstream out(temp,std::ios::binary|std::ios::trunc);
        auto checksum=digest(graph.data(),worldCells*sizeof(Drain));
        out.write((char*)&key,sizeof(key));out.write((char*)&checksum,8);
        out.write((char*)graph.data(),worldCells*sizeof(Drain));
        out.close();if(!out)return;
        std::filesystem::rename(temp,file,ec);
        saved=!ec;
    }
};
using Atlas=std::shared_ptr<const Network>;
Atlas buildNetwork(Settings s,std::filesystem::path folder="Worlds"){
    auto net=std::make_shared<Network>();
    net->key=reliefKey(s);
    net->file=folder/("drain-v2-"+std::to_string(s.seed)+"-"+std::to_string(digest(&net->key,sizeof(net->key)))+".bin");
    if(net->read())net->fromDisk=net->saved=true;
    else{net->route(s);net->save();}
    net->index();
    return net;
}
Atlas latestNetwork;
std::future<Atlas> pendingNetwork;
void drainNetwork(){if(pendingNetwork.valid())latestNetwork=pendingNetwork.get();}
void ensureNetwork(){
    auto key=reliefKey(world);
    if(world.network&&world.network->key==key)return;
    if(pendingNetwork.valid()){
        if(streaming&&pendingNetwork.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
        drainNetwork();
    }
    if(!latestNetwork||latestNetwork->key!=key){
        if(streaming){
            pendingNetwork=std::async(std::launch::async,buildNetwork,world,std::filesystem::path("Worlds"));
            return;
        }
        latestNetwork=buildNetwork(world);
    }
    world.network=latestNetwork;refreshForest=true;
}
#include "../shaders/riverbed.hlsli"
FreshWater inland(const Settings& s,V n,float h){
    FreshWater best=blankBed(h);
    if(!s.network)return best;
    int i=nodeAt(n);
    const auto& bins=s.network->bins;
    for(uint32_t j=bins[i];j<bins[i+1];j++)
        best=channel(s,s.network->reaches[bins[j]],f3(n),h,best);
    return best;
}
