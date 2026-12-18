#pragma once
#include <iomanip>
#include <sstream>
#include <locale>
#include <limits>
struct Slider {
    const char* key;
    const char* title;
    float Simulation::*member;
    float lo,hi;
    const char* fmt;
    float& value()const{return world.*member;}
    void set(float f)const{
        if(member==&Simulation::steps||member==&Simulation::stormSteps||member==&Simulation::solarMode||member==&Simulation::startDay)f=roundf(f);
        if(member==&Simulation::sun||member==&Simulation::azimuth||member==&Simulation::dayRate)world.solarMode=0;
        if(member==&Simulation::startDay||member==&Simulation::startUTC)world.solarMode=1;
        if(member==&Simulation::orbitRate){
            double hours=climate::system.data.hours+climate::system.data.remaining;
            world.startDay=float(1+seasons::wrap(world.startDay-1+hours*(world.orbitRate-clamp(f,lo,hi))/24,365));
            world.startDay=std::min(365.f,world.startDay);
        }
        value()=clamp(f,lo,hi);
        if(member==&Simulation::standAge)for(auto& cell:climate::system.data.state)cell.dormant=0;
        if(member==&Simulation::airTemp||member==&Simulation::lapse||member==&Simulation::solarMode)refreshForest=true;
        if(thisIsGeometry()||member==&Simulation::outcropGain)refreshForest=true;
        if(modifiesHeight() && cam.alt-cam.ground<1500){
            double clearance=cam.alt-cam.ground;
            cam.update();
            cam.alt=cam.ground+clearance;
        }
    }
    bool thisIsGeometry()const;
    bool modifiesHeight()const;
};
Slider sliders[]={
#define PARAM(key,label,value,lo,hi,fmt) {#key,label,&Simulation::key,float(lo),float(hi),fmt},
#include "../shaders/parameters.inc"
#undef PARAM
};
bool Slider::modifiesHeight()const{return this<sliders+7;}
bool Slider::thisIsGeometry()const{return this<sliders+7 || member==&Simulation::sand || member==&Simulation::snow || member==&Simulation::trees || member==&Simulation::treeSize || member==&Simulation::treeLine || member==&Simulation::clearing || (this>=sliders+64&&this<sliders+69)||member==&Simulation::humidity||(this>=sliders+99&&this<sliders+120&&member!=&Simulation::phototropism&&member!=&Simulation::currentSpeed);}
const char* panels[]={"Land","Rock","Trees","Cloud","Light","Air","Sea","Lens","Floor","Sky",
    "Physics","Erosion","Growth","Rivers","Roots","Cycle","Water","Year","Flora","Geo","Macro","Leaf light"};
static_assert(std::size(panels)==toolCount&&std::size(sliders)==toolCount*8);
constexpr int seedField=int(std::size(sliders));
constexpr int startY=268,rowH=35;
int page=0,slot=1,editing=-1;
std::string entered,notice;
ULONGLONG noticeUntil=0;
void notify(const std::string& msg){notice=msg;noticeUntil=GetTickCount64()+2400;}
std::vector<Simulation> undoStack,redoStack;
void pushUndo(){
    Simulation snap=world;
    if(!undoStack.empty()&&memcmp(&undoStack.back(),&snap,sizeof(snap))==0)return;
    if(undoStack.size()>=64)undoStack.erase(undoStack.begin());
    undoStack.push_back(snap);
    redoStack.clear();
}
bool applySimulationSnapshot(const Simulation& snap){
    static_cast<Simulation&>(world)=snap;
    refreshForest=true;
    cam.update();
    redraw=true;
    return true;
}
bool undoEdit(){
    if(undoStack.empty()){notify("Nothing to undo");return false;}
    if(redoStack.size()>=64)redoStack.erase(redoStack.begin());
    redoStack.push_back(static_cast<const Simulation&>(world));
    auto snap=undoStack.back();undoStack.pop_back();
    applySimulationSnapshot(snap);
    notify("Undo");
    return true;
}
bool redoEdit(){
    if(redoStack.empty()){notify("Nothing to redo");return false;}
    if(undoStack.size()>=64)undoStack.erase(undoStack.begin());
    undoStack.push_back(static_cast<const Simulation&>(world));
    auto snap=redoStack.back();redoStack.pop_back();
    applySimulationSnapshot(snap);
    notify("Redo");
    return true;
}
void resetPage(int targetPage){
    if(targetPage<0||targetPage>=toolCount)return;
    pushUndo();
    Simulation defaults{};
    for(int i=0;i<8;i++)sliders[targetPage*8+i].set(defaults.*(sliders[targetPage*8+i].member));
    notify(std::string("Reset ")+panels[targetPage]);
}
std::string fileName(){return "Planetor-"+std::to_string(slot)+".ini";}
bool saveScene(const std::string& path){
    std::ofstream out(path);
    out<<std::setprecision(17)<<"Planetor 9\nseed "<<world.seed<<"\n";
    out<<"camera "<<cam.lat<<" "<<cam.lon<<" "<<cam.alt<<" "<<cam.heading<<" "<<cam.pitch<<"\n";
    out<<"clock "<<elapsed<<" "<<paused<<" "<<autoPitch<<"\n";
    for(auto& s:sliders)out<<s.key<<" "<<s.value()<<"\n";
    climate::sync();
    const auto& cycle=climate::system.data;
    out<<"cycle "<<cycle.hours<<" "<<cycle.remaining<<" "<<cycle.sea<<"\n";
    out<<std::setprecision(9);
    for(auto& row:cycle.state){
        for(float f:std::bit_cast<std::array<float,14>>(row))out<<f<<" ";
        out<<"\n";
    }
    out.close();
    return bool(out);
}
bool loadScene(const std::string& path){
    // Validate the entire file before committing any change to the live planet.
    Settings next;Camera c;
    std::ifstream in(path);std::string k;
    int version;float t;bool frozen,follow;
    if(!(in>>k>>version)||k!="Planetor"||(version<2||version>9))return false;
    if(!(in>>k>>next.seed)||k!="seed")return false;
    if(!(in>>k>>c.lat>>c.lon>>c.alt>>c.heading>>c.pitch)||k!="camera")return false;
    if(!(in>>k>>t>>frozen>>follow)||k!="clock"||t<0||!std::isfinite(t))return false;
    if(!std::isfinite(c.lat+c.lon+c.alt+c.heading+c.pitch))return false;
    bool seen[std::size(sliders)]{};
    const size_t fields=version==2?80:version==3?88:version==4?104:version==5?120:version==6?136:version==7?160:version==8?168:std::size(sliders);
    for(size_t i=0;i<fields;i++){
        float f;
        if(!(in>>k>>f)||!std::isfinite(f))return false;
        auto s=std::find_if(std::begin(sliders),std::end(sliders),[&](const Slider& item){return k==item.key;});
        if(size_t(s-sliders)>=fields||seen[s-sliders]||f<s->lo||f>s->hi)return false;
        seen[s-sliders]=true;
        next.*(s->member)=f;
    }
    climate::Snapshot snapshot;
    bool restore=false;
    double warm=0,cold=0;
    if(version<7)next.solarMode=0;
    if(version>=6){
        if(!(in>>k))return false;
        if(k=="spin"){
            if(!(in>>cold>>warm)||cold<0||warm<0||!(cold+warm<=72))return false;
        }else if(k=="cycle"){
            restore=true;
            if(!(in>>snapshot.hours>>snapshot.remaining>>snapshot.sea)||snapshot.hours<0||
               snapshot.remaining<0||snapshot.remaining>100||!std::isfinite(snapshot.hours+snapshot.remaining+snapshot.sea))return false;
            for(auto& row:snapshot.state){
                std::array<float,14> parts{};
                for(int j=0;j<(version==6?13:14);j++){
                    float& f=parts[j];
                    if(!(in>>f)||!(f>=0&&f<=1.e8f))return false;
                }
                row=std::bit_cast<climate::Stores>(parts);
            }
        }else return false;
        if(in>>k)return false;
    }
    streaming=false;world=next;generate(world.seed);refreshForest=true;noiseChanged=true;
    ensureNetwork();
    auto& cycle=climate::system;
    if(cold>0){
        auto winter=world;winter.airTemp=4;
        cycle.reset(winter);cycle.advance(winter,cold);
        climate::resetNeeded=false;
    }else climate::sync();
    if(restore){cycle.data=std::move(snapshot);++cycle.revision;}
    if(warm>0)cycle.advance(world,warm);
    cam=c;cam.update();
    // Version 4 saves the actual post-erosion camera altitude.
    if(version>=4){
        updateBasin(cam.up,c.alt);
        cam.alt=c.alt;cam.update();
    }
    elapsed=t;paused=frozen;autoPitch=follow;zoom=0;preset=0;tour=false;
    return true;
}
void storeScene(){notify(saveScene(fileName())?"Saved "+fileName():"Save failed");}
void restoreScene(){notify(loadScene(fileName())?"Loaded "+fileName():"Missing or invalid scene");}
void editKey(WPARAM key){
    if(key==VK_ESCAPE){editing=-1;return;}
    if(key==VK_BACK){if(!entered.empty())entered.pop_back();return;}
    if(key==VK_RETURN){
        char* end=nullptr;
        double f=strtod(entered.c_str(),&end);
        if(entered.empty()||*end||!std::isfinite(f)){notify("Invalid number");return;}
        if(editing==seedField){
            world.seed=uint32_t(clamp(f,0.,4294967295.));
            generate(world.seed);refreshForest=true;noiseChanged=true;
            jump(std::max(1,preset));zoom=0;
        }else{pushUndo();sliders[editing].set(float(f));}
        editing=-1;return;
    }
    if(entered.size()>=10)return;
    if(key>=VK_NUMPAD0&&key<=VK_NUMPAD9)key=key-VK_NUMPAD0+'0';
    if(key>='0'&&key<='9')entered+=char(key);
    if(key==VK_DECIMAL||key==VK_OEM_PERIOD||key==VK_OEM_COMMA)entered+='.';
    if(key==VK_SUBTRACT||key==VK_OEM_MINUS)entered+='-';
}
void advance(float dt){
    if(paused)return;
    elapsed+=dt*world.timeScale;
    climate::sync();
    if(world.climateSpeed>0)climate::system.advance(world,dt*world.timeScale*world.climateSpeed,3);
    if(world.yearRate>0){
        float nextAge=std::min(220.f,world.standAge+dt*world.timeScale*world.yearRate);
        climate::system.grow(world,nextAge-world.standAge);
        world.standAge=nextAge;
    }
    if(world.dayRate!=0&&world.solarMode<.5f){
        // Sweep the editable elevation range between full daylight and night.
        world.sun+=dt*world.timeScale*world.dayRate;
        if(world.sun>90||world.sun< -30){
            world.sun=world.sun>90?180-world.sun:-60-world.sun;
            world.dayRate*=-1;
        }
    }
}
