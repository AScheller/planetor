#pragma once
// Exercise the real window procedure, render passes and swap chain in a hidden window.
void smokeTest(Renderer& r){
    auto require=[](bool pass,const char* what){if(!pass)throw std::runtime_error(what);};
    auto frame=[&](const char* path){
        aspect=double(W)/H;
        cam.update();selectTerrain();forest();paint();r.draw(0,pixels,path,true);
    };
    auto key=[](int code){SendMessage(window,WM_KEYDOWN,code,0);};
    auto click=[](int x,int y){
        x=dock.screenX(x);y=dock.screenY(y+bodyOffset-uiScroll);
        SendMessage(window,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
        SendMessage(window,WM_LBUTTONUP,0,MAKELPARAM(x,y));
    };
    std::filesystem::create_directories("build");
    FlightStep step;
    require(step.next(.052f)<.026f,"One stall triggered a camera leap");
    for(int i=0;i<30;i++)step.next(1.f/30);
    require(abs(step.next(1.f/30)-1.f/30)<.0001,"Camera failed to adapt to lower frame rates");
    r.resize(1280,720);
    key('R');key('H');
    require(!show,"Panel toggle failed");
    frame("build/repeat-a.bmp");
    key('N');require(world.seed!=1847,"Seed did not change");
    frame("build/other.bmp");
    key('R');frame("build/repeat-b.bmp");
    auto read=[](const char* path){
        std::ifstream in(path,std::ios::binary);
        return std::vector<char>(std::istreambuf_iterator<char>(in),{});
    };
    auto a=read("build/repeat-a.bmp");
    require(a.size()==54+1280*720*4,"Capture size mismatch");
    require(a==read("build/repeat-b.bmp"),"Repeated seed changed the output");
    require(a!=read("build/other.bmp"),"Different seeds generated identical images");
    dock.height=704;dock.fit();key('H');click(164,140);require(preset==3,"Alpine button failed");
    click(287,293);require(world.sea>.64,"Slider failed");
    for(int i=0;i<10;i++){
        click(52+i%5*52,210+i/5*33);
        require(page==i,"Panel selection failed");
        click(160,292);
        require(abs(sliders[i*8].value()-(sliders[i*8].lo+sliders[i*8].hi)*.5)<.01,"Panel slider mismatch");
    }
    click(191,35);
    require(page==10,"Physics panel failed");
    click(160,292);require(abs(world.ior-1.33)<.002,"Fresnel index slider failed");
    click(176,82);require(page==11,"Erosion panel failed");
    click(160,292);require(abs(world.rainfall-30)<.01,"Rainfall slider failed");
    click(249,84);require(page==12,"Growth panel failed");
    click(160,292);require(abs(world.standAge-110)<.01,"Age slider failed");
    world.yearRate=2;advance(2);require(world.standAge==114,"Stand clock failed");
    key(VK_SPACE);advance(2);require(world.standAge==114,"Pause did not freeze growth");key(VK_SPACE);
    key('V');require(mapMode==1,"Runoff map failed");
    key('V');key('V');require(mapMode==0,"Natural view failed");
    click(190,597);require(page==13,"Rivers panel failed");
    click(160,292);require(abs(world.sourceArea-30900)<1,"Catchment threshold failed");
    click(254,597);require(page==14,"Roots panel failed");
    click(160,292);require(abs(world.rootReach-1.125)<.001,"Root spread failed");
    click(50,210);
    click(239,275);key('0');key(VK_OEM_PERIOD);key('2');key(VK_RETURN);
    require(abs(world.sea-.2f)<.001f,"Numeric entry failed");
    SendMessage(window,WM_RBUTTONDOWN,MK_RBUTTON,MAKELPARAM(dock.screenX(100),dock.screenY(289+bodyOffset-uiScroll)));
    SendMessage(window,WM_RBUTTONUP,0,MAKELPARAM(dock.screenX(100),dock.screenY(289+bodyOffset-uiScroll)));
    require(world.sea==Settings{}.sea,"Slider reset failed");
    click(74,180);key('7');key('1');key('2');key(VK_RETURN);
    require(world.seed==712,"Direct seed entry failed");
    key('C');require(page==15,"Climate controls failed");
    click(244,178);require(page==16,"Water controls failed");
    advance(.51f);
    double hours=climate::system.data.hours,budget=climate::system.mass();
    require(hours>0,"Cycle did not advance");
    auto direction=cam.light();
    key(VK_SPACE);advance(1);require((cam.light()-direction).len()<1.e-10,"Sun moved while paused");
    require(climate::system.data.hours==hours,"Cycle not paused");key(VK_SPACE);
    require(saveScene("build/test.ini"),"Scene save failed");
    Settings before=world;
    key('R');
    require(loadScene("build/test.ini"),"Scene load failed");
    require(world.seed==712,"Saved seed mismatch");
    require(climate::system.data.hours==hours&&climate::system.mass()==budget,"Cycle state mismatch");
    for(auto& s:sliders)require(s.value()==before.*(s.member),"Scene roundtrip changed a parameter");
    std::ofstream("build/bad.ini")<<"Planetor 2\nseed 17\n";
    require(!loadScene("build/bad.ini") && world.seed==712,"Invalid scene changed seed");
    key('R');key('4');frame("");
    require(!trees.empty(),"Expected trees in default forest");
    require(!groundCover.empty(),"Missing ground geometry");
    key('5');frame("");
    key('6');frame("");require(page==13&&preset==6,"River tour failed");
    key('7');frame("");require(preset==7,"Lake tour failed");
    key('8');frame("");require(page==14&&!rootStand.segments.empty(),"Root geometry missing");
    world.rootRange=0;frame("");require(rootStand.segments.empty(),"Root range did not cull");
    key('R');
    if(std::filesystem::exists("Examples")){
        click(134,35);require(page==17,"Year panel failed");
        click(259,35);require(page==18,"Flora panel failed");
        key('Z');require(mapMode==3,"Climate map failed");frame("");key('Z');
        for(int i=0;i<5;i++){
            preset=1;key(VK_F10);require(preset==0&&page==17,"Season load failed");frame("");
            auto c=climate::at(cam.up,cam.ground);
            auto canopy=climate::canopy(cam.up,float(cam.ground),c);
            if(i==1)require(canopy.leaf>.9,"Summer foliage missing");
            if(i==2)require(canopy.amber>.5,"Fall colors missing");
            if(i==3)require(canopy.leaf<.15,"Winter shedding failed");
            if(i==4)require(cam.light().dot(cam.up)<0,"Night expected");
        }
        key(VK_HOME);require(abs(climate::sky().local(cam.lon)-12)<.02,"Solar noon failed");
        key('I');require(page==21,"Leaf panel failed");
        for(int i=0;i<3;i++){key(VK_F4);frame("");require(page==21&&preset==0&&visibleTrees<=trees.size(),"Leaf view failed");}
        key('M');require(page==20,"Macro panel failed");
        for(int i=0;i<5;i++){key(VK_F11);frame("");require(page==20&&preset==0&&visibleTrees<=trees.size(),"Macro scene failed");}
        key('9');frame("");require(page==19&&!groundCover.empty(),"Rock scene failed");
        for(int i=0;i<4;i++){
            preset=1;key(VK_F8);require(preset==0,"Weather example failed");frame("");
            auto c=climate::at(cam.up,cam.ground);
            if(i==0)require(c.rain>0&&c.frozen<.1,"Rain expected");
            if(i==1)require(c.rain>0&&c.frozen>.9&&climate::packDepth(c.snow,cam.ground)>0,"Snowfall expected");
            if(i==2)require(c.melt>0,"Thaw expected");
            if(i==3)require(c.river>0,"Rising water expected");
        }
        for(int i=0;i<11;i++){
            preset=1;key(VK_F6);require(preset==0,"Example load failed");frame("");
        }
        key(VK_F7);require(!adaptive,"Native mode failed");
        key(VK_F7);require(adaptive,"Adaptive mode failed");
        key('H');key('4');
        r.pipelined=true;
        for(int i=0;i<16;i++)frame("");
        frame("build/stable-a.bmp");frame("build/stable-b.bmp");
        r.pipelined=false;
        auto old=read("build/stable-a.bmp"),next=read("build/stable-b.bmp");
        double change=0;
        for(size_t i=54;i<old.size();i++)change+=abs(int((unsigned char)old[i])-int((unsigned char)next[i]));
        double error=change/(W*H*3.);
        logFile<<"Stationary forest mean channel change (8-bit) "<<error<<std::endl;
        require(error<3.0,"Unstable temporal accumulation");
        key('H');
    }
    key('T');require(tour,"Tour key failed");animate(2);frame("");
    key('T');require(!tour,"Tour stop failed");
    key('1');
    SendMessage(window,WM_MOUSEMOVE,0,MAKELPARAM(500,350));
    SendMessage(window,WM_MOUSEWHEEL,MAKEWPARAM(0,120),0);
    require(zoom>0,"Zoom input failed");
    dock.height=0;r.resize(800,500);key('I');frame("build/small.bmp");
    key(VK_F2);require(uiPercent()==125,"F2 zoom failed");
    POINT point{145,270};ClientToScreen(window,&point);
    auto wheel=[&](int flags,int ticks){
        SendMessage(window,WM_MOUSEWHEEL,MAKEWPARAM(flags,120*ticks),MAKELPARAM(point.x,point.y));
    };
    float bend=world.leafBend;
    wheel(MK_CONTROL,1);require(uiPercent()==150&&world.leafBend==bend,"Wheel zoom changed the scene");
    key(VK_NEXT);require(uiScroll>0,"Zoomed scroll failed");frame("build/ui-scroll.bmp");
    uiScroll=175;click(160,292);require(abs(world.leafBend-.9)<.001,"Scaled hit testing failed");
    setUIScale(300);frame("build/ui-large.bmp");
    require(uiPercent()==250,"Width limit failed");
    SendMessage(window,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(dock.x+uiPx(dock.w()-94),dock.y+uiPx(21)));
    require(uiPercent()==100&&uiScroll==0,"Zoom reset failed");
    auto dragPanel=[&](int x,int y,int dx,int dy){
        SendMessage(window,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
        SendMessage(window,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(x+dx,y+dy));
        SendMessage(window,WM_LBUTTONUP,0,MAKELPARAM(x+dx,y+dy));
        require(!panelDrag.edges&&!dragging,"Panel lost mouse capture");
    };
    key(VK_F3);setUIScale(150);r.resize(1440,900);
    frame("build/panel-default.bmp");
    double heading=cam.heading;
    dragPanel(dock.x+dock.pxW()-2,dock.y+dock.pxH()-2,135,-210);
    require(dock.w()==410&&dock.pxH()==600,"Panel corner resize failed");
    dragPanel(dock.x+74,dock.y+37,803,110);
    require(dock.x==819&&dock.y==126&&cam.heading==heading,"Panel drag changed camera");
    frame("build/panel-moved.bmp");
    auto moved=read("build/panel-moved.bmp");
    auto pixel=[&](int x,int y){return (unsigned char)moved[54+4*(y*W+x)+1];};
    require(pixel(dock.x+uiPx(18),dock.y+uiPx(25))==229,"Moved header did not render");
    dragPanel(dock.x+1,dock.y+1,-30,-24);
    require(dock.x==789&&dock.y==102&&dock.w()==430,"Top left resize failed");
    uiScroll=180;click(160,292);
    require(abs(world.leafBend-.9)<.02,"Resized panel hit testing failed");
    dragPanel(dock.x+60,dock.y+32,3000,3000);
    require(dock.x+dock.pxW()==W&&dock.y+dock.pxH()==H,"Panel moved out of bounds");
    r.resize(800,500);frame("build/panel-clamped.bmp");
    require(dock.x+dock.pxW()<=W&&dock.y+dock.pxH()<=H,"Window resize lost panel");
    key(VK_F3);require(dock.x==16&&dock.y==16&&dock.w()==320&&uiPercent()==150,"F3 reset failed");
    logFile<<"Panel drag, both corners, zoomed slider, window clamp and reset passed"<<std::endl;
    r.resize(1920,1080);frame("");logFile<<"Resized to 1080p"<<std::endl;
    r.pipelined=true;
    page=2;key(VK_F1);
    require(layerOrder.size()==2&&layerOrder.back()==3,"Tree tool did not open");
    auto& forestTool=detached[2];
    forestTool.x=565;forestTool.y=45;forestTool.fit();
    page=4;key(VK_F1);
    auto& lighting=detached[4];lighting.x=600;lighting.y=45;lighting.fit();
    key(VK_F2);
    require(lighting.scale==175&&forestTool.scale==150&&uiPercent()==150,"Zoom leaked between panels");
    frame("build/tools-overlap.bmp");logFile<<"Overlap rendered"<<std::endl;
    float density=world.trees;
    dragPanel(lighting.x+lighting.px(153),lighting.y+lighting.px(79),0,0);
    require(abs(world.sun-30)<.6&&world.trees==density,"Overlapping slider routed incorrectly");
    dragPanel(lighting.x+42,lighting.y+22,615,70);
    require(lighting.x==1215&&lighting.y==115&&forestTool.x==565,"Independent tool move failed");
    dragPanel(forestTool.x+forestTool.px(forestTool.w())-2,forestTool.y+forestTool.px(forestTool.h())-2,63,-141);
    require(forestTool.width==352&&forestTool.height==248&&lighting.width==310&&layerOrder.back()==3,"Independent tool resize failed");
    key(VK_NEXT);require(forestTool.scroll>0&&lighting.scroll==0,"Tool scroll leaked");
    frame("build/tools-resized.bmp");
    std::stringstream settings;storePanels(settings);
    float keep=world.trees;
    detached={};layerOrder={0};
    int oldScale;settings>>oldScale>>dock.x>>dock.y>>dock.width>>dock.height;
    loadPanels(settings);
    require(layerOrder==std::vector<int>({0,5,3})&&forestTool.width==352&&lighting.scale==175&&forestTool.scroll>0,"Tool layout did not round trip");
    int scroll=forestTool.scroll;
    int row=3;
    auto& target=sliders[2*8+row];
    dragPanel(forestTool.x+forestTool.px(15+(forestTool.w()-35)/2),forestTool.y+forestTool.px(79+35*row-scroll),0,0);
    require(abs((target.value()-target.lo)/(target.hi-target.lo)-.5)<.01&&world.trees==keep,"Scrolled tool hit failed");
    frame("");auto oldRevision=toolImages[4].revision;
    dragPanel(forestTool.x+42,forestTool.y+24,15,12);frame("");
    require(toolImages[4].revision==oldRevision,"Unchanged tool was repainted");
    dragPanel(forestTool.x+forestTool.px(forestTool.w()-20),forestTool.y+forestTool.px(22),0,0);
    require(layerOrder==std::vector<int>({0,5}),"Close hit wrong panel");
    key('H');frame("");require(!show&&uiBase==0,"Tool hide failed");
    key('H');frame("");require(show&&lighting.x==1215,"Tool restore failed");
    for(int i=0;i<12;i++){
        lighting.width=288+(i*59)%203;lighting.x=301+i*7;
        lighting.dirty=true;frame("");
    }
    closePage(5);frame("");r.finish();r.pipelined=false;
    logFile<<"Independent zoom, focus, overlap, drag, scroll, resize, close and layout passed"<<std::endl;
    // v13 checks: undo/redo, page reset, parameter search, examples browser, help overlay.
    page=0;pushUndo();float oldSea=world.sea;sliders[0].set(.35f);
    require(abs(world.sea-.35f)<.001f,"Slider edit before undo failed");
    require(undoEdit()&&abs(world.sea-oldSea)<.001f,"Undo failed");
    require(redoEdit()&&abs(world.sea-.35f)<.001f,"Redo failed");
    resetPage(0);require(abs(world.sea-Settings{}.sea)<.001f,"Reset page failed");
    quickUI.open(QuickMode::Search);
    for(char ch:std::string("snow"))quickUI.handleChar(ch);
    require(quickUI.active()&&!quickUI.matches.empty(),"Parameter search failed");
    frame("build/v13-search.bmp");
    quickUI.activateItem(0,false);
    require(!quickUI.active()&&page==quickUI.matches[0]/8,"Search jump failed");
    quickUI.open(QuickMode::Examples);
    require(quickUI.active()&&quickUI.exampleNames.size()>=20,"Examples browser failed");
    frame("build/v13-examples.bmp");
    quickUI.open(QuickMode::Help);
    require(quickUI.active()&&quickUI.mode==QuickMode::Help,"Help overlay failed");
    frame("build/v13-help.bmp");
    quickUI.close();require(!quickUI.active()&&modalImage.w==0,"Overlay close failed");
    logFile<<"v13 undo/redo, search, examples browser and help overlay passed"<<std::endl;
    logFile<<"GPU and window smoke tests passed"<<std::endl;
}
