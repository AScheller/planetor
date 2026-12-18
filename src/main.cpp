#include "device.h"
std::ofstream logFile;
bool running=true,show=true,shot=false;
float elapsed=0;
int preset=1;
void jump(int id){
    streaming=false;
    ensureNetwork();climate::sync();
    preset=id;
    if(id==8){
        jump(4);preset=8;
        updateBasin(cam.up,cam.alt);cam.update();forest();
        // Find an established trunk close enough to inspect lateral roots.
        V target=cam.up;
        double best=-1.e9;
        for(auto& tree:trees){
            auto a=tree.base;auto b=tree.biology;
            V p=V{a.x,a.y,a.z}+(forestOrigin-cam.up)*R;
            double separation=(p-cam.up*cam.ground).len();
            if(separation>35)continue;
            double age=std::max(0.,world.standAge-42*pow(1-b.x,3));
            double score=a.w*development(float(age),b.y,world.growthRate)-separation*.22;
            if(score>best){best=score;target=(cam.up*R+p).unit();}
        }
        cam={asin(target.y)/rad,atan2(target.x,-target.z)/rad,4000,153,29};cam.update();
        cam.travel(0,-4.2);cam.update();cam.alt=cam.ground+3.1;cam.pitch=33;world.sun=32;world.azimuth=71;
        return;
    }
    cam=Camera{};
    world.sun=15;world.azimuth=55;
    if(id==1){cam.update();return;}
    if(id==2){cam={24,19,340000,10,23};world.sun=12;world.azimuth=22;cam.update();return;}
    if(id==6||id==7){
        bool lake=id==7;
        auto& net=*world.network;
        double best=-1e30;
        for(int i=0;i<worldCells;i++){
            const auto& d=net.graph[i];
            if(d.downstream<0||d.spill<45||d.spill>2800)continue;
            if(lake?(d.spill-d.ground<world.lakeMin||world.lakeSize<=0):
                (d.flow*world.runoffScale<world.sourceArea||d.spill>d.ground))continue;
            auto& out=net.graph[d.downstream];
            if(!lake && (out.ground<0||out.spill>out.ground))continue;
            V n=nodeDirection(i);
            double score=lake?-abs(d.spill-d.ground-124.)-abs(d.spill-920.)*.13:
                -abs(sqrt(d.flow*world.runoffScale)-156.)-abs(d.spill-out.spill-32.)*.24-abs(d.spill-530.)*.04;
            score-=abs(n.y)*37.;
            if(score<=best)continue;
            V downstream=nodeDirection(d.downstream)-n;
            V pos=n;
            if(!lake){
                V side=n.cross(downstream.unit());
                // Seek the thalweg on a section about a third of the way along.
                V center=(n+downstream*.38).unit();
                double low=1e12;
                for(int offset=-4000;offset<=4000;offset+=55){
                    V p=(center+side*(offset/R)).unit();
                    auto water=inland(world,p,world.height(p));
                    if(water.flow>0&&water.bed<water.stage&&water.bed<low){
                        low=water.bed;pos=p;
                    }
                }
                if(low>9000)continue;
                double excess=abs(world.height(pos)-low);
                score-=.62*excess;
                if(score<best)continue;
                pos=(pos+side*(76/R)).unit();
            }
            Camera c{asin(pos.y)/rad,atan2(pos.x,-pos.z)/rad,d.spill+(lake?1120:172),0.,lake?18.:17.};
            c.update();
            c.heading=atan2(downstream.dot(c.east),downstream.dot(c.north))/rad;
            c.update();
            if(lake){
                // Favour a viewpoint where a real hillside intersects the
                // spill contour. Look along the shore towards the outlet.
                double nearBank=1.e10;
                Camera origin=c;
                for(int k=0;k<12;k++){
                    Camera test=origin;
                    test.heading+=k*30;test.update();
                    double reach=0;
                    for(double dist=100;dist<13000;dist+=250){
                        V q=(pos-test.forward*(dist/R)).unit();
                        if(world.height(q)>d.spill+3){reach=dist;break;}
                    }
                    if(reach<780)continue;
                    double error=abs(reach-5100);
                    if(error>=nearBank)continue;
                    test.travel(0,-reach*.88);test.update();
                    test.alt=std::max(test.ground+325,d.spill+535.);
                    test.heading+=72;test.pitch=23;
                    test.update();nearBank=error;c=test;
                }
                score-=.017*nearBank;
                if(score<best)continue;
            }
            cam=c;best=score;
        }
        if(best< -1e20){jump(1);return;}
        world.sun=lake?18:24;world.azimuth=float(fmod(422+cam.heading,360.));
        cam.update();return;
    }
    uint32_t s=world.seed;
    double best=-1e9;
    Camera chosen;
    for(int i=0;i<18000;i++){
        s=mix32(s+123);
        cam={double(s%100000)/1000.-50,double(s>>16)/182.-180,20000.,0,0};
        cam.update();
        float h=world.height(cam.up);
        if(id==3 && h>best){best=h;chosen=cam;}
        if(id==4 && h>100 && h<std::min(1700.f,world.treeLine-180.f) && abs(cam.lat)<38){
            float grove=field(f3(cam.up)*26891.f).z;
            if(grove<-.15||grove>.4)continue;
            Camera sample=cam;
            sample.travel(0,250);sample.update();
            double rise=sample.ground-h;
            sample=cam;sample.travel(0,30);sample.update();
            double score=-abs(rise-22)*.45-abs(sample.ground-h-2)*3-abs(grove-.08)*21;
            if(score>best){best=score;chosen=cam;}
        }
        if(id==5 && abs(h)<40){
            for(int j=0;j<12;j++){
                cam.heading=j*30;cam.update();
                auto sample=[&](double dx,double dz){
                    Camera c=cam;c.travel(dx,dz);c.update();return world.height(c.up);
                };
                double sea=sample(0,900);
                if(sea>=0)continue;
                double left=sample(-650,950),right=sample(710,950);
                double score=std::min(65.,-sea)+std::min(130.,std::max(left,right))-.48*abs(h)
                    +std::min(65.,-double(sample(0,4600)))+std::min(10.,-double(sample(0,140)));
                if(score>best){best=score;chosen=cam;}
            }
        }
    }
    cam=chosen;cam.update();
    if(id==3){
        double ridge=-1e9;
        for(int i=0;i<24;i++){
            Camera sample=chosen;sample.heading=i*15;sample.update();
            sample.travel(0,-4900);sample.update();
            double score=best-sample.ground;
            if(score>ridge){cam=chosen;cam.heading=i*15;cam.update();ridge=score;}
        }
        cam.travel(0,-4900);cam.update();cam.alt=std::max(best+95,cam.ground+500);
        cam.pitch=9;world.sun=13;world.azimuth=fmodf(float(cam.heading+75),360);
    }
    if(id==4){cam.alt=cam.ground+4;cam.pitch=-15;world.sun=15;world.azimuth=7;
        // Move into a gap between trunks to leave the foreground unobstructed.
        cam.update();forest();
        Camera center=cam;double gap=-1;
        for(int i=-3;i<=3;i++)for(int j=-3;j<=3;j++){
            Camera sample=center;sample.travel(i*4,j*4);sample.update();
            V offset=(sample.up-forestOrigin)*R;
            double nearest=1e6;
            for(auto& tree:trees){
                auto p=tree.base;V d=V{p.x,p.y,p.z}-offset;
                nearest=std::min(nearest,hypot(d.dot(cam.east),d.dot(cam.north)));
            }
            if(nearest>gap){gap=nearest;cam=sample;}
        }
        cam.alt=cam.ground+4;}
    if(id==5){
        cam.alt=cam.ground+27;cam.pitch=3;world.sun=3.45f;world.azimuth=fmodf(float(cam.heading+6),360);
    }
    cam.update();
}
// Motion is evaluated from fixed shot origins for deterministic replay at any frame rate.
bool tour=false;
float tourTime=0;
int shotIndex=0;
Camera startPose;
void animate(float seconds){
    int id=1+int(seconds/4)%5;
    float t=fmodf(seconds,4)/4;
    if(id!=shotIndex){jump(id);startPose=cam;shotIndex=id;}
    cam=startPose;
    switch(id){
    case 1: cam.lon+=t*17;cam.alt-=t*3.1e6;break;
    case 2: cam.lon+=t*3;cam.pitch-=t*5;cam.alt-=t*63000;break;
    case 3: cam.travel(270*t,1050*t);cam.pitch+=t*5;cam.alt+=200*t;break;
    case 4: cam.travel(6*t,13*t);cam.update();cam.alt=cam.ground+4+t*8;cam.heading+=t*14;break;
    case 5: cam.travel(-24*t,112*t);cam.alt-=t*17;world.sun=4.8f-t*2.7f;break;
    }
    cam.update();
}
#include "controls.h"
#include "../tests/gpu.h"
using Timer=std::chrono::steady_clock;
// A deterministic near-field route for high frame rate footage. Each scene is
// independent, so exports can be compared after a change to the renderer.
void closeFlight(int i){
    static Camera basePose;
    int segment=i/180;
    float t=(i%180)/180.f;
    if(i%180==0){
        const char* scenes[]={"Trail","Dawn","Glacier","Cloudbreak"};
        if(segment<4){
            if(!loadScene(std::string("Examples/")+scenes[segment]+".ini"))throw std::runtime_error("Missing flight scene");
        }else{world=Settings{};generate(world.seed);noiseChanged=refreshForest=true;jump(5);}
        basePose=cam;
    }
    cam=basePose;
    switch(segment){
        case 0:cam.travel(1.7*t,3*t);cam.pitch-=20*t;cam.heading-=9*t;break;
        case 1:cam.travel(1.9*t,1.3*t);cam.heading+=16*t;cam.pitch-=13*t;break;
        case 2:cam.travel(310*t,640*t);cam.pitch+=6*t;break;
        case 3:cam.travel(-120*t,970*t);cam.pitch+=5*t;cam.alt+=190*t;break;
        case 4:cam.travel(-18*t,92*t);cam.alt-=18*t;world.sun=4.4f-t*2;break;
    }
    cam.update();
}
void loadSeason(int index){
    const char* names[]={"Spring","Summer","Autumn","Winter","Night","Outcrop"};
    if(!loadScene(std::string("Examples/")+names[index]+".ini"))throw std::runtime_error("Missing season example");
    startPose=cam;page=index==5?19:17;
}
void macroMotion(int index,float progress){
    cam=startPose;
    cam.travel((index==0?.34:.53)*progress,(index==4?1.6:.23)*progress);
    cam.heading-=progress*(index==4?5:12);
    cam.update();
}
void leafMotion(int index,float u){
    cam=startPose;
    if(index==2){
        // Ease past the trunk and follow the broad slope without feeding
        // small heightfield steps directly into the camera.
        cam.travel(-1.25*sin(u*3.14159265),17*u);
        cam.alt-=.52*u;
        cam.pitch+=4*u;
    }else{
        cam.travel((index?.27:.16)*u,(index?.24:.08)*u);
        cam.heading-=(index?10:9)*u;
        cam.pitch+=u*2;
    }
    cam.update();
}
// Fixed world-space paths shared by the benchmark, preview and live flight.
// Filter the flight altitude over a 24 m neighbourhood to avoid following
// individual bumps in the height field at 36, 64 and 96 metres per second.
struct ForestFlight {
    Camera origin;
    int route=0;
    double heights[101]{};
    Camera horizontal(double u)const{
        Camera p=origin;
        double along=(route==0?144:route==1?256:384)*u;
        double bend=route==0?-5*sin(u*6.28):route==1?19*sin(u*5.2):62*(1-cos(u*3.6));
        p.travel(bend,along);
        p.heading+=route==0?-9*cos(u*6.28):route==1?19*cos(u*5.2):31*sin(u*3.6);
        p.update();
        return p;
    }
    void begin(int id){
        if(!loadScene("Examples/Grove.ini"))throw std::runtime_error("Missing Grove scene");
        route=id;origin=cam;origin.heading+=id==0?0:id==1?-32:93;origin.update();
        for(int i=0;i<=100;i++){
            Camera at=horizontal(i*.01);
            double sum=0;
            for(int j=-3;j<=3;j++){
                Camera q=at;q.travel(0,j*4);q.update();sum+=q.ground*(4-abs(j));
            }
            heights[i]=sum/16;
        }
    }
    void sample(double u)const{
        cam=horizontal(u);
        double t=u*100;int k=clamp(int(t),0,99);double a=t-k;
        cam.alt=heights[k]*(1-a)+heights[k+1]*a+(route==0?6.5:route==1?29:45)+2*sin(u*6);
        cam.pitch=(route==0?-2:route==1?11:21)+5*sin(u*5);
        cam.update();
    }
} forestFlight;
void benchmark(Renderer& r,int first,int last,int samples){
    r.profile();aspect=double(W)/H;
    logFile<<std::fixed<<std::setprecision(2)<<"view  fps  mean_ms  p95_ms  worst_ms  cpu_ms  shadows  terrain  vegetation  lighting  resolve  scale_pct  trees_in_view  detailed  placed  over_16.67ms  p99_ms  over_25ms  max_update  max_ui  max_gpu"<<std::endl;
    for(int id=first;id<=last;id++){
        if(id>=29)forestFlight.begin(id-29);
        else if(id>=26){if(!leafScene(id-26))throw std::runtime_error("Missing leaf scene");startPose=cam;}
        else if(id>=21){if(!macroScene(id-21))throw std::runtime_error("Missing macro scene");startPose=cam;}
        else if(id>=15)loadSeason(id-15);
        else if(id>=11){
            if(!weatherScene(id-11))throw std::runtime_error("Missing weather scene");
            startPose=cam;
        }else if(id>=9){
            if(!loadScene(id==9?"Examples/Regrowth.ini":"Examples/Watershed.ini"))
                throw std::runtime_error("Missing ecosystem scene");
            startPose=cam;page=id==9?12:11;
        }
        if(id>=6&&id<=8){jump(id);startPose=cam;page=id==8?14:13;}
        double total=0,cpu=0,passes[5]{},scale=0,peakUpdate=0,peakUI=0,peakGPU=0;
        std::vector<double> durations;durations.reserve(samples);
        Timer::time_point lastFrame{};
        auto record=[&](Timer::time_point from){
            auto end=Timer::now();
            double dt=std::chrono::duration<double,std::milli>(end-from).count();
            durations.push_back(dt);total+=dt;
            double gpu=0;
            for(int j=0;j<5;j++){passes[j]+=r.timings[j];gpu+=r.timings[j];}
            peakGPU=std::max(peakGPU,gpu);
            lastFrame=end;
        };
        for(int i=-5;i<samples;i++){
            float t=4*(id-1)+std::max(0,i)*4.f/samples;
            auto begin=Timer::now();
            if(i>=0)advance(4.f/samples);
            if(id<=5)animate(t);
            else{
                float progress=float(std::max(i,0))/(samples-1);
                cam=startPose;
                if(id<=8){
                    cam.travel((id==8?1.7:82)*progress,(id==8?.85:730)*progress);
                    cam.heading+=progress*(id==8?-22:11);
                }else if(id>=29)forestFlight.sample(progress);
                else if(id>=26)leafMotion(id-26,progress);
                else if(id>=21)macroMotion(id-21,progress);
                else if(id>=11){
                    cam.travel(2*progress,(id==14?175:6)*progress);
                    cam.heading+=15*progress;
                }else if(id==9){
                    world.standAge=6+109*progress;
                    cam.travel(7*progress,14*progress);
                    cam.pitch-=16*progress;
                }else{
                    cam.travel(240*progress,1150*progress);
                    cam.heading+=25*progress;
                }
                cam.update();
            }
            streaming=i>=0;selectTerrain();forest();auto uiStart=Timer::now();paint();
            auto submit=Timer::now();
            r.draw(t,pixels,"",false);
            if(i<0)continue;
            cpu+=std::chrono::duration<double,std::milli>(submit-begin).count();
            peakUpdate=std::max(peakUpdate,std::chrono::duration<double,std::milli>(uiStart-begin).count());
            peakUI=std::max(peakUI,std::chrono::duration<double,std::milli>(submit-uiStart).count());
            scale+=renderScale;
            if(!r.pipelined)record(begin);
            else if(!i)lastFrame=Timer::now();
            else record(lastFrame);
        }
        if(r.pipelined){r.finish();record(lastFrame);}
        std::sort(durations.begin(),durations.end());
        logFile<<id<<"  "<<1000*samples/total<<"  "<<total/samples<<"  "<<durations[(samples*95+99)/100-1]<<"  "<<durations.back()<<"  "<<cpu/samples;
        for(double value:passes)logFile<<"  "<<value/samples;
        logFile<<"  "<<100*scale/samples<<"  "<<visibleTrees<<"  "<<detailedTrees<<"  "<<trees.size()
               <<"  "<<std::count_if(durations.begin(),durations.end(),[](double ms){return ms>1000./60;})
               <<"  "<<durations[(samples*99+99)/100-1]<<"  "<<std::count_if(durations.begin(),durations.end(),[](double ms){return ms>25;})<<"  "<<peakUpdate<<"  "<<peakUI<<"  "<<peakGPU<<std::endl;
    }
}
int WINAPI wWinMain(HINSTANCE app,HINSTANCE,LPWSTR,int){
    SetProcessDPIAware();
    wchar_t path[MAX_PATH];GetModuleFileNameW(nullptr,path,MAX_PATH);
    std::filesystem::current_path(std::filesystem::path(path).parent_path());
    logFile.open("Planetor.log");
    int count;auto args=CommandLineToArgvW(GetCommandLineW(),&count);
    bool test=false,withUI=false,movie=false,smoke=false,bench=false;
    int first=1,last=5,samples=60;
    bool fastFilm=false,serialBench=false,leafFilm=false,macroFilm=false,seasonsFilm=false,cycleFilm=false,adaptiveBenchmark=false,closeFilm=false,growFilm=false;
    std::vector<std::array<int,6>> toolArgs;
    int zoomArg=0;PanelLayout layout;bool useLayout=false;
    std::string sceneFile;
    for(int i=1;i<count;i++){
        std::wstring arg=args[i];
        if(arg==L"--capture"||arg==L"--tour-frames"){test=true;movie=arg==L"--tour-frames";W=1280;H=720;}
        if(arg==L"--scene"&&i+1<count)sceneFile=std::filesystem::path(args[++i]).string();
        if(arg==L"--benchmark"){test=bench=true;W=1280;H=720;}
        if(arg==L"--ecosystem"){first=9;last=10;}
        if(arg==L"--seasons"){first=15;last=20;}
        if(arg==L"--serial")serialBench=true;
        if(arg==L"--fast"){first=29;last=31;}
        if(arg==L"--leaves"){first=26;last=28;}
        if(arg==L"--leaf")page=21;
        if(arg==L"--fast-frames"){test=movie=fastFilm=true;W=1280;H=720;}
        if(arg==L"--leaf-frames"){test=movie=leafFilm=true;W=1280;H=720;}
        if(arg==L"--macro"){first=21;last=25;}
        if(arg==L"--close")page=20;
        if(arg==L"--macro-frames"){test=movie=macroFilm=true;W=1280;H=720;}
        if(arg==L"--year")page=17;
        if(arg==L"--flora")page=18;
        if(arg==L"--geo")page=19;
        if(arg==L"--zones"){page=17;mapMode=3;}
        if(arg==L"--season-frames"){test=movie=seasonsFilm=true;W=1280;H=720;}
        if(arg==L"--cycle"){first=11;last=14;}
        if(arg==L"--climate")page=15;
        if(arg==L"--water")page=16;
        if(arg==L"--cycle-frames"){test=movie=cycleFilm=true;W=1280;H=720;}
        if(arg==L"--rivers"){first=6;last=8;}
        if(arg==L"--adaptive")adaptive=adaptiveBenchmark=true;
        if(arg==L"--growth-frames"){test=movie=growFilm=true;W=1280;H=720;}
        if(arg==L"--flight-frames"){test=movie=closeFilm=true;W=1280;H=720;}
        if(arg==L"--samples"&&i+1<count)samples=clamp(_wtoi(args[++i]),10,1800);
        if(arg==L"--native")adaptive=false;
        if(arg==L"--self-test")test=smoke=true;
        if(arg==L"--ui-scale"&&i+1<count)zoomArg=clamp(_wtoi(args[++i]),100,300);
        if(arg==L"--tool"&&i+6<count){
            std::array<int,6> p{};for(auto& n:p)n=_wtoi(args[++i]);
            if(p[0]>=0&&p[0]<toolCount)toolArgs.push_back(p);
            withUI=true;
        }
        if(arg==L"--panel"&&i+4<count){
            layout.x=_wtoi(args[++i]);layout.y=_wtoi(args[++i]);
            layout.width=clamp(_wtoi(args[++i]),288,UIW);
            layout.height=clamp(_wtoi(args[++i]),0,742);
            useLayout=withUI=true;
        }
        if(arg==L"--ui")withUI=true;
        if(arg==L"--growth")page=12;
        if(arg==L"--erosion")page=11;
        if(arg==L"--map"&&i+1<count){page=11;mapMode=clamp(_wtoi(args[++i]),0,2);}
        if(arg==L"--seed"&&i+1<count)world.seed=wcstoul(args[++i],nullptr,10);
        if(arg==L"--view"&&i+1<count)first=last=clamp(_wtoi(args[++i]),1,8);
        if(arg==L"--width"&&i+1<count){W=clamp(_wtoi(args[++i]),640,3840);H=W*9/16;}
    }
    LocalFree(args);
    try{
        WNDCLASSW cls{};cls.hInstance=app;cls.lpszClassName=L"Planetor";cls.lpfnWndProc=proc;
        cls.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClassW(&cls);
        if(!test){W=std::min(W,GetSystemMetrics(SM_CXSCREEN)-80);H=std::min(H,GetSystemMetrics(SM_CYSCREEN)-120);}
        RECT r{0,0,W,H};AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);
        window=CreateWindowW(cls.lpszClassName,L"Planetor    /    Earth-scale explorer",WS_OVERLAPPEDWINDOW,
            CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,app,nullptr);
        if(!window)throw std::runtime_error("Window creation failed");
        Renderer engine;engine.init();
        logFile<<std::string(engine.gpu.begin(),engine.gpu.end())<<" "<<W<<" x "<<H<<std::endl;
        generate(world.seed);jump(first>5?1:first);initUI();initZoom(!test,zoomArg);
        if(useLayout){dock=layout;dock.fit();}
        for(auto [index,x,y,w,h,z]:toolArgs){
            auto& p=detached[index];p.x=x;p.y=y;
            p.width=clamp(w,288,UIW);p.height=clamp(h,118,342);
            p.scale=clamp(z,100,300);p.fit();openPage(index);
        }
        if(first>=6&&first<=8)page=first==8?14:13;
        if(!sceneFile.empty()){
            if(!loadScene(sceneFile))throw std::runtime_error("Cannot read Planetor scene");
            last=first;
        }
        if(!test&&first>=6&&first<=8&&sceneFile.empty())jump(first);
        logFile<<"Drainage "<<world.network->file.string()<<"  "<<(world.network->fromDisk?"loaded":world.network->saved?"saved":"in memory")
               <<"  outlets "<<world.network->outlets<<std::endl;
        if(bench){
            // The benchmark runs the same render thread scheduling policy
            // as foreground flight. Placement workers retain normal priority.
            SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_ABOVE_NORMAL);
            engine.flight=adaptiveBenchmark;engine.pipelined=!serialBench;
            benchmark(engine,first,last,samples);
        }
        else if(smoke){smokeTest(engine);}
        else if(movie){
            const std::string folder=fastFilm?"build/fast/":leafFilm?"build/leaves/":macroFilm?"build/macro/":seasonsFilm?"build/seasons/":cycleFilm?"build/cycle/":growFilm?"build/growth/":closeFilm?"build/flight/":"build/tour/";
            std::filesystem::create_directories(folder);
            show=withUI;aspect=double(W)/H;
            int exportRate=(leafFilm||macroFilm||seasonsFilm||cycleFilm||growFilm)?30:(fastFilm||closeFilm)?60:24;
            if(growFilm&&!loadScene("Examples/Regrowth.ini"))throw std::runtime_error("Missing Regrowth example");
            for(int i=0;i<(fastFilm?720:leafFilm?480:macroFilm?600:seasonsFilm?840:growFilm?300:closeFilm?900:480);i++){
                float t=float(i)/exportRate;
                if(fastFilm){
                    if(i%240==0)forestFlight.begin(i/240);
                    advance(1.f/exportRate);forestFlight.sample(double(i%240)/239);t=elapsed;
                }else if(leafFilm){
                    int segment=std::min(2,i/120);
                    if(i==0||i==120||i==240){
                        if(!leafScene(segment))throw std::runtime_error("Missing leaf scene");
                        startPose=cam;
                    }
                    advance(1.f/exportRate);leafMotion(segment,float(i-120*segment)/(segment==2?239:119));t=elapsed;redraw=true;
                }else if(macroFilm){
                    if(i%120==0){
                        if(!macroScene(i/120))throw std::runtime_error("Missing macro scene");
                        startPose=cam;
                    }
                    advance(1.f/exportRate);macroMotion(i/120,float(i%120)/119);t=elapsed;redraw=true;
                }else if(seasonsFilm&&i>=720){
                    if(i==720){
                        world=Settings{};generate(world.seed);noiseChanged=refreshForest=true;
                        world.startUTC=5;world.climateSpeed=3;world.timeScale=2;
                        jump(1);page=17;
                    }
                    advance(1.f/exportRate);t=elapsed;redraw=true;
                }else if(seasonsFilm){
                    if(i%120==0)loadSeason(i/120);
                    float u=(i%120)/119.f;
                    advance(1.f/exportRate);cam=startPose;
                    cam.travel(2*u,(i>=600?1.5:6)*u);cam.heading+=15*u;cam.update();
                    t=elapsed;redraw=true;
                }else if(cycleFilm){
                    if(i%120==0){
                        if(!weatherScene(i/120))throw std::runtime_error("Missing weather scene");
                        startPose=cam;
                    }
                    float progress=float(i%120)/119;
                    advance(1.f/exportRate);cam=startPose;
                    cam.travel(progress*2,progress*(i>=360?175:6));
                    cam.heading+=15*progress;cam.update();
                    t=elapsed;redraw=true;
                }else if(growFilm){world.standAge=i*(115.f/299);page=12;redraw=true;}
                else if(closeFilm)closeFlight(i);else animate(t);
                selectTerrain();forest();paint();
                if(!i||(!growFilm&&(!leafFilm||i<=240)&&i%(exportRate*(closeFilm?3:4))==0)){
                    engine.historyFrames=0;
                    for(int warm=0;warm<7;warm++)engine.draw(t,pixels,"",false);
                }
                // Same age for the subpixel samples of a time-lapse still.
                if(growFilm&&i){
                    engine.historyFrames=0;
                    for(int warm=0;warm<3;warm++)engine.draw(t,pixels,"",false);
                }
                char name[32];sprintf_s(name,"%04d.bmp",i);
                engine.draw(t,pixels,folder+name,false);
                if(i%exportRate==0)logFile<<"Tour frame "<<i<<std::endl;
            }
        }else if(test){
            show=withUI;std::filesystem::create_directories("build");
            for(int i=first;i<=last;i++){
                if(sceneFile.empty())jump(i);
                aspect=double(W)/H;selectTerrain();forest();paint();
                if(sceneFile.empty())saveScene("build/view"+std::to_string(i)+".ini");
                engine.historyFrames=0;
                for(int s=0;s<7;s++)engine.draw(elapsed,pixels,"",false);
                if(withUI&&page>=20){redraw=true;paint();}
                auto start=Timer::now();
                engine.draw(elapsed,pixels,sceneFile.empty()?"build/view"+std::to_string(i)+".bmp":"build/scene.bmp",false);
                auto c=climate::at(cam.up,cam.ground);
                auto sky=climate::sky();
                auto leaf=climate::canopy(cam.up,float(cam.ground),c);
                logFile<<"Day "<<sky.day<<" local "<<sky.local(cam.lon)<<" sun "<<asin(cam.up.dot(cam.light()))/rad
                       <<" "<<leaf.zone<<" foliage "<<leaf.leaf<<" autumn "<<leaf.amber<<" growth "<<leaf.activity<<std::endl;
                logFile<<"Model h "<<climate::system.data.hours<<" temp "<<c.temp<<" precip "<<c.rain<<" cover "<<c.cover<<" SWE "<<climate::packDepth(c.snow,cam.ground)<<" river "<<c.river<<" lake "<<c.lake<<std::endl;
                logFile<<i<<" altitude "<<cam.alt<<" ground "<<cam.ground<<" latitude "<<cam.lat<<" longitude "<<cam.lon<<" patches "<<patches.size()<<" depth "<<deepest<<" trees "<<trees.size()<<" root spans "<<rootStand.segments.size()<<" capture ms "<<std::chrono::duration<double,std::milli>(Timer::now()-start).count()<<std::endl;
            }
        }else{
            engine.flight=true;engine.pipelined=true;engine.profile();
            ShowWindow(window,SW_SHOW);
            auto tick=Timer::now();
            FlightStep cameraClock;
            bool foreground=false;
            while(running){
                MSG m;
                while(PeekMessage(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessage(&m);}
                if(!running)break;
                bool focused=GetForegroundWindow()==window&&!IsIconic(window);
                if(foreground!=focused){
                    foreground=focused;
                    SetThreadPriority(GetCurrentThread(),foreground?THREAD_PRIORITY_ABOVE_NORMAL:THREAD_PRIORITY_NORMAL);
                    cameraClock={};tick=Timer::now();
                }
                if(IsIconic(window)){WaitMessage();tick=Timer::now();continue;}
                GetClientRect(window,&r);if(!r.right||!r.bottom){Sleep(10);continue;}
                engine.resize(r.right,r.bottom);aspect=double(W)/H;
                auto now=Timer::now();
                float dt=std::min(.15f,std::chrono::duration<float>(now-tick).count());tick=now;
                float motionDt=cameraClock.next(dt);
                if(tour){
                    if(!paused){tourTime+=motionDt;advance(dt);}
                    animate(tourTime);
                }else{fly(dt,motionDt);cam.update();}
                selectTerrain();forest();paint();
                streaming=true;
                engine.draw(elapsed,pixels,shot?"Planetor-"+std::to_string(GetTickCount64())+".bmp":"");shot=false;
            }
        }
        if(!test)savePanels();
        DestroyWindow(window);
    }catch(std::exception& e){
        logFile<<e.what()<<std::endl;
        if(!test)MessageBoxA(nullptr,e.what(),"Planetor",MB_ICONERROR);
        return 1;
    }
    return 0;
}
