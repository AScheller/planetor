#pragma once
#include <cctype>
// Lightweight centered modal overlays (Parameter Search, Examples Browser, Shortcut Help)
// and Borderless Fullscreen toggling. Zero GPU/CPU cost when closed.
enum class QuickMode { None, Search, Examples, Help };

struct QuickUI {
    QuickMode mode=QuickMode::None;
    std::string query;
    std::vector<int> matches;
    std::vector<std::string> exampleNames;
    int selected=0,scroll=0,hover=-1;
    bool dirty=true;
    int pxW=0,pxH=0,pxX=0,pxY=0,scalePct=100;

    static std::string lower(const std::string& s){
        std::string out;out.reserve(s.size());
        for(unsigned char c:s)out.push_back(char(std::tolower(c)));
        return out;
    }
    void refreshExamples(){
        exampleNames.clear();
        std::error_code ec;
        if(std::filesystem::exists("Examples",ec)){
            for(auto& e:std::filesystem::directory_iterator("Examples",ec)){
                if(e.is_regular_file()&&e.path().extension()==".ini")
                    exampleNames.push_back(e.path().stem().string());
            }
        }
        std::sort(exampleNames.begin(),exampleNames.end());
    }
    void refreshMatches(){
        matches.clear();
        std::string q=lower(query);
        for(int i=0;i<int(std::size(sliders));i++){
            if(q.empty()){matches.push_back(i);continue;}
            std::string hay=lower(std::string(panels[i/8])+" "+sliders[i].title+" "+sliders[i].key);
            if(hay.find(q)!=std::string::npos)matches.push_back(i);
        }
        selected=clamp(selected,0,std::max(0,int(matches.size())-1));
        scroll=0;
    }
    void open(QuickMode next){
        if(mode==next){close();return;}
        mode=next;selected=0;scroll=0;hover=-1;dirty=true;editing=-1;entered.clear();
        if(mode==QuickMode::Search){query.clear();refreshMatches();}
        if(mode==QuickMode::Examples)refreshExamples();
    }
    void close(){
        if(mode==QuickMode::None)return;
        mode=QuickMode::None;
        modalImage.w=modalImage.h=0;
        modalImage.rgb.clear();
        dirty=true;redraw=true;
    }
    bool active()const{return mode!=QuickMode::None;}
    int itemCount()const{
        return mode==QuickMode::Search?int(matches.size()):
               mode==QuickMode::Examples?int(exampleNames.size()):0;
    }
    int logicalW()const{return mode==QuickMode::Help?760:520;}
    int logicalH()const{return mode==QuickMode::Help?464:460;}
    int visibleRows()const{return mode==QuickMode::Examples?18:10;} // Examples uses 2 columns x 9 rows
    void ensureVisible(){
        if(mode==QuickMode::Search){
            int rows=visibleRows();
            if(selected<scroll)scroll=selected;
            if(selected>=scroll+rows)scroll=selected-rows+1;
            scroll=clamp(scroll,0,std::max(0,int(matches.size())-rows));
        }else if(mode==QuickMode::Examples){
            int row=selected/2,rows=9,totalRows=(int(exampleNames.size())+1)/2;
            if(row<scroll)scroll=row;
            if(row>=scroll+rows)scroll=row-rows+1;
            scroll=clamp(scroll,0,std::max(0,totalRows-rows));
        }
    }
    void activateItem(int index,bool popWindow=false){
        if(mode==QuickMode::Search){
            if(index<0||index>=int(matches.size()))return;
            int sliderId=matches[index];
            int targetPage=sliderId/8;
            close();
            show=true;
            if(popWindow)openPage(targetPage);
            else{page=targetPage;raisePanel(0);redraw=true;}
            notify(std::string(panels[targetPage])+" -> "+sliders[sliderId].title);
        }else if(mode==QuickMode::Examples){
            if(index<0||index>=int(exampleNames.size()))return;
            std::string name=exampleNames[index];
            close();
            mapMode=0;
            bool ok=loadScene("Examples/"+name+".ini");
            notify(ok?"Example   "+name:"Example missing");
            redraw=true;
        }
    }
    bool handleKey(WPARAM key,bool ctrl,bool shift){
        if(!active())return false;
        if(key==VK_ESCAPE){close();return true;}
        if(ctrl&&key=='F'){open(QuickMode::Search);return true;}
        if(ctrl&&key=='E'){open(QuickMode::Examples);return true;}
        if((ctrl&&key=='H')||key==VK_OEM_2){open(QuickMode::Help);return true;}
        if(mode==QuickMode::Help){
            if(key==VK_RETURN||key==VK_SPACE){close();return true;}
            return true;
        }
        int count=itemCount();
        if(key==VK_RETURN&&count>0){activateItem(selected,shift);return true;}
        if(key==VK_DOWN&&count>0){
            selected=std::min(count-1,selected+(mode==QuickMode::Examples?2:1));
            ensureVisible();dirty=true;return true;
        }
        if(key==VK_UP&&count>0){
            selected=std::max(0,selected-(mode==QuickMode::Examples?2:1));
            ensureVisible();dirty=true;return true;
        }
        if(mode==QuickMode::Examples&&key==VK_RIGHT&&selected+1<count){selected++;ensureVisible();dirty=true;return true;}
        if(mode==QuickMode::Examples&&key==VK_LEFT&&selected>0){selected--;ensureVisible();dirty=true;return true;}
        if(key==VK_NEXT&&count>0){
            selected=std::min(count-1,selected+(mode==QuickMode::Examples?10:8));
            ensureVisible();dirty=true;return true;
        }
        if(key==VK_PRIOR&&count>0){
            selected=std::max(0,selected-(mode==QuickMode::Examples?10:8));
            ensureVisible();dirty=true;return true;
        }
        if(mode==QuickMode::Search&&key==VK_BACK){
            if(!query.empty()){query.pop_back();selected=0;refreshMatches();dirty=true;}
            return true;
        }
        return true;
    }
    bool handleChar(WPARAM ch){
        if(mode!=QuickMode::Search)return false;
        if(ch>=32&&ch<127&&query.size()<32){
            query.push_back(char(ch));
            selected=0;refreshMatches();dirty=true;
            return true;
        }
        return true;
    }
    int hitItem(int sx,int sy)const{
        if(!active()||sx<pxX||sy<pxY||sx>=pxX+pxW||sy>=pxY+pxH)return -1;
        int lx=int(floor((sx-pxX)*100./scalePct));
        int ly=int(floor((sy-pxY)*100./scalePct));
        if(mode==QuickMode::Search){
            if(ly<98||ly>=98+10*32||lx<16||lx>=logicalW()-16)return -1;
            int idx=scroll+(ly-98)/32;
            return idx<int(matches.size())?idx:-1;
        }
        if(mode==QuickMode::Examples){
            if(ly<62||ly>=62+9*38||lx<16||lx>=logicalW()-16)return -1;
            int col=(lx-16)>=((logicalW()-32)/2)?1:0;
            int row=scroll+(ly-62)/38;
            int idx=row*2+col;
            return idx<int(exampleNames.size())?idx:-1;
        }
        return -1;
    }
    bool handleMouseMove(int sx,int sy){
        if(!active())return false;
        int h=hitItem(sx,sy);
        if(h!=hover){hover=h;if(h>=0)selected=h;dirty=true;}
        return true;
    }
    bool handleMouseDown(int sx,int sy,bool rightClick,bool shift){
        if(!active())return false;
        if(sx<pxX||sy<pxY||sx>=pxX+pxW||sy>=pxY+pxH){close();return true;}
        int lx=int(floor((sx-pxX)*100./scalePct));
        int ly=int(floor((sy-pxY)*100./scalePct));
        if(ly<44&&lx>=logicalW()-42){close();return true;}
        int idx=hitItem(sx,sy);
        if(idx>=0)activateItem(idx,rightClick||shift);
        return true;
    }
    bool handleWheel(float steps){
        if(!active())return false;
        int delta=steps>0?-1:1;
        if(mode==QuickMode::Search){
            int maxS=std::max(0,int(matches.size())-10);
            scroll=clamp(scroll+delta*2,0,maxS);
            dirty=true;
        }else if(mode==QuickMode::Examples){
            int maxS=std::max(0,(int(exampleNames.size())+1)/2-9);
            scroll=clamp(scroll+delta*2,0,maxS);
            dirty=true;
        }
        return true;
    }
    void paint(){
        if(!active()){
            if(modalImage.w){modalImage.w=modalImage.h=0;modalImage.rgb.clear();}
            return;
        }
        static HDC surface=nullptr;
        static DWORD* bits=nullptr;
        if(!surface){
            BITMAPINFO info{};info.bmiHeader={40,UIW,-1088,1,32,BI_RGB};
            surface=CreateCompatibleDC(nullptr);
            auto bmp=CreateDIBSection(surface,&info,DIB_RGB_COLORS,(void**)&bits,nullptr,0);
            if(!bmp)throw std::runtime_error("Quick overlay allocation failed");
            SelectObject(surface,bmp);SetBkMode(surface,TRANSPARENT);
        }
        int lw=logicalW(),lh=logicalH();
        int maxScaleW=std::max(75,(std::min(W-24,UIW)*100)/lw);
        int maxScaleH=std::max(75,(std::min(H-24,1088)*100)/lh);
        int sc=clamp(std::min({uiPercent(),maxScaleW,maxScaleH}),75,150);
        int newW=std::min(UIW,MulDiv(lw,sc,100));
        int newH=std::min(1088,MulDiv(lh,sc,100));
        int newX=std::max(0,(W-newW)/2);
        int newY=std::max(0,(H-newH)/2);
        if(!dirty&&newW==pxW&&newH==pxH&&newX==pxX&&newY==pxY&&sc==scalePct)return;
        dirty=false;pxW=newW;pxH=newH;pxX=newX;pxY=newY;scalePct=sc;

        auto prev=canvas;canvas=surface;
        bool prevBody=bodyLayout;bodyLayout=false;
        SetMapMode(canvas,MM_ANISOTROPIC);
        SetWindowExtEx(canvas,100,100,nullptr);SetViewportExtEx(canvas,sc,sc,nullptr);
        SetViewportOrgEx(canvas,0,0,nullptr);

        auto mlabel=[&](int x,int y,const char* s,COLORREF color,int fnt,int w,UINT align=DT_LEFT){
            SelectObject(canvas,fonts[fnt]);SetTextColor(canvas,color);
            RECT r{x,y,x+w,y+26};
            DrawTextA(canvas,s,-1,&r,DT_SINGLELINE|DT_NOPREFIX|align);
        };
        box(0,0,lw,lh,accent);box(2,2,lw-4,lh-4,ink);
        box(2,2,lw-4,44,panel);box(2,46,lw-4,1,stroke);
        const char* heading=mode==QuickMode::Search?"Parameter Search   (Ctrl+F)":
                            mode==QuickMode::Examples?"Examples Browser   (Ctrl+E)":
                            "Planetor Shortcuts & Controls   (?)";
        mlabel(16,12,heading,accent,0,lw-64);
        box(lw-38,9,28,28,ink);mlabel(lw-38,13,"x",paper,0,28,DT_CENTER);

        char buf[128];
        if(mode==QuickMode::Search){
            box(16,56,lw-32,32,panel);box(17,57,lw-34,30,ink);
            std::string prompt=query.empty()?"Type to filter 176 parameters (e.g. snow, wind, leaf)...":(query+"_");
            mlabel(24,63,prompt.c_str(),query.empty()?soft:accent,0,lw-48);
            int rows=10;
            for(int r=0;r<rows;r++){
                int idx=scroll+r;
                if(idx>=int(matches.size()))break;
                int id=matches[idx];
                int y=98+r*32;
                bool sel=idx==selected;
                box(16,y,lw-32,29,sel?stroke:panel);
                box(22,y+5,72,19,sel?accent:ink);
                mlabel(22,y+7,panels[id/8],sel?ink:accent,2,72,DT_CENTER);
                mlabel(104,y+6,sliders[id].title,sel?accent:paper,0,lw-250);
                sprintf_s(buf,sliders[id].fmt,sliders[id].value());
                mlabel(lw-146,y+7,buf,sel?paper:soft,3,120,DT_RIGHT);
            }
            if(matches.empty())mlabel(24,112,"No matching parameters.",soft,0,lw-48);
            sprintf_s(buf,"%u matches  |  Enter/Click: Jump  |  Shift+Click: Window  |  Esc: Close",unsigned(matches.size()));
            mlabel(16,lh-28,buf,soft,2,lw-32);
        }else if(mode==QuickMode::Examples){
            int colW=(lw-40)/2;
            for(int r=0;r<9;r++)for(int c=0;c<2;c++){
                int idx=(scroll+r)*2+c;
                if(idx>=int(exampleNames.size()))continue;
                int x=16+c*(colW+8),y=62+r*38;
                bool sel=idx==selected;
                box(x,y,colW,32,sel?accent:panel);
                mlabel(x+12,y+7,exampleNames[idx].c_str(),sel?ink:paper,0,colW-20);
            }
            if(exampleNames.empty())mlabel(24,80,"No .ini files found in Examples/.",soft,0,lw-48);
            sprintf_s(buf,"%u scenes in Examples/  |  Click or Enter: Load  |  Wheel: Scroll  |  Esc: Close",unsigned(exampleNames.size()));
            mlabel(16,lh-28,buf,soft,2,lw-32);
        }else{
            struct Row{const char* k;const char* d;};
            static const Row left[]={
                {"W A S D / Q E","Fly & altitude (Shift fast, Ctrl slow)"},
                {"Left / Right drag","Spin globe / steer camera"},
                {"Mouse wheel","Zoom altitude (Shift: fine slider)"},
                {"1 - 5","Orbit, Limb, Alpine, Forest, Sunset"},
                {"6 / 7 / 8 / 9","River, Lake, Roots, Outcrop"},
                {"T / Space","20s Auto-Tour / Pause simulation"},
                {"N / R","New random seed / Reset planet"},
                {"Home / Z","Local solar noon / Climate map"},
                {"V / F7 / F12","Hydrology / Adaptive / Capture"},
            };
            static const Row right[]={
                {"H or Tab","Show / hide editor interface"},
                {"F1 / Right-click","Detach page into floating window"},
                {"F2 / Ctrl +/- / 0","Zoom focused window (100-300%)"},
                {"F3 / Ctrl+F3","Reset window / reset all windows"},
                {"F5 / F9","Save / Load scene slot (1-5)"},
                {"Ctrl + F","Parameter Search (176 sliders)"},
                {"Ctrl + E","Examples Browser (28 scenes)"},
                {"Ctrl+Z / Ctrl+Y","Undo / Redo parameter edits"},
                {"Ctrl+Shift+R","Reset current page to defaults"},
                {"Alt + Enter","Toggle borderless fullscreen"},
            };
            mlabel(20,58,"FLIGHT & WORLD",accent,2,340);
            for(int i=0;i<int(std::size(left));i++){
                int y=82+i*35;
                box(20,y,126,24,panel);mlabel(26,y+4,left[i].k,accent,2,116);
                mlabel(154,y+4,left[i].d,paper,2,220);
            }
            int rx=386;
            mlabel(rx,58,"EDITOR & v13 TOOLS",accent,2,340);
            for(int i=0;i<int(std::size(right));i++){
                int y=82+i*35;
                box(rx,y,126,24,panel);mlabel(rx+6,y+4,right[i].k,accent,2,116);
                mlabel(rx+134,y+4,right[i].d,paper,2,226);
            }
            mlabel(20,lh-26,"Planetor Open Source (MIT)  |  vibecodingpraxis.de  |  Esc or ? to close",soft,2,lw-40);
        }

        GdiFlush();
        bodyLayout=prevBody;canvas=prev;
        modalImage.x=pxX;modalImage.y=pxY;modalImage.w=pxW;modalImage.h=pxH;
        modalImage.rgb.resize(size_t(pxW)*pxH);
        for(int y=0;y<pxH;y++)memcpy(modalImage.rgb.data()+y*pxW,bits+y*UIW,pxW*4);
        ++modalImage.revision;
    }
} quickUI;

bool isFullscreen=false;
WINDOWPLACEMENT savedPlacement{sizeof(WINDOWPLACEMENT)};
void toggleFullscreen(){
    DWORD style=DWORD(GetWindowLongPtrW(window,GWL_STYLE));
    if(!isFullscreen){
        MONITORINFO mi{sizeof(MONITORINFO)};
        if(GetWindowPlacement(window,&savedPlacement)&&
           GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTOPRIMARY),&mi)){
            SetWindowLongPtrW(window,GWL_STYLE,style&~WS_OVERLAPPEDWINDOW);
            SetWindowPos(window,HWND_TOP,mi.rcMonitor.left,mi.rcMonitor.top,
                mi.rcMonitor.right-mi.rcMonitor.left,mi.rcMonitor.bottom-mi.rcMonitor.top,
                SWP_NOOWNERZORDER|SWP_FRAMECHANGED);
            isFullscreen=true;
            notify("Fullscreen (Alt+Enter)");
        }
    }else{
        SetWindowLongPtrW(window,GWL_STYLE,style|WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(window,&savedPlacement);
        SetWindowPos(window,nullptr,0,0,0,0,
            SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOOWNERZORDER|SWP_FRAMECHANGED);
        isFullscreen=false;
        notify("Windowed");
    }
    redraw=true;
    if(quickUI.active())quickUI.dirty=true;
}
