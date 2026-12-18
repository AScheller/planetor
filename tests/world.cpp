#include "../src/world.h"
#include <iostream>
#include "../src/botany.h"

int main(){
    static_assert(R==6371000.);
    auto blades=botany::leafIndices();
    assert(blades.size()==botany::indicesPerShoot*botany::treeSprays);
    for(size_t i=0;i<blades.size();i+=3){
        unsigned a=blades[i],b=blades[i+1],c=blades[i+2];
        assert(a!=b&&b!=c&&a!=c);
        assert(a/botany::bladeStride==i/72&&a/21==b/21&&a/21==c/21);
    }
    auto code=botany::Compiler{}.compile(),copy=botany::Compiler{}.compile();
    assert(code.size()==botany::count);
    assert(digest(code.data(),code.size()*sizeof(botany::Strip))==digest(copy.data(),copy.size()*sizeof(botany::Strip)));
    for(auto& instr:code)for(float f:std::bit_cast<std::array<float,12>>(instr))assert(std::isfinite(f));
    std::cout<<"Compiled "<<code.size()<<" deterministic plant and rock instructions.\n";
    generate(1847);
    auto first=lattice;
    generate(9999);
    assert(first!=lattice);
    generate(1847);
    assert(first==lattice);
    auto idx=indices();
    assert(idx.size()==6*(grid+2)*(grid+2));
    assert(*std::max_element(idx.begin(),idx.end())<(grid+3)*(grid+3));
    world.clearance=.48f;cam.alt=-50;cam.update();
    assert(abs((cam.alt-cam.ground)-.48)<1e-5);
    world.clearance=1.25f;
    int maxDepth=0;
    size_t maxTiles=0;
    for(double lat:{-89.99,-45.,0.,35.26439,45.,89.99}){
        for(double lon:{-180.,-135.,-45.,0.,45.,135.,180.}){
            for(double height:{3.,100.,2000.,100000.,3000000.,15300000.}){
                cam={lat,lon,height,35.,height>500000?90.:7.};
                cam.update();
                assert(abs(cam.up.len()-1)<1e-10);
                assert(abs(cam.forward.dot(cam.right))<1e-10);
                assert(abs(cam.top.dot(cam.forward))<1e-10);
                assert(cam.alt>=cam.ground+double(world.clearance));
                float h=world.height(cam.up);
                assert(std::isfinite(h)&&h<=9100&&h>=-11000);
                world.quality=1.8f;
                selectTerrain(false);
                assert(!patches.empty()&&patches.size()<=maxPatches);
                maxTiles=std::max(maxTiles,patches.size());
                maxDepth=std::max(maxDepth,deepest);
            }
        }
    }
    assert(maxDepth>=19);
    // Extreme quality/FOV must back off gracefully without exceeding maxPatches.
    world.quality=12.f;world.fov=110.f;cam={24,19,2200,0,2};cam.update();
    selectTerrain(false);
    assert(!patches.empty()&&patches.size()<=maxPatches);
    world=Settings{};
    cam={0,0,10,0,0};cam.update();
    cam.travel(1000,0);cam.update();
    assert(abs(cam.lon*rad*(R+cam.alt)-1000)<1.);
    world=Settings{};
    cam={-28.60589209973,-33.89552246061,1100,149,14};
    cam.update();
    auto net=buildNetwork(world,"build/test-worlds");
    auto restored=buildNetwork(world,"build/test-worlds");
    assert(net->saved&&restored->fromDisk);
    assert(digest(net->graph.data(),worldCells*sizeof(Drain))==digest(restored->graph.data(),worldCells*sizeof(Drain)));
    int crossFace=0,channels=0;
    for(int i=0;i<worldCells;i++){
        assert(nodeAt(nodeDirection(i))==i);
        auto d=net->graph[i];
        if(d.downstream<0)continue;
        if(d.downstream/faceCells!=i/faceCells)++crossFace;
        if(d.flow>=world.sourceArea)++channels;
        auto& nextNode=net->graph[d.downstream];
        assert(d.spill>=nextNode.spill&&d.flow<=nextNode.flow);
        int n=i;
        for(int steps=0;n>=0;steps++){
            assert(steps<worldCells);
            n=net->graph[n].downstream;
        }
    }
    assert(crossFace>0&&channels>0&&net->wetNodes>0);
    std::cout<<channels<<" reaches, "<<crossFace<<" cross-face edges, "<<net->wetNodes<<" flooded cells, "<<net->outlets<<" outlets. Disk round trip passed.\n";
    {
        Settings s;s.startDay=172;s.startUTC=12;
        auto june=seasons::solar(s,0),dec=seasons::solar(s,183*24);
        assert(abs(june.direction.len()-1)<1.e-10&&june.direction.y>.39&&dec.direction.y<-.39);
        assert(june.daylight(75)==24&&dec.daylight(75)==0&&june.daylight(-75)==0);
        assert(abs(june.daylight(0)-12)<1e-8);
        assert(abs(june.local(90)-18)<.15);
        s.startDay=80;auto noon=seasons::solar(s,0);
        assert(noon.direction.z<-.99&&seasons::solar(s,12).direction.z>.99);
        assert(seasons::solar(s,-6).direction.x>.99);
        auto summer=seasons::foliage(s,june,V{.8,.6,0},600,.6f,0,0);
        auto winter=seasons::foliage(s,dec,V{.8,.6,0},600,.6f,0,0);
        assert(summer.leaf>.9&&winter.leaf<.1&&summer.activity>winter.activity);
        std::cout<<"Solar angles, hemispheres, equinox, polar day/night and leaf cycle passed.\n";
    }
    Settings routed=world;routed.network=restored;
    {
        climate::Cycle model;
        auto storm=routed;storm.vapor=1.28f;storm.clouds=.95f;storm.airTemp=5;
        model.reset(storm);
        model.grow(storm,5);
        auto bounds=std::minmax_element(model.data.state.begin(),model.data.state.end(),[](auto& a,auto& b){return a.dormant<b.dormant;});
        assert(bounds.second->dormant>3&&bounds.first->dormant<.5f);
        auto dry=storm;dry.zoneStrength=1;
        assert(seasons::moisture(dry,.46f,0)<0&&seasons::moisture(dry,0,0)>0);
        double initial=model.mass();
        model.advance(storm,12);
        double rain=0,evap=0,snow=0,melt=0;
        for(auto& row:model.data.state){
            rain+=row.rain;evap+=row.evap;snow+=row.snow[1];
            for(auto f:std::bit_cast<std::array<float,14>>(row))assert(f>=0&&std::isfinite(f));
        }
        assert(rain>0&&evap>0&&snow>0);
        auto before=model.sample(storm,{0,0,-1},0);
        storm.airTemp=32;storm.precipRate=0;
        model.advance(storm,2);
        for(auto& row:model.data.state){melt+=row.melt;assert(row.rain==0);}
        auto after=model.sample(storm,{0,0,-1},0);
        assert(melt>0&&before.sea!=after.sea);
        double error=abs(model.mass()-initial)/initial;
        std::cout<<"Water budget after 14h: relative error "<<error<<", rain, evaporation, snow, melt and tide active.\n";
        assert(error<1.e-5);

        // Use a prescribed humid subtropical storm for the stage comparison,
        // independent of the seasonal dry belt at this test site's latitude.
        storm.vapor=1.5f;storm.infiltration=.02f;storm.zoneStrength=0;
        storm.airTemp=29;storm.precipRate=2;storm.wind=0;storm.evapRate=0;
        model.reset(storm);
        model.advance(storm,4);
        double wetBudget=model.mass();
        for(auto& row:model.data.state)assert(row.evap==0);
        auto flood=model.sample(storm,cam.up,1000);
        storm.levelGain=0;
        auto flat=model.sample(storm,cam.up,1000);
        assert(flat.river==0&&flat.lake==0&&model.mass()==wetBudget&&flood.river>0&&flood.lake>0);
        auto state=model.data;
        model.advance(storm,.5);
        auto atOnce=model.data;
        model.data=state;
        for(int i=0;i<30;i++)model.advance(storm,1./60,3);
        assert(digest(atOnce.state.data(),climate::cells*sizeof(climate::Stores))==
               digest(model.data.state.data(),climate::cells*sizeof(climate::Stores)));
        storm.condense=0;storm.precipRate=0;
        model.reset(storm);
        model.data.state[0].gas=200;
        float old=model.data.state[0].gas;
        storm.wind=40;
        model.advance(storm,.5);
        assert(model.data.state[0].gas<old);
        std::cout<<"Dry evaporation, lake and river rise, level gain, fixed time step and wind tests passed.\n";
    }
    bool sawChannel=false,sawLake=false;
    for(int i=0;i<worldCells&&(!sawChannel||!sawLake);++i){
        auto& cell=net->graph[i];if(cell.downstream<0)continue;
        V n=nodeDirection(i);
        auto surface=inland(routed,n,cell.ground);
        if(surface.bed>=surface.stage)continue;
        if(surface.flow>0)sawChannel=true;
        else sawLake=true;
    }
    assert(sawChannel&&sawLake);
    auto frame=BasinFrame::around(cam.up);
    auto then=std::chrono::steady_clock::now();
    auto wet=solveBasin(frame,world);
    std::cout<<"Catchment ms "<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-then).count()
             <<", sediment "<<wet->eroded<<" = "<<wet->deposited<<" + "<<wet->suspended<<"\n";
    assert(wet->eroded>1&&wet->deposited>1&&wet->suspended>0);
    assert(abs(wet->eroded-wet->deposited-wet->suspended)<wet->eroded*1.e-5);
    {
        FloorCache cache;
        auto initial=scatter(cam,world,wet,cache,1);
        int full=cache.misses;
        Camera moved=cam;moved.travel(8,0);moved.update();
        auto shared=scatter(moved,world,wet,cache,1);
        int added=cache.misses;
        auto rebuilt=scatter(moved,world,wet,cache,2);
        assert(full>0&&added>0&&added<full/6&&cache.misses>full/2);
        assert(!initial.items.empty()&&shared.items.size()==rebuilt.items.size());
        assert(!memcmp(shared.items.data(),rebuilt.items.data(),shared.items.size()*sizeof(Tree)));
        std::cout<<"Floor at 8m offset: "<<added<<" new evaluations vs "<<cache.misses<<" full, byte-identical.\n";
    }
    auto shifted=frame;shifted.x+=48;shifted.y-=48;
    auto next=solveBasin(shifted,world);
    for(int y=0;y<208;y++)for(int x=48;x<256;x++){
        auto a=wet->cells[y*256+x],b=next->cells[(y+48)*256+x-48];
        assert(a.x==b.x&&a.y==b.y&&a.z==b.z&&a.w==b.w);
        assert(a.y>=0&&a.y<=1&&std::isfinite(a.x));
    }
    Settings dry=world;dry.rainfall=0;
    auto rainless=solveBasin(frame,dry);
    for(auto c:rainless->cells)assert(c.x==0&&c.y==0&&c.z==0&&c.w==0);
    auto lush=placeTrees(cam,world,wet),arid=placeTrees(cam,dry,{});
    assert(lush.items.size()>500&&arid.items.size()<=lush.items.size());
    std::vector<Tree> nearTrees;
    for(auto tree:lush.items){
        V p{tree.base.x,tree.base.y,tree.base.z};
        if((p-cam.up*cam.ground).len()<20)nearTrees.push_back(tree);
    }
    auto branched=exposedRoots(cam,world,wet,nearTrees,1);
    auto simple=world;simple.rootSplit=0;
    auto radial=exposedRoots(cam,simple,wet,nearTrees,1);
    assert(!radial.segments.empty()&&branched.segments.size()>radial.segments.size());
    for(auto tree:branched.segments)assert(tree.base.w>=tree.biology.w&&tree.biology.w>0);
    simple.standAge=0;
    assert(exposedRoots(cam,simple,wet,nearTrees,1).segments.empty());
    std::cout<<"Visible root spans "<<branched.segments.size()<<" vs "<<radial.segments.size()<<" without forks.\n";
    auto mean=[&](const Stand& s,float years){
        double sum=0;
        for(auto t:s.items)sum+=t.base.w*development(years,t.biology.y,1);
        return sum/std::max<size_t>(1,s.items.size());
    };
    float young=float(mean(lush,8)),old=float(mean(lush,80));
    assert(mean(lush,0)==0&&young<old&&old>mean(arid,80));
    Settings open=world;open.competition=0;
    auto spaced=placeTrees(cam,open,wet);
    assert(mean(spaced,80)>old);
    auto drought=world;drought.droughtTolerance=1;
    auto hardy=placeTrees(cam,drought,{});
    assert(mean(hardy,80)>mean(arid,80));
    Settings compact=world;compact.infiltration=.7f;
    auto variant=solveBasin(frame,compact,wet);
    assert(variant->eroded<wet->eroded);
    auto dryBed=world;dryBed.incision=0;
    auto flat=solveBasin(frame,dryBed,wet);
    assert(flat->eroded==0&&flat->deposited==0);
    for(auto cell:flat->cells)assert(cell.x==0);
    auto previous=solveBasin(shifted,world,wet);
    assert(previous->raw==next->raw);
    auto changing=world;changing.rainfall=51;changing.stormSteps=34;
    auto severe=solveBasin(frame,changing,wet);
    assert(severe->eroded>wet->eroded);
    std::cout<<"Stronger storm, infiltration, dry bed, reuse and competition tests passed.\n";
    std::cout<<"Trees "<<lush.items.size()<<", height at 8/80 growing years "<<young<<" / "<<old
             <<", dry "<<mean(arid,80)<<" m\n";
    std::cout<<"World tests passed. Peak patches "<<maxTiles<<", finest level "<<maxDepth<<"\n";
}
