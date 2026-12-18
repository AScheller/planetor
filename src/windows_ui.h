#pragma once
// Each detached editor owns its layout. Only settings and the scene are
// shared. The z-list drives both the final render pass and hit testing.
struct PageWindow{
    int x=-1,y=0,width=310,height=342,scale=125,scroll=0;
    bool dirty=true,focused=false;
    float values[8]{};
    int edit=-1;
    std::string text;
    int pct()const{return std::min(scale,std::max(100,W*100/288));}
    int px(int v)const{return MulDiv(v,pct(),100);}
    int units(int v)const{return int(floor(v*100./pct()));}
    int w()const{return std::min(width,units(std::min(W,UIW)));}
    int h()const{return std::min(height,units(H));}
    int limit()const{return 342-h();}
    int thumb()const{return std::max(16,(h()-48)*(h()-48)/294);}
    int bar()const{return 48+scroll*(h()-48-thumb())/std::max(1,limit());}
    void fit(){
        x=clamp(x,0,std::max(0,W-px(w())));y=clamp(y,0,std::max(0,H-px(h())));
        scroll=clamp(scroll,0,limit());
    }
    void zoomBy(int value,int at=-1){
        int old=units(at-y);
        scale=clamp(value,100,300);fit();
        if(at>=0&&old>=48)scroll+=old-units(at-y);
        fit();dirty=true;
    }
    int hit(int sx,int sy)const{
        int u=sx-x,v=sy-y,r=px(w()),b=px(h());
        if(u<0||v<0||u>=r||v>=b)return -1;
        int c=px(12);
        int edge=(u<c||u>=r-c)&&(v<c||v>=b-c)?c:std::max(4,px(3));
        return (u<edge?LeftEdge:u>=r-edge?RightEdge:0)|
               (v<edge?TopEdge:v>=b-edge?BottomEdge:0);
    }
};
std::array<PageWindow,toolCount> detached;
struct ToolCapture{
    int id=0,mode=0,sx=0,sy=0,x=0,y=0,w=0,h=0,offset=0;
    enum { Scroll=32,SliderDrag=33 };
} grab;
int topAt(int x,int y){
    if(!show)return -1;
    for(auto it=layerOrder.rbegin();it!=layerOrder.rend();++it){
        if(!*it){if(dock.contains(x,y)||panelDrag.hit(x,y))return 0;}
        else if(detached[*it-1].hit(x,y)>=0)return *it;
    }
    return -1;
}
void storePanels(std::ostream& out){
    out<<requestedUI<<"\n"<<dock.x<<" "<<dock.y<<" "<<dock.width<<" "<<dock.height<<"\n";
    out<<"pages1 "<<layerOrder.size()<<" "<<uiScroll<<"\n";
    for(int id:layerOrder)out<<id<<" ";
    out<<"\n";
    for(auto& p:detached)out<<p.x<<" "<<p.y<<" "<<p.width<<" "<<p.height<<" "<<p.scale<<" "<<p.scroll<<"\n";
}
void savePanels(){
    if(!saveZoom)return;
    std::ofstream out("Planetor-UI.ini");storePanels(out);
}
void loadPanels(std::istream& in){
    std::string tag;int count,scroll;
    if(!(in>>tag>>count>>scroll)||tag!="pages1"||count<1||count>toolCount+1)return;
    std::vector<int> order(count);
    bool seen[toolCount+1]{};
    for(auto& id:order){
        if(!(in>>id)||id<0||id>toolCount||seen[id])return;
        seen[id]=true;
    }
    if(!seen[0])return;
    std::array<PageWindow,toolCount> restored;
    for(auto& p:restored){
        if(!(in>>p.x>>p.y>>p.width>>p.height>>p.scale>>p.scroll))return;
        p.width=clamp(p.width,288,UIW);p.height=clamp(p.height,118,342);
        p.scale=clamp(p.scale,100,300);
        if(p.x>=0)p.fit();
    }
    for(int id:order)if(id&&restored[id-1].x<0)return;
    detached=std::move(restored);layerOrder=std::move(order);uiScroll=scroll;
}
void raisePanel(int id){
    if(layerOrder.back()==id)return;
    std::erase(layerOrder,id);layerOrder.push_back(id);redraw=true;
    savePanels();
}
void openPage(int index){
    if(index<0||index>=toolCount)return;
    auto& p=detached[index];
    show=true;editing=-1;entered.clear();zoom=0;
    if(p.x<0){
        p.scale=uiPercent();
        int ordinal=int(layerOrder.size())-1;
        int nx=std::max(1,(W-dock.pxW()-32)/(p.px(p.w())+12));
        int ny=std::max(1,(H-16)/(p.px(p.h())+12));
        int dx=ordinal/ny%nx,dy=ordinal%ny,cascade=ordinal/(nx*ny)*22;
        p.x=dock.x<W/2?dock.x+dock.pxW()+14+dx*(p.px(p.w())+12):16+dx*(p.px(p.w())+12);
        p.x=std::min(p.x,W-p.px(p.w())-16)-cascade;
        p.y=16+dy*(p.px(p.h())+12)+cascade;
    }
    p.fit();p.dirty=true;raisePanel(index+1);
}
void closePage(int id){
    if(!id)return;
    std::erase(layerOrder,id);
    toolImages[id-1].rgb={};detached[id-1].dirty=true;
    editing=-1;entered.clear();redraw=true;savePanels();
}

void paintDetached(){
    if(!show||layerOrder.size()==1)return;
    static HDC surface=nullptr;
    static DWORD* bits=nullptr;
    if(!surface){
        BITMAPINFO info{};info.bmiHeader={40,UIW,-1088,1,32,BI_RGB};
        surface=CreateCompatibleDC(nullptr);
        auto bmp=CreateDIBSection(surface,&info,DIB_RGB_COLORS,(void**)&bits,nullptr,0);
        if(!bmp)throw std::runtime_error("Panel surface allocation failed");
        SelectObject(surface,bmp);SetBkMode(surface,TRANSPARENT);
    }
    for(int id:layerOrder){
        if(!id)continue;
        int index=id-1;
        auto& p=detached[index];p.fit();
        auto& image=toolImages[index];
        image.x=p.x;image.y=p.y;
        bool focused=id==layerOrder.back();
        int edit=focused&&editing>=index*8&&editing<index*8+8?editing:-1;
        if(edit!=p.edit||(edit>=0&&entered!=p.text)||p.focused!=focused)p.dirty=true;
        p.edit=edit;p.text=entered;p.focused=focused;
        for(int i=0;i<8;i++){
            float v=sliders[index*8+i].value();
            if(p.values[i]!=v)p.dirty=true;
            p.values[i]=v;
        }
        int w=p.w(),h=p.h();
        if(!p.dirty&&image.w==p.px(w)&&image.h==p.px(h))continue;
        p.dirty=false;
        auto previous=canvas;canvas=surface;
        SetMapMode(canvas,MM_ANISOTROPIC);
        SetWindowExtEx(canvas,100,100,nullptr);SetViewportExtEx(canvas,p.pct(),p.pct(),nullptr);
        box(0,0,w,h,focused?accent:stroke);box(1,1,w-2,h-2,ink);
        box(1,1,w-2,46,panel);
        for(int i=0;i<3;i++)for(int j=0;j<2;j++)box(10+j*5,17+i*5,2,2,focused?accent:soft);
        label(27,13,panels[index],focused?accent:paper);
        auto key=[&](int fromRight,int width,const char* s){
            box(w-fromRight,8,width,31,ink);label(w-fromRight,13,s,paper,0,width);
        };
        char buf[64];sprintf_s(buf,"%d%%",p.pct());
        key(166,28,"-");key(135,58,buf);key(74,28,"+");key(38,30,"x");
        int saved=SaveDC(canvas);
        IntersectClipRect(canvas,2,48,w-13,h-2);
        for(int i=0;i<8;i++){
            auto& s=sliders[index*8+i];int y=55+35*i-p.scroll;
            if(y+31<48||y>=h)continue;
            int k=index*8+i;
            label(15,y,s.title,active==k?accent:paper);
            sprintf_s(buf,s.fmt,p.values[i]);
            label(w-143,y+1,edit==k?(entered+"_").c_str():buf,edit==k?accent:soft,3,-123);
            int x=int((w-35)*clamp((p.values[i]-s.lo)/(s.hi-s.lo),0.f,1.f));
            box(15,y+24,w-35,2,stroke);box(15,y+24,x,2,accent);box(13+x,y+21,5,8,accent);
        }
        RestoreDC(canvas,saved);
        if(p.limit())box(w-11,p.bar(),5,p.thumb(),soft);
        for(int j=0;j<3;j++)for(int k=0;k<=j;k++)box(w-6-4*k,h-14+4*j,2,2,accent);
        GdiFlush();canvas=previous;
        image.w=p.px(w);image.h=p.px(h);image.rgb.resize(size_t(image.w)*image.h);
        for(int y=0;y<image.h;y++)memcpy(image.rgb.data()+y*image.w,bits+y*UIW,image.w*4);
        ++image.revision;
    }
}
void toolSlide(int sx){
    auto& p=detached[grab.id-1];
    auto& s=sliders[active];
    float pos=(float(sx-p.x)/p.px(p.w())*p.w()-15)/(p.w()-35);
    s.set(s.lo+(s.hi-s.lo)*clamp(pos,0.f,1.f));
}
void toolDown(int id,int sx,int sy,bool reset){
    auto& p=detached[id-1];
    editing=-1;entered.clear();zoom=0;
    raisePanel(id);
    int x=p.units(sx-p.x),y=p.units(sy-p.y),right=p.w()-x;
    int mode=p.hit(sx,sy),offset=0;
    if(!mode&&y<48){
        if(right>166)mode=MovePanel;
        else{
            if(y>=8&&y<39){
                if(right>138)p.zoomBy(p.pct()-25);
                if(right>77&&right<=135)p.zoomBy(100);
                if(right>46&&right<=74)p.zoomBy(p.pct()+25);
                if(right>8&&right<=38){closePage(id);return;}
                savePanels();
            }
            return;
        }
    }
    if(!mode&&p.limit()&&right<=14){
        if(y>=p.bar()&&y<p.bar()+p.thumb()){mode=ToolCapture::Scroll;offset=y-p.bar();}
        else{
            p.scroll=clamp(p.scroll+(y<p.bar()?-1:1)*(p.h()-64),0,p.limit());
            p.dirty=true;savePanels();return;
        }
    }
    if(!mode){
        int row=y+p.scroll-55;
        if(row<0||row>=280||x<11||right<16)return;
        int k=(id-1)*8+row/35;
        if(reset){pushUndo();sliders[k].set(Simulation{}.*(sliders[k].member));return;}
        if(row%35<19&&right<125){editing=k;return;}
        pushUndo();
        mode=ToolCapture::SliderDrag;active=k;
    }
    grab={id,mode,sx,sy,p.x,p.y,p.px(p.w()),p.px(p.h()),offset};
    if(mode==ToolCapture::SliderDrag)toolSlide(sx);
    SetCapture(window);
}
void toolMove(int sx,int sy){
    auto& p=detached[grab.id-1];int mode=grab.mode;
    int dx=sx-grab.sx,dy=sy-grab.sy;
    if(mode==ToolCapture::SliderDrag){toolSlide(sx);return;}
    if(mode==MovePanel){p.x=grab.x+dx;p.y=grab.y+dy;p.fit();return;}
    if(mode==ToolCapture::Scroll){
        p.scroll=(p.units(sy-p.y)-48-grab.offset)*p.limit()/std::max(1,p.h()-48-p.thumb());
    }else{
        int r=grab.x+grab.w,b=grab.y+grab.h;
        if(mode&3){
            int span=mode&LeftEdge?r-std::max(0,grab.x+dx):std::min(W,r+dx)-grab.x;
            p.width=clamp(MulDiv(span,100,p.pct()),288,p.units(std::min(W,UIW)));
            if(mode&LeftEdge)p.x=r-p.px(p.w());
        }
        if(mode&12){
            int span=mode&TopEdge?b-std::max(0,grab.y+dy):std::min(H,b+dy)-grab.y;
            p.height=clamp(MulDiv(span,100,p.pct()),118,342);
            if(mode&TopEdge)p.y=b-p.px(p.h());
        }
    }
    p.fit();p.dirty=true;
}
void toolWheel(int id,int sx,int sy,int flags,float steps){
    auto& p=detached[id-1];
    if(flags&MK_CONTROL){
        static float fraction=0;fraction+=steps;int ticks=int(fraction);fraction-=ticks;
        if(ticks)p.zoomBy(p.pct()+25*ticks,sy);
    }else if(p.limit()&&!(flags&MK_SHIFT)){
        p.scroll=clamp(p.scroll-int(round(steps*45)),0,p.limit());p.dirty=true;
    }else{
        int y=p.units(sy-p.y),row=y+p.scroll-55;
        if(y>=48&&row>=0&&row<280&&sx<p.x+p.px(p.w()-14)){
            pushUndo();
            auto& s=sliders[(id-1)*8+row/35];
            s.set(s.value()+(s.hi-s.lo)*steps*(flags&MK_SHIFT?.001f:.01f));
        }
        return;
    }
    savePanels();
}
bool toolKey(int id,WPARAM key,bool ctrl){
    if(!id||!show)return false;
    auto& p=detached[id-1];
    if(ctrl&&key=='W'){closePage(id);return true;}
    if(key==VK_F2)p.zoomBy(p.pct()>=std::min(300,W*100/288)?100:p.pct()+25);
    else if(ctrl&&(key==VK_OEM_PLUS||key==VK_ADD))p.zoomBy(p.pct()+25);
    else if(ctrl&&(key==VK_OEM_MINUS||key==VK_SUBTRACT))p.zoomBy(p.pct()-25);
    else if(ctrl&&(key=='0'||key==VK_NUMPAD0))p.zoomBy(100);
    else if(key==VK_F3){
        int z=p.scale;p={};p.scale=z;p.x=W-p.px(p.w())-16;p.y=16;p.fit();
    }
    else if(key==VK_NEXT||key==VK_PRIOR){
        p.scroll=clamp(p.scroll+(key==VK_NEXT?1:-1)*(p.h()-64),0,p.limit());p.dirty=true;
    }else return false;
    savePanels();return true;
}
