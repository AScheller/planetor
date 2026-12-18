#pragma once
// The overlay texture contains just the panel. Its position on the screen
// can change every frame without touching the raster or upload buffer.
void savePanels();
void loadPanels(std::istream&);
constexpr int headerEnd=98,bodyOffset=headerEnd-16;
bool redraw=true,saveZoom=false;
int requestedUI=100,uiScroll=0,mouseX=-1,mouseY=-1,scrollGrab=-1;
int uiPercent(){return std::min(requestedUI,std::max(100,(W/80)*25));}
int uiPx(int v){return MulDiv(v,uiPercent(),100);}
int uiCoord(int p){return int(floor(p*100./uiPercent()));}

struct PanelLayout{
    int width=320,height=0; // logical units, zero height fits the viewport
    int x=16,y=16;
    int maxWidth()const{return std::max(288,uiCoord(std::min(UIW,W)));}
    int maxHeight()const{return std::min(742,uiCoord(H));}
    int w()const{return clamp(width,288,maxWidth());}
    int h()const{return clamp(height?height:uiCoord(H*9/10),std::min(148,maxHeight()),maxHeight());}
    int pxW()const{return uiPx(w());}
    int pxH()const{return uiPx(h());}
    void fit(){
        x=clamp(x,0,std::max(0,W-pxW()));
        y=clamp(y,0,std::max(0,H-pxH()));
        uiLeft=x;uiTop=y;
        uiScroll=clamp(uiScroll,0,742-h());
    }
    void save()const{
        savePanels();
    }
    // Stretch tracks and tab rectangles. Glyphs keep their native aspect.
    int mapX(int logical)const{return 16+MulDiv(logical-16,w(),288);}
    int screenX(int logical)const{return x+uiPx(mapX(logical)-16);}
    int screenY(int logical)const{return y+uiPx(logical-16);}
    int localX(int screen)const{return 16+uiCoord(screen-x);}
    int localY(int screen)const{return 16+uiCoord(screen-y);}
    bool contains(int sx,int sy)const{return show&&sx>=x&&sy>=y&&sx<x+pxW()&&sy<y+pxH();}
} dock;
bool bodyLayout=false;
int drawX(int x){return bodyLayout?dock.mapX(x):x;}
int uiBottom(){return 16+dock.h();}
int maxScroll(){return 758-uiBottom();}
int thumbHeight(){return std::max(20,(uiBottom()-headerEnd)*(uiBottom()-headerEnd)/660);}
int thumbY(){return headerEnd+uiScroll*(uiBottom()-headerEnd-thumbHeight())/std::max(1,maxScroll());}
void uiPointer(int x,int y){
    mouseX=x;mouseY=y;
    mx=16+int(floor((x-dock.x)*288./dock.pxW()));
    int logical=dock.localY(y);
    my=logical>=headerEnd&&logical<uiBottom()?logical-bodyOffset+uiScroll:-1;
}

enum Border { LeftEdge=1,RightEdge=2,TopEdge=4,BottomEdge=8,MovePanel=16 };
struct PanelDrag{
    int edges=0,sx=0,sy=0;
    RECT start{};
    int hit(int x,int y)const{
        if(!show)return 0;
        int dx=x-dock.x,dy=y-dock.y,w=dock.pxW(),h=dock.pxH();
        if(dx< -3||dy< -3||dx>=w+3||dy>=h+3)return 0;
        int corner=uiPx(12);
        bool beside=dx<corner||dx>=w-corner,above=dy<corner||dy>=h-corner;
        int band=beside&&above?corner:std::max(4,uiPx(3));
        int edge=(dx<band?LeftEdge:dx>=w-band?RightEdge:0)|
                 (dy<band?TopEdge:dy>=h-band?BottomEdge:0);
        if(edge)return edge;
        if(dy<uiPx(48)&&dx<w-uiPx(164))return MovePanel;
        return 0;
    }
    bool cursor(int x,int y,int forced=0)const{
        int e=forced?forced:edges?edges:hit(x,y);
        if(!e)return false;
        int type=e==MovePanel?32646:e<4?32644:!(e&3)?32645:
                 (e==(LeftEdge|TopEdge)||e==(RightEdge|BottomEdge))?32642:32643;
        SetCursor(LoadCursorW(nullptr,MAKEINTRESOURCEW(type)));return true;
    }
    void begin(int e,int x,int y){
        edges=e;sx=x;sy=y;
        start={dock.x,dock.y,dock.x+dock.pxW(),dock.y+dock.pxH()};
        active=-1;dragging=false;scrollGrab=-1;zoom=0;
        SetCapture(window);
    }
    void update(int x,int y){
        int dx=x-sx,dy=y-sy;
        if(edges==MovePanel){
            dock.x=int(start.left)+dx;dock.y=int(start.top)+dy;
        }else{
            int l=start.left,r=start.right,t=start.top,b=start.bottom;
            if(edges&3){
                int width=(edges&LeftEdge)?r-std::max(0,l+dx):std::min(W,r+dx)-l;
                dock.width=clamp(MulDiv(width,100,uiPercent()),288,dock.maxWidth());
                if(edges&LeftEdge)dock.x=r-dock.pxW();
            }
            if(edges&12){
                int height=(edges&TopEdge)?b-std::max(0,t+dy):std::min(H,b+dy)-t;
                dock.height=clamp(MulDiv(height,100,uiPercent()),148,std::max(148,dock.maxHeight()));
                if(edges&TopEdge)dock.y=b-dock.pxH();
            }
            redraw=true;
        }
        dock.fit();uiPointer(x,y);cursor(x,y);
    }
    void end(){
        if(edges){edges=0;dock.save();redraw=true;}
    }
} panelDrag;

void setUIScale(int value,int focus=-1){
    int before=dock.localY(focus);
    requestedUI=clamp(value,100,300);
    dock.fit();
    if(before>=headerEnd&&focus>=0)uiScroll+=before-dock.localY(focus);
    if(value==100&&focus<0)uiScroll=0;
    dock.fit();uiPointer(mouseX,mouseY);
    show=true;redraw=true;scrollGrab=-1;active=-1;zoom=0;
    dock.save();
}
void initZoom(bool interactive,int arg){
    saveZoom=interactive;
    if(interactive){
        requestedUI=clamp(std::max(150,int(GetDpiForWindow(window))*100/96),150,300);
        std::ifstream in("Planetor-UI.ini");
        int n,x,y,w,h;
        if(in>>n)requestedUI=clamp(n,100,300);
        if(in>>x>>y>>w>>h)dock={clamp(w,288,UIW),clamp(h,0,742),x,y};
        loadPanels(in);
    }
    if(arg)requestedUI=clamp(arg,100,300);
    dock.fit();
}
