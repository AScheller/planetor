#pragma once
#include <windowsx.h>
#include <cstdio>
DWORD* pixels;
HDC canvas;
HFONT fonts[4];
int mx=-1,my=-1,active=-1;
bool dragging=false,lookMode=false,autoPitch=true,paused=false;
float fps=0;
double zoom=0;
const COLORREF ink=RGB(13,22,32),panel=RGB(23,36,49),stroke=RGB(45,62,75),
    paper=RGB(235,243,250),soft=RGB(160,182,199),accent=RGB(119,229,199);
void initUI(){
    BITMAPINFO info{};info.bmiHeader={40,UIW,-UIH,1,32,BI_RGB};
    canvas=CreateCompatibleDC(nullptr);
    auto bitmap=CreateDIBSection(canvas,&info,DIB_RGB_COLORS,(void**)&pixels,nullptr,0);
    SelectObject(canvas,bitmap);SetBkMode(canvas,TRANSPARENT);
    for(int i=0;i<4;i++)fonts[i]=CreateFontW(i==0?-15:i==1?-22:i==2?-13:-14,0,0,0,i==1||i==2?600:400,0,0,0,
        DEFAULT_CHARSET,OUT_TT_ONLY_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,i==3?L"Consolas":L"Segoe UI");
}
#include "panel.h"
void box(int x,int y,int w,int h,COLORREF color){
    RECT r{drawX(x),y,drawX(x+w),y+h};
    SetDCBrushColor(canvas,color);FillRect(canvas,&r,(HBRUSH)GetStockObject(DC_BRUSH));
}
void label(int x,int y,const char* s,COLORREF color=paper,int font=0,int width=0){
    SelectObject(canvas,fonts[font]);SetTextColor(canvas,color);
    RECT r{drawX(x),y,drawX(x+(width?abs(width):280)),y+25};
    DrawTextA(canvas,s,-1,&r,DT_SINGLELINE|DT_NOPREFIX|(width>0?DT_CENTER:width<0?DT_RIGHT:DT_LEFT));
}
bool over(int x,int y,int w,int h){return mx>=x&&mx<x+w&&my>=y&&my<y+h;}
void button(int x,int y,int w,const char* s,bool picked=false){
    bool hover=over(x,y,w,30);
    box(x,y,w,30,picked?accent:hover?stroke:panel);
    label(x,y+6,s,picked?ink:paper,0,w);
}
#include "editor.h"
#include "windows_ui.h"
#include "quick_ui.h"
const char* leafScenes[]={"LeafLight","FernBank","Approach"};
bool leafScene(int id){
    mapMode=0;page=21;
    return loadScene(std::string("Examples/")+leafScenes[id]+".ini");
}
const char* closeups[]={"Bark","Undergrowth","Granite","Duff","Grove"};
bool macroScene(int id){
    mapMode=0;page=20;
    return loadScene(std::string("Examples/")+closeups[id]+".ini");
}
const char* climates[]={"Rain","Snowfall","Thaw","Highwater"};
bool weatherScene(int id){
    mapMode=0;page=id<2?15:16;
    return loadScene(std::string("Examples/")+climates[id]+".ini");
}
const char* views[]={"Orbit","Limb","Alpine","Forest","Dusk"};
void paint(){
    paintDetached();
    quickUI.paint();
    static ULONGLONG next=0;
    static bool visible=false;
    static int lastPreset=-1,oldW=0,oldH=0;
    if(oldW!=W||oldH!=H){
        oldW=W;oldH=H;redraw=true;
        dock.fit();uiPointer(mouseX,mouseY);
    }
    if(panelDrag.edges==MovePanel&&!redraw&&visible==show)return;
    auto now=GetTickCount64();
    if(!redraw && visible==show && preset==lastPreset && (!show||now<next))return;
    // Flight telemetry changes several times a second. Leave the fixed
    // controls in the DIB intact until input or an animated slider changes.
    static int oldPage=-1,oldMX=-1,oldMY=-1;
    static float values[8]{};
    bool telemetry=!redraw&&visible&&show&&lastPreset==preset&&page==oldPage&&mx==oldMX&&my==oldMY;
    for(int i=0;i<8;i++){
        float current=sliders[page*8+i].value();
        if(current!=values[i])telemetry=false;
        values[i]=current;
    }
    oldPage=page;oldMX=mx;oldMY=my;
    visible=show;next=now+134;redraw=false;lastPreset=preset;
    bool altitude=uiScroll<96;
    bool footer=uiBottom()+uiScroll>=665;
    if(telemetry&&!altitude&&!footer)return;
    ++uiRevision;uiBase=show?dock.pxH():0;uiRight=show?dock.pxW():0;
    if(!show)return;
    // The full opaque backing rectangle replaces the old CPU alpha scan.
    SetMapMode(canvas,MM_ANISOTROPIC);
    SetWindowExtEx(canvas,100,100,nullptr);SetViewportExtEx(canvas,uiPercent(),uiPercent(),nullptr);
    SetViewportOrgEx(canvas,-uiPx(16),-uiPx(16),nullptr);
    int end=16+dock.w();
    if(!telemetry){
        box(16,16,dock.w(),dock.h(),stroke);box(17,17,dock.w()-2,dock.h()-2,ink);
    }
    int body=SaveDC(canvas);
    IntersectClipRect(canvas,17,headerEnd,end-13,uiBottom()-1);
    SetViewportOrgEx(canvas,-uiPx(16),uiPx(bodyOffset-16-uiScroll),nullptr);
    bodyLayout=true;
    char buf[128];
    if(telemetry){
        if(altitude)box(31,60,112,51,ink);
        if(footer){box(31,584,86,30,ink);box(31,614,258,58,ink);}
    }else{
    button(33,28,78,"Leaf light",page==21);
    button(115,28,56,"Year",page==17);
    button(175,28,54,"Physics",page==10);
    button(233,28,55,"Flora",page==18);
    
    }
    if(!telemetry||altitude){
    if(cam.alt>=10000)sprintf_s(buf,"%.1f km",cam.alt*.001);
    else sprintf_s(buf,"%.1f m",cam.alt);
    label(33,65,buf,paper,3);
    sprintf_s(buf,cam.alt-cam.ground<10?"AGL %.2f m":"AGL %.0f m",cam.alt-cam.ground);
    label(33,87,buf,soft,2);
    if(cam.alt<10000)button(114,70,25,"M",page==20);
    }
    if(!telemetry){
    button(144,70,69,"Erosion",page==11);
    button(217,70,70,"Growth",page==12);
    box(33,112,254,1,stroke);
    for(int i=0;i<5;i++)button(33+i*52,126,47,views[i],preset==i+1);
    sprintf_s(buf,"Seed  %u",world.seed);
    label(33,174,editing==seedField?(entered+"_").c_str():buf,editing==seedField?accent:paper,3);
    button(177,166,53,"Cycle",page==15);
    button(233,166,54,"Water",page==16);
    for(int i=0;i<10;i++){
        int x=33+i%5*52,y=199+i/5*33;
        box(x,y,47,30,page==i?accent:over(x,y,47,30)?stroke:panel);
        label(x,y+7,panels[i],page==i?ink:paper,2,47);
    }
    for(int i=0;i<8;i++){
        int id=page*8+i,y=startY+rowH*i;
        const auto& s=sliders[id];
        bool hover=over(31,y,258,rowH)||active==id;
        label(33,y,s.title,hover?accent:paper);
        sprintf_s(buf,s.fmt,s.value());label(166,y+2,editing==id?(entered+"_").c_str():buf,editing==id?accent:soft,3,-121);
        int x=clamp(int(254*(s.value()-s.lo)/(s.hi-s.lo)),0,254);
        box(33,y+24,254,2,stroke);box(33,y+24,x,2,accent);box(31+x,y+21,5,8,hover?paper:accent);
    }
    sprintf_s(buf,"Slot  %d",slot);button(33,551,70,buf);
    button(108,551,86,"Save  F5");button(199,551,88,"Load  F9");

    button(177,585,53,"Rivers",page==13);
    button(233,585,54,"Roots",page==14);
    button(119,585,54,"Geo",page==19);
    }
    if(!telemetry||footer){
    if(GetTickCount64()<noticeUntil)label(33,592,notice.c_str(),accent,2,-83);
    else{
        if(fps==0)sprintf_s(buf,"%u tiles",unsigned(patches.size()));
        else sprintf_s(buf,"%.0f fps %s%.0f%%",fps,adaptive?"A":"N",100*renderScale);
        label(33,592,buf,accent,2,-83);
    }
    if(page>=15){
        auto c=climate::at(cam.up,cam.ground);
        if(page>=17){
            auto sun=climate::sky();
            auto leaves=climate::canopy(cam.up,float(cam.ground),c);
            if(page==21){
                label(33,614,"F4   Sunlit leaves / Ferns / Approach",soft,2);
                sprintf_s(buf,"Fine trees %u    M   Macro settings",detailedTrees);
            }else if(page==20){
                label(33,614,"F11   Close-ups     I   Leaf settings",soft,2);
                sprintf_s(buf,"Trees in view %u    Fine %u",visibleTrees,detailedTrees);
            }else if(page==19){
                label(33,614,"9   Outcrop     Floor   Size / density",soft,2);
                sprintf_s(buf,"24 rock forms    Soil %.0f%%",100*c.soil);
            }else if(page==17&&mapMode==3){
                label(33,614,"Ochre   Dry     Green   Warm / mild",soft,2);
                sprintf_s(buf,"Teal   Boreal    White   Polar     Z Back");
            }else if(page==17){
                int minute=int(sun.local(cam.lon)*60);
                sprintf_s(buf,"Day %d    %02d:%02d solar    Sun %+.1f deg",int(sun.day),minute/60,minute%60,
                          asin(clamp(cam.light().dot(cam.up),-1.,1.))/rad);
                label(33,614,world.solarMode>=.5f?buf:"Manual sun   Set Solar clock to 1",soft,2);
                sprintf_s(buf,"%s    %.1f C    %.1f h light    F10",leaves.zone,c.temp,sun.daylight(cam.lat));
            }else{
                sprintf_s(buf,"%s    Buds %.0f%%    Growth %.0f%%",leaves.zone,100*leaves.leaf,100*leaves.activity);
                label(33,614,buf,soft,2);
                sprintf_s(buf,"Soil %.0f%%    %.1f C    F10   Seasons",100*c.soil,c.temp);
            }
        }else if(page==15){
            sprintf_s(buf,"%.1f C     Rain %.2f    Snow %.2f mm/h",c.temp,c.rain*(1-c.frozen),c.rain*c.frozen);
            label(33,614,buf,soft,2);
            sprintf_s(buf,"%.1f h    Evap %.2f mm/h    %s",climate::system.data.hours,c.evap,paused?"Paused":"F8  Weather");
        }else{
            sprintf_s(buf,"River %+.2f    Lake %+.2f    Sea %+.2f m",c.river,c.lake,c.sea);
            label(33,614,buf,soft,2);
            sprintf_s(buf,"Snow %.1f mm SWE    Soil %.0f%%    %s",climate::packDepth(c.snow,float(cam.ground)),100*c.soil,paused?"Paused":"F8");
        }
        label(33,637,buf,soft,2);
    }else if(page>=11){
        const char* mode=mapMode==0?"V   Natural color":mapMode==1?"V   Moisture / runoff":"V   Bed change";
        label(33,614,editing>=0?"Enter apply    Esc cancel":mode,soft,2);
        if(pendingBasin.valid())sprintf_s(buf,"Updating catchment...");
        else if(mapMode==1)sprintf_s(buf,"Dry ochre   Wet green   Flow blue");
        else if(mapMode==2)sprintf_s(buf,"Cut orange   Deposit blue");
        else if(page==13)sprintf_s(buf,pendingNetwork.valid()?"Routing water...":world.network&&world.network->saved?"6 River   7 Lake   Saved":"6 River   7 Lake   Memory only");
        else if(page==14)sprintf_s(buf,"8 Inspect    %u spans",unsigned(rootStand.segments.size()));
        else if(page==12)sprintf_s(buf,"%.1f years    %s",world.standAge,paused?"Paused":"Space to pause");
        else if(basin){
            auto soil=basin->sample(cam.up);
            sprintf_s(buf,"Bed %+.2f m     Soil %.0f%%",soil.x,soil.y*100);
        }else sprintf_s(buf,"Catchment inactive");
        label(33,637,buf,soft,2);
    }else{
        label(33,614,editing>=0?"Enter apply    Esc cancel":"Click value to type   Right-click reset",soft,2);
        label(33,637,paused?"Paused    Space to resume":"Ctrl+F Search   Ctrl+E Scenes   ? Help",soft,2);
    }
    }
    bodyLayout=false;RestoreDC(canvas,body);
    if(telemetry){GdiFlush();return;}
    box(17,17,dock.w()-2,46,ink);box(16,63,dock.w(),1,stroke);
    box(32,34,5,16,accent);box(40,28,5,22,accent);box(48,38,5,12,accent);
    label(61,29,"Planetor",paper,0);
    int header=dock.localY(mouseY),hx=dock.localX(mouseX);
    if(dock.w()>=314){
        for(int i=0;i<3;i++)for(int j=0;j<2;j++)box(136+j*5,34+i*5,2,2,soft);
    }
    auto zoomKey=[&](int x,int w,const char* text,bool enabled){
        x+=dock.w()-288;
        bool hover=hx>=x&&hx<x+w&&header>=24&&header<56;
        box(x,24,w,32,hover&&enabled?accent:panel);
        label(x,29,text,!enabled?soft:hover?ink:paper,0,w);
    };
    zoomKey(140,36,"-",uiPercent()>100);
    sprintf_s(buf,"%d%%",uiPercent());
    zoomKey(180,70,buf,true);
    zoomKey(254,36,"+",uiPercent()<std::min(300,W/80*25));
    box(17,64,dock.w()-2,33,ink);
    label(32,70,panels[page],accent,0);
    auto subBtn=[&](int x,int w,const char* txt,bool hi){
        bool hv=hx>=x&&hx<x+w&&header>=66&&header<94;
        box(x,66,w,28,hi||hv?accent:panel);
        label(x,70,txt,hi||hv?ink:paper,2,w);
    };
    subBtn(end-180,22,"<",false);
    subBtn(end-155,54,"Scenes",quickUI.mode==QuickMode::Examples);
    subBtn(end-98,22,">",false);
    subBtn(end-70,58,"Pop F1",true);
    box(16,97,dock.w(),1,stroke);
    if(maxScroll()){
        box(end-11,headerEnd,5,uiBottom()-headerEnd,panel);
        box(end-11,thumbY(),5,thumbHeight(),scrollGrab>=0?accent:soft);
    }
    box(end-15,uiBottom()-15,14,14,ink);
    for(int j=0;j<3;j++)for(int k=0;k<=j;k++)box(end-6-4*k,uiBottom()-14+4*j,2,2,accent);
    GdiFlush();
}
void newSeed(bool reset){
    if(reset){mapMode=0;world=Settings{};elapsed=0;paused=false;}
    else world.seed=mix32(world.seed+1)%1000000;
    generate(world.seed);refreshForest=true;noiseChanged=true;
    zoom=0;autoPitch=true;
    jump(reset?1:std::max(1,preset));
}
void slide(){
    sliders[active].set(sliders[active].lo+(sliders[active].hi-sliders[active].lo)*clamp((mx-33)/254.f,0.f,1.f));
}
// Filter only motion integration. Simulation time, frame timing and
// input sampling continue to use wall time. One isolated stall should
// not move the camera by three or four frames in a single jump.
struct FlightStep{
    float period=1.f/60;
    float next(float wall){
        float bounded=std::min(wall,period*2);
        period+=.25f*(bounded-period);
        return .72f*period+.28f*bounded;
    }
};
void fly(float dt,float motionDt){
    advance(dt);
    fps=fps==0?1/std::max(.001f,dt):fps*.93f+.07f/std::max(.001f,dt);
    if(GetForegroundWindow()!=window||editing>=0||panelDrag.edges||grab.id||(quickUI.active()&&quickUI.mode!=QuickMode::Examples))return;
    dt=motionDt;
    auto held=[](int k){return int((GetAsyncKeyState(k)&0x8000)!=0);};
    double dist=std::max(0.,cam.alt-cam.ground);
    double move=dt*(8+dist*.68)*world.speed*(held(VK_SHIFT)?4:held(VK_CONTROL)?.18:1.);
    double targetStrafe=held('D')-held('A'),targetForward=held('W')-held('S'),targetLift=held('E')-held('Q');
    static double smoothStrafe=0,smoothForward=0,smoothLift=0;
    double blend=1.-exp(-dt*13.);
    smoothStrafe+=(targetStrafe-smoothStrafe)*blend;
    smoothForward+=(targetForward-smoothForward)*blend;
    smoothLift+=(targetLift-smoothLift)*blend;
    if(abs(smoothStrafe)<1e-3&&!targetStrafe)smoothStrafe=0;
    if(abs(smoothForward)<1e-3&&!targetForward)smoothForward=0;
    if(abs(smoothLift)<1e-3&&!targetLift)smoothLift=0;
    if(smoothStrafe||smoothForward||smoothLift||abs(zoom)>.0001){
        preset=0;
        cam.travel(smoothStrafe*move,smoothForward*move);
        double dz=zoom*(1-exp(-dt*12));
        zoom-=dz;
        cam.alt+=smoothLift*move+(dist+5)*(exp(-dz)-1);
        if(autoPitch&&(smoothLift||abs(dz)>1e-6)){
            double t=clamp((log10(std::max(1.,cam.alt-cam.ground))-2.3)/4.3,0.,1.);
            cam.pitch=5+85*t*t;
        }
    }
    if(held(VK_LEFT)||held(VK_RIGHT)||held(VK_UP)||held(VK_DOWN)){
        cam.heading+=dt*55*(held(VK_RIGHT)-held(VK_LEFT));
        cam.pitch+=dt*55*(held(VK_DOWN)-held(VK_UP));autoPitch=false;
    }
}

void stopTour(){if(tour){tour=false;show=true;zoom=0;}}
LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_KEYDOWN||m==WM_LBUTTONDOWN||m==WM_RBUTTONDOWN||m==WM_MOUSEWHEEL)redraw=true;
    switch(m){
    case WM_SETCURSOR:
        if(LOWORD(l)==HTCLIENT&&!dragging&&active<0&&scrollGrab<0){
            POINT p;GetCursorPos(&p);ScreenToClient(h,&p);
            int id=topAt(p.x,p.y);
            if(id>0){
                auto& tool=detached[id-1];
                int e=tool.hit(p.x,p.y);
                if(!e&&tool.units(p.y-tool.y)<48&&tool.units(p.x-tool.x)<tool.w()-166)e=MovePanel;
                if(e){panelDrag.cursor(p.x,p.y,e);return TRUE;}
            }else if(panelDrag.cursor(p.x,p.y))return TRUE;
        }
        break;
    case WM_CLOSE:running=false;return 0;
    case WM_ERASEBKGND:return 1;
    case WM_GETMINMAXINFO:((MINMAXINFO*)l)->ptMinTrackSize={680,470};return 0;
    case WM_SYSKEYDOWN:
        if(w==VK_RETURN&&(l&(1<<29))){toggleFullscreen();return 0;}
        break;
    case WM_CHAR:
        if(quickUI.handleChar(w)){redraw=true;return 0;}
        break;
    case WM_KEYDOWN:{
        bool ctrl=(GetKeyState(VK_CONTROL)&0x8000)!=0;
        bool shift=(GetKeyState(VK_SHIFT)&0x8000)!=0;
        if(grab.id||panelDrag.edges)return 0;
        if(quickUI.handleKey(w,ctrl,shift)){redraw=true;return 0;}
        if(ctrl&&w=='F'){stopTour();quickUI.open(QuickMode::Search);return 0;}
        if(ctrl&&w=='E'){stopTour();quickUI.open(QuickMode::Examples);return 0;}
        if(w==VK_OEM_4&&editing<0){stopTour();quickUI.stepExample(-1);return 0;}
        if(w==VK_OEM_6&&editing<0){stopTour();quickUI.stepExample(1);return 0;}
        if((ctrl&&w=='H')||(w==VK_OEM_2&&editing<0)){stopTour();quickUI.open(QuickMode::Help);return 0;}
        if(ctrl&&w=='Z'&&editing<0){stopTour();undoEdit();return 0;}
        if(ctrl&&w=='Y'&&editing<0){stopTour();redoEdit();return 0;}
        if(ctrl&&shift&&w=='R'&&editing<0){stopTour();resetPage(layerOrder.back()?layerOrder.back()-1:page);return 0;}
        if(w==VK_F1){stopTour();openPage(page);return 0;}
        if(w==VK_F3&&ctrl){
            stopTour();layerOrder={0};detached={};show=true;editing=-1;
            dock={};uiScroll=0;dock.fit();savePanels();return 0;
        }
        if(toolKey(layerOrder.back(),w,ctrl))return 0;
        if(w==VK_F3){
            stopTour();ReleaseCapture();dock={};dock.fit();dock.save();uiScroll=0;
            uiPointer(mouseX,mouseY);show=true;return 0;
        }
        if(panelDrag.edges)return 0;
        if(GetKeyState(VK_CONTROL)&0x8000){
            if(w==VK_OEM_PLUS||w==VK_ADD||w==VK_OEM_MINUS||w==VK_SUBTRACT||w=='0'||w==VK_NUMPAD0){
                stopTour();
                int value=(w=='0'||w==VK_NUMPAD0)?100:uiPercent()+((w==VK_OEM_PLUS||w==VK_ADD)?25:-25);
                setUIScale(value);return 0;
            }
        }
        if(w==VK_F2){stopTour();setUIScale(uiPercent()>=std::min(300,W/80*25)?100:uiPercent()+25);return 0;}
        if(show&&(w==VK_NEXT||w==VK_PRIOR)){
            uiScroll=clamp(uiScroll+(w==VK_NEXT?1:-1)*std::max(30,uiBottom()-115),0,maxScroll());
            uiPointer(mouseX,mouseY);return 0;
        }
        if(editing>=0){editKey(w);return 0;}
        if(l&(1u<<30))return 0;
        if(w=='T'){
            if(tour)stopTour();
            else {tour=true;shotIndex=0;tourTime=0;paused=false;show=false;}
            return 0;
        }
        if(w!=VK_SPACE&&w!=VK_F12&&w!='H')stopTour();
        if(w=='J'||w=='K'||w=='G'||w=='B'||w=='C'||w=='L'||w=='Y'||w=='P'||w=='I'||w=='M'||w=='O')
            raisePanel(0);
        if(w=='V'){mapMode=(mapMode+1)%3;if(show&&page<11)page=11;}
        if(w=='J'){show=true;page=13;}
        if(w=='K'){show=true;page=14;}
        if(w=='G'){show=true;page=12;}
        if(w=='B'){show=true;page=11;}
        if(w==VK_F7){adaptive=!adaptive;notify(adaptive?"Adaptive resolution":"Native resolution");}
        if(w==VK_F5)storeScene();
        if(w==VK_F6){
            static int index=0;
            const char* names[]={"Regrowth","Watershed","Trail","Grove","Dawn","Cloudbreak","Summit","Amber","Glacier","Squall","Woodland"};
            std::string name=names[index++%std::size(names)];
            mapMode=0;
            if(name=="Regrowth")page=12;
            if(name=="Watershed")page=11;
            notify(loadScene("Examples/"+name+".ini")?"Example   "+name:"Example missing");
        }
        if(w=='C'){show=true;page=15;}
        if(w=='L'){show=true;page=16;}
        if(w=='Y'){show=true;page=17;}
        if(w=='P'){show=true;page=18;}
        if(w=='I'){show=true;page=21;}
        if(w==VK_F4){
            static int index=0;
            int id=index++%std::size(leafScenes);
            show=true;
            notify(leafScene(id)?leafScenes[id]:"Example missing");
        }
        if(w=='M'){show=true;page=20;}
        if(w==VK_F11){
            static int index=0;
            int id=index++%std::size(closeups);
            show=true;
            notify(macroScene(id)?closeups[id]:"Example missing");
        }
        if(w=='O'){show=true;page=19;}
        if(w=='Z'){mapMode=mapMode==3?0:3;page=17;}
        if(w=='9'){
            show=true;mapMode=0;page=19;
            notify(loadScene("Examples/Outcrop.ini")?"Outcrop":"Example missing");
        }
        if(w==VK_HOME){
            double now=climate::system.data.hours+climate::system.data.remaining;
            world.solarMode=1;
            world.startUTC=float(seasons::wrap(12-cam.lon/15-climate::sky().correction-now,24));
            refreshForest=true;notify("Local noon");
        }
        if(w==VK_F10){
            static int index=0;
            const char* names[]={"Spring","Summer","Autumn","Winter","Night"};
            std::string name=names[index++%std::size(names)];
            show=true;page=17;mapMode=0;
            notify(loadScene("Examples/"+name+".ini")?name:"Example missing");
        }
        if(w==VK_F8){
            static int index=0;
            int id=index++%std::size(climates);
            show=true;
            notify(weatherScene(id)?climates[id]:"Example missing");
        }
        if(w==VK_F9)restoreScene();
        if(w==VK_ESCAPE)running=false;
        if(w=='H'||w==VK_TAB)show=!show;
        if(w=='N'||w=='R')newSeed(w=='R');
        if(w==VK_SPACE)paused=!paused;
        if(w==VK_F12)shot=true;
        if(w>='6'&&w<='8'){page=w=='8'?14:13;zoom=0;autoPitch=false;jump(int(w-'0'));}
        if(w>='1'&&w<='5'){zoom=0;autoPitch=true;jump(int(w-'0'));}
        return 0;
    }
    case WM_MOUSEWHEEL:{
        if(panelDrag.edges||grab.id)return 0;
        stopTour();
        float steps=GET_WHEEL_DELTA_WPARAM(w)/120.f;
        POINT point{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&point);
        if(quickUI.handleWheel(point.x,point.y,steps))return 0;
        uiPointer(point.x,point.y);
        int id=topAt(point.x,point.y);
        if(id>0){toolWheel(id,point.x,point.y,int(w),steps);return 0;}
        if(w&MK_CONTROL){
            static float wheel=0;wheel+=steps;
            int ticks=int(wheel);wheel-=ticks;
            if(ticks)setUIScale(uiPercent()+25*ticks,point.y);
            return 0;
        }
        if(dock.contains(point.x,point.y)){
            if(maxScroll()&&!(w&MK_SHIFT)){
                uiScroll=clamp(uiScroll-int(round(steps*52)),0,maxScroll());
                uiPointer(point.x,point.y);
            }else if(over(31,startY,258,rowH*8)){
                pushUndo();
                auto& s=sliders[page*8+(my-startY)/rowH];
                s.set(s.value()+(s.hi-s.lo)*steps*(w&MK_SHIFT?.001f:.01f));
            }
            return 0;
        }
        zoom=clamp(zoom+.33*steps,-3.,3.);return 0;
    }
    case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:
        stopTour();uiPointer(GET_X_LPARAM(l),GET_Y_LPARAM(l));
        if(grab.id||panelDrag.edges)return 0;
        if(quickUI.handleMouseDown(mouseX,mouseY,m==WM_RBUTTONDOWN,(w&MK_SHIFT)!=0))return 0;
        if(int id=topAt(mouseX,mouseY);id>0){
            toolDown(id,mouseX,mouseY,m==WM_RBUTTONDOWN);return 0;
        }else if(!id)raisePanel(0);
        if(m==WM_LBUTTONDOWN){
            int edge=panelDrag.hit(mouseX,mouseY);
            if(edge){panelDrag.begin(edge,mouseX,mouseY);return 0;}
        }
        if(dock.contains(mouseX,mouseY)&&dock.localY(mouseY)<64){
            if(dock.localY(mouseY)>=24&&dock.localY(mouseY)<56){
                int hx=dock.localX(mouseX)-dock.w()+288;
                if(hx>=140&&hx<176)setUIScale(uiPercent()-25);
                else if(hx>=180&&hx<250)setUIScale(100);
                else if(hx>=254&&hx<290)setUIScale(uiPercent()+25);
            }
            return 0;
        }
        if(dock.contains(mouseX,mouseY)&&dock.localY(mouseY)<headerEnd){
            int x=dock.localX(mouseX),end=16+dock.w();
            if(x>=end-180&&x<end-158)quickUI.stepExample(-1);
            else if(x>=end-155&&x<end-101)quickUI.open(QuickMode::Examples);
            else if(x>=end-98&&x<end-76)quickUI.stepExample(1);
            else if(x>=end-70&&x<end-12)openPage(page);
            return 0;
        }
        if(dock.contains(mouseX,mouseY)&&maxScroll()&&dock.localX(mouseX)>=dock.w()+2&&my>=16){
            int pos=dock.localY(mouseY);
            if(pos>=thumbY()&&pos<thumbY()+thumbHeight()){
                scrollGrab=pos-thumbY();SetCapture(h);
            }else uiScroll=clamp(uiScroll+(pos<thumbY()?-1:1)*std::max(30,uiBottom()-110),0,maxScroll());
            return 0;
        }
        SetCapture(h);
        entered.clear();editing=-1;
        if(show&&over(16,16,288,660)){
            bool pop=m==WM_RBUTTONDOWN||(w&MK_SHIFT);
            // Resolve the tab before dispatching controls. A secondary click
            // opens the chosen tool without changing the main page.
            int tab=-1;
            for(int i=0;i<10;i++)if(over(33+i%5*52,199+i/5*33,47,30))tab=i;
            if(page==20&&over(33,615,254,21))tab=21;
            if(over(119,585,54,30))tab=19;
            if(over(177,585,53,30))tab=13;
            if(over(233,585,54,30))tab=14;
            if(over(33,28,78,30))tab=21;
            if(over(115,28,56,30))tab=17;
            if(over(175,28,54,30))tab=10;
            if(over(233,28,55,30))tab=18;
            if(cam.alt<10000&&over(114,70,25,30))tab=20;
            if(over(144,70,69,30))tab=11;
            if(over(217,70,70,30))tab=12;
            if(over(177,166,53,30))tab=15;
            if(over(233,166,54,30))tab=16;
            if(tab>=0){
                if(pop){ReleaseCapture();openPage(tab);return 0;}
                page=tab;
            }
            for(int i=0;i<8;i++){
                int y=startY+rowH*i,id=page*8+i;
                if(over(31,y,258,rowH)){
                    if(m==WM_RBUTTONDOWN){pushUndo();sliders[id].set(Simulation{}.*(sliders[id].member));}
                    else if(my<y+19&&mx>=173)editing=id;
                    else {pushUndo();active=id;slide();}
                }
            }
            if(over(33,166,142,30))editing=seedField;
            if(over(33,551,70,30))slot=slot%5+1;
            if(over(108,551,86,30))storeScene();
            if(over(199,551,88,30))restoreScene();
            for(int i=0;i<5;i++)if(over(33+52*i,126,47,30)){autoPitch=true;zoom=0;jump(i+1);}
            
        }else{dragging=true;lookMode=m==WM_RBUTTONDOWN||cam.alt<1000000;}
        return 0;
    case WM_MOUSEMOVE:{
        int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l),dx=x-mouseX,dy=y-mouseY;
        if(quickUI.handleMouseMove(x,y))return 0;
        if(grab.id){toolMove(x,y);return 0;}
        if(panelDrag.edges){panelDrag.update(x,y);return 0;}
        if(scrollGrab>=0){
            int extent=std::max(1,uiBottom()-headerEnd-thumbHeight());
            uiScroll=clamp((dock.localY(y)-headerEnd-scrollGrab)*maxScroll()/extent,0,maxScroll());redraw=true;
        }
        uiPointer(x,y);
        if(active>=0){slide();redraw=true;}
        if(dragging){
            preset=0;
            if(lookMode){
                cam.heading+=dx*.25;cam.pitch+=dy*.18;autoPitch=false;
            }else{
                double d=cam.alt*2*fovTan/std::max(H,1);
                cam.travel(-dx*d,dy*d);cam.update();
            }
        }
        return 0;
    }
    case WM_LBUTTONUP:case WM_RBUTTONUP:case WM_CAPTURECHANGED:
        if(grab.id){grab={};savePanels();}
        panelDrag.end();active=-1;scrollGrab=-1;dragging=false;if(m!=WM_CAPTURECHANGED)ReleaseCapture();return 0;
    }
    return DefWindowProc(h,m,w,l);
}
