#pragma once
void App::renderTest(const wstring& file,int w,int h) {
    discardGraphics();
    ComPtr<IWICBitmap> testSurface;
    files::hr(files::codec->CreateBitmap(w,h,GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,&testSurface));
    ComPtr<ID2D1RenderTarget> target;
    auto props=RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
    hr(factory->CreateWicBitmapRenderTarget(testSurface.Get(),props,&target));
    attach(target.Get());
    dpi=uiScale(w,h,1);W=w/dpi;H=h/dpi;
    rt->SetDpi(96*dpi,96*dpi);
    rt->BeginDraw();scene();hr(rt->EndDraw());
    vector<U> pixels(size_t(w)*h);
    hr(testSurface->CopyPixels(nullptr,w*4,w*h*4,reinterpret_cast<BYTE*>(pixels.data())));
    if(!file.empty())files::png(file,w,h,pixels.data());
}
inline void require(bool passed,const char* label) {
    if(!passed)throw std::runtime_error(label);
}
#include "brushes.h"
#include "pen-pixel.h"
#include "reference-tests.h"
inline void windowTest() {
    App live;live.init();
    live.replace(Picture::blank(1600,1200));
    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc=dispatch;wc.hInstance=GetModuleHandleW(nullptr);
    wc.lpszClassName=L"DrawdreyWindowTest";
    require(RegisterClassExW(&wc)!=0,"window class");
    HWND win=CreateWindowExW(0,wc.lpszClassName,L"Drawdrey window test",WS_OVERLAPPEDWINDOW,
        0,0,1200,790,nullptr,nullptr,wc.hInstance,&live);
    require(win!=nullptr,"native window");
    live.drawWindow();
    require(live.bitmap && live.window && live.target(live.toolX+20,25).same(Cmd::Tool,0)
            && live.target(live.W-28,25).same(Cmd::Color),"Direct2D toolbar");
    SendMessageW(win,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(400,300));
    for(int i=0;i<18;i++) {
        SendMessageW(win,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(401+i*7,310+i*5));
        live.drawWindow();
    }
    SendMessageW(win,WM_LBUTTONUP,0,MAKELPARAM(530,405));
    require(live.modified() && live.mode==App::Idle,"native drawing input");
    live.doc.undo();live.drawWindow();
    require(!live.modified(),"native undo");
    live.action({Cmd::Reference});live.drawWindow();
    live.action({Cmd::RefEdit});
    require(live.ref.edit && SendMessageW(live.ref.edit,EM_GETLIMITTEXT,0,0)==128,"native search input");
    SetWindowTextW(live.ref.edit,L"Winter landscape");
    SendMessageW(win,WM_COMMAND,MAKEWPARAM(101,EN_KILLFOCUS),LPARAM(live.ref.edit));
    require(live.ref.term==L"Winter landscape" && !live.ref.search.busy(),"typing does not start a search");
    live.action({Cmd::Reference});
    SetWindowPos(win,nullptr,0,0,940,640,SWP_NOACTIVATE|SWP_NOZORDER|SWP_NOMOVE);
    live.drawWindow();
    SendMessageW(win,WM_CLOSE,0,0);
    require(!IsWindow(win),"native close");
    UnregisterClassW(wc.lpszClassName,wc.hInstance);
}
void App::runTests(const wstring& out) {
    CreateDirectoryW(out.c_str(),nullptr);
    W=1440;H=900;newPage();
    renderTest(out+L"\\start.png",1440,900);
    require(doc.w==2560 && width(paper)>1415 && height(paper)>825,"full area on startup");
    require(paper.top>=toolbarHeight && paper.left>0 && paper.bottom<=H,"unobstructed canvas");
    auto click=[&](Cmd id,int v=0) {
        for(auto a:hits) if(a.same(id,v)) {
            down(mx(a.box),my(a.box),1);
            up(mx(a.box),my(a.box));return;
        }
        throw std::runtime_error("missing button");
    };
    click(Cmd::Color);renderTest(L"",1440,900);
    click(Cmd::Swatch,2);require(chosen==palette[2],"select colour");
    float x=paper.left+50,y=paper.top+42;
    down(x,y,.2f);
    for (int i=1;i<200;i++)move(x+i,y+24*std::sin(i/23.f),.2f+i*.004f);
    up(pointerX,pointerY);
    require(modified() && doc.canUndo(),"pen stroke");
    auto redPixels=doc.current().pixels;
    doc.undo(); require(!modified() && doc.canRedo(),"undo");
    doc.undo(false);require(doc.current().pixels==redPixels,"redo");
    down(x,y,1,true);move(x+150,y,1);up(x+170,y);
    require(doc.current().pixels!=redPixels,"inverted pen");
    doc.undo();require(doc.current().pixels==redPixels,"undo eraser");
    click(Cmd::Layers);renderTest(out+L"\\layers.png",1440,900);
    click(Cmd::Add);require(doc.active==1 && doc.layers.size()==2,"create layer");
    click(Cmd::Tool,4);
    shape=2;down(x,y+70,1);move(x+55,y+155,1);up(x+150,y+170);
    setColor(palette[5]);setTool(Tool::Fill);
    down(x+10,y+80,1);up(x+10,y+80);
    auto pos=local(x+10,y+80);
    require(doc.current().pixels[int(pos.y)*doc.w+int(pos.x)]==(0xff000000|chosen) &&
            !doc.current().pixels[0],"rectangle and bounded fill");
    doc.properties(0,true,123);doc.properties(1,true,231);
    doc.composite();auto picture=doc.merged;
    doc.mergeDown();require(doc.layers.size()==1,"merge");
    doc.undo();doc.composite();
    require(doc.layers.size()==2 && doc.merged==picture && doc.layers[0].opacity==123,"undo merge");
    doc.undo(false);doc.undo();
    doc.reorder(-1);doc.removeLayer();doc.undo();doc.undo();
    doc.composite();require(doc.merged==picture,"undo reorder and remove");
    doc.paper();doc.composite();
    renderTest(out+L"\\transparent.png",1120,740);
    files::save(doc,out+L"\\test.drawdrey");
    auto p=files::load(out+L"\\test.drawdrey");
    require(!p.white && p.active==1 && p.layers[0].pixels==doc.layers[0].pixels &&
        p.layers[1].pixels==doc.layers[1].pixels,"file roundtrip");
    files::png(out+L"\\test.png",doc.w,doc.h,doc.merged.data());
    auto loaded=files::importImage(out+L"\\test.png");
    require(!loaded.white && loaded.layers[0].pixels==doc.merged,"PNG roundtrip");
    files::replace(out+L"\\bad.drawdrey",[](files::File& f){ f.put(42); });
    bool failed=false;try{files::load(out+L"\\bad.drawdrey");}catch(...){failed=true;}
    require(failed,"truncated file");
    for (int i=1;i<170;i++) {
        vector<U> trial(i);
        for(int j=0;j<i;j++)trial[j]=j%14==0?U(j):U(j/(i%9+1));
        auto packed=files::pack(trial);
        if(!packed.empty()) {
            vector<U> result(i);
            files::unpack(packed,result);
            require(result==trial,"span decompression");
        }
    }
    bool invalid=false;
    try { vector<U> test(121);files::unpack({0xffffffff,0},test); }
    catch(...) { invalid=true; }
    require(invalid,"malformed repeat length");
    recovery.path=out+L"\\recovery.drawdrey";
    recovery.start(doc);recovery.wait();require(recovery.status==2,"recovery snapshot");
    require(files::load(recovery.path).layers[0].pixels==doc.layers[0].pixels,"read recovery file");
    recovery.clear();recovery.path.clear();
    doc.paper();setTool(Tool::Brush);renderTest(L"",1200,720);
    click(Cmd::Tool,0);
    renderTest(out+L"\\brushes.png",1200,720);
    click(Cmd::BrushGroup,1);renderTest(out+L"\\dry-media.png",1200,720);
    click(Cmd::BrushGroup,2);renderTest(out+L"\\effects.png",1200,720);
    click(Cmd::Texture,2);renderTest(out+L"\\linen.png",1200,720);
    click(Cmd::Brush,14);require(brush==14 && grain==Grain::Linen,"textured chisel");
    renderTest(L"",1200,720);
    click(Cmd::Tool,0);renderTest(L"",1200,720);
    require(groupIndex==2,"reopen active brush group");
    click(Cmd::Texture,0);click(Cmd::BrushGroup,0);renderTest(L"",1200,720);
    click(Cmd::Brush,2);require(brush==2 && panel==Panel::None,"brush choice");
    panel=Panel::Color;renderTest(out+L"\\colour.png",990,635);
    for(int i=0;i<5;++i)doc.addLayer();
    panel=Panel::Layer;renderTest(out+L"\\small.png",860,540);
    panel=Panel::Help;renderTest(out+L"\\help.png",1190,790);
    panel=Panel::None;renderTest(L"",1200,800);
    x=mx(work);y=my(work);
    touch(WM_POINTERDOWN,1,x-20,y);touch(WM_POINTERDOWN,2,x+20,y);
    touch(WM_POINTERUPDATE,1,x-60,y);touch(WM_POINTERUP,1,x-60,y);touch(WM_POINTERUP,2,x+20,y);
    require(zoom>1.9f && mode==Idle,"touch zoom");
    replace(Picture::blank(1600,1200));panel=Panel::New;
    renderTest(out+L"\\new.png",1050,730);
    click(Cmd::NewSize,5);
    require(doc.w==3840 && doc.h==2160,"4K canvas");
    renderTest(out+L"\\wide.png",1280,720);
    action({Cmd::New});
    renderTest(L"",1280,720);click(Cmd::NewSize,0);
    renderTest(out+L"\\compact.png",1280,720);
    require(doc.w==2560 && width(paper)>1254 && height(paper)>645,"fit window after resize");
    click(Cmd::Settings);renderTest(out+L"\\settings.png",1280,720);
    click(Cmd::Size);click(Cmd::Opacity);
    require(diameter()==51 && strength()==50,"brush controls");
    click(Cmd::Settings);renderTest(L"",1280,720);
    click(Cmd::Layers);renderTest(L"",1280,720);
    click(Cmd::More,0);renderTest(L"",1280,720);
    click(Cmd::Duplicate);renderTest(L"",1280,720);
    require(doc.layers.size()==2 && panel==Panel::Layers,"layer operations");
    click(Cmd::Visibility,0);renderTest(L"",1280,720);
    require(!doc.layers[0].visible && panel==Panel::Layers,"toggle visibility");
    click(Cmd::Layer,1);renderTest(L"",1280,720);
    require(panel==Panel::None && doc.active==1,"return to drawing");
    click(Cmd::Tool,4);renderTest(L"",1280,720);
    click(Cmd::Tool,4);renderTest(L"",1280,720);click(Cmd::Shape,1);
    require(tool==Tool::Shapes && shape==1,"shape options");
    click(Cmd::Tool,0);renderTest(L"",1280,720);
    click(Cmd::Settings);renderTest(L"",1280,720);
    down(60,100,1);move(160,200,1);up(170,210);
    require(panel==Panel::None && doc.canUndo(),"draw straight from settings");
    renderTest(L"",1280,720);
    click(Cmd::Zoom);renderTest(out+L"\\zoom.png",1280,720);click(Cmd::ZoomIn);
    require(zoom>1,"zoom button");
    click(Cmd::Fit);renderTest(L"",1280,720);
    require(zoom==1 && panel==Panel::None,"fit button");
    click(Cmd::File);renderTest(out+L"\\file.png",990,550);
    require(menu.bottom<=H,"file menu fits small window");
    click(Cmd::About);renderTest(out+L"\\about.png",990,550);
    require(panel==Panel::About && target(menu.right-100,menu.bottom-40).id==Cmd::GetInstaller,
        "portable About offers installer");
    auto aboutState=doc.state;
    down(150,240,1);up(150,240);
    require(panel==Panel::None && doc.state==aboutState,"dismiss About without drawing");
    installedCopy=true;
    renderTest(L"",1280,720);click(Cmd::File);renderTest(L"",1280,720);
    click(Cmd::About);renderTest(L"",1280,720);
    require(target(menu.right-100,menu.bottom-40).id==Cmd::Update,"installed About offers updates");
    click(Cmd::Close);installedCopy=false;
    renderTest(L"",1280,720);click(Cmd::File);renderTest(L"",1280,720);
    click(Cmd::Help);renderTest(L"",1280,720);
    click(Cmd::Close);
    brushSize[2]=36;opacity=100;
    for(int size:{750,990,1280,1920,2560}) {
        int ht=size*9/16;
        dpi=uiScale(size,ht,1);W=size/dpi;H=ht/dpi;newPage();
        renderTest(L"",size,ht);
        for(size_t i=0;i<hits.size();++i) {
            auto h=hits[i];
            if(h.id==Cmd::Block) continue;
            require(h.box.left>=0 && h.box.right<=W && h.box.top>=0 && h.box.bottom<=H,"toolbar fits");
            for(size_t j=i+1;j<hits.size();++j) {
                if(hits[j].id==Cmd::Block)continue;
                R q=hits[j].box;
                require(q.left>=h.box.right || q.right<=h.box.left || q.top>=h.box.bottom || q.bottom<=h.box.top,"toolbar spacing");
            }
        }
    }
    auto begin=GetTickCount64();
    replace(Picture::blank(1600,1200));
    for(int j=0;j<100;j++) {
        doc.begin();
        for(int i=0;i<200;i++) {
            doc.segment({float(i*6),float(10*j),.75f},{float(i*6+6),float(10*j+1),1},{});
            if(i%4==0)doc.composite();
        }
        doc.commit();doc.composite();
    }
    ULONGLONG elapsed=GetTickCount64()-begin;
    for(int j=0;j<100;j++)doc.undo();
    require(!modified(),"history stress test");
    for (int tip=0;tip<5;tip++) {
        Style style{Brush(tip),0x724bdc,32,200};
        doc.begin();doc.segment({80,100,.25f},{240,100,1},style);doc.commit();
        require(doc.current().pixels[100*doc.w+225]!=0,"paint with each brush");
        require(doc.current().pixels[108*doc.w+80]==0 && doc.current().pixels[108*doc.w+225]!=0,"pressure taper");
        doc.undo();
    }
    doc.begin();
    doc.shape({60,60},{360,300},{},Shape::Oval);doc.commit();
    doc.fill(200,150,{Brush::Ink,0xff9150});
    require(doc.current().pixels[150*doc.w+200]==0xffff9150 && !doc.current().pixels[0],"ellipse and fill");
    doc.undo();doc.undo();
    require(!modified(),"restore original after brush and shape tests");
    {
        Document tips;tips.reset(Picture::blank(320,104));
        vector<U> fingerprints;
        for(int tip=0;tip<pixelStart;tip++)for(int texture=0;texture<4;texture++){
            tips.begin();
            tips.segment({32,47,.4f},{288,58,1},{Brush(tip),0x307690,46,240,false,Grain(texture)});
            tips.commit();
            const auto& layer=tips.current();
            auto fingerprint=files::checksum(layer);
            require(std::find(fingerprints.begin(),fingerprints.end(),fingerprint)==fingerprints.end(),
                    "each brush and texture should be distinct");
            fingerprints.push_back(fingerprint);
            int head=0,tail=0;
            for(int j=0;j<104;j++)for(int k=0;k<50;k++) {
                head+=int(layer.pixels[j*320+k+32]>>24);
                tail+=int(layer.pixels[j*320+k+230]>>24);
            }
            require(tail>head && head>0,"pressure response");
            tips.undo();
            require(std::all_of(layer.pixels.begin(),layer.pixels.end(),[](U c){return !c;}),"undo brush");
            tips.undo(false);require(fingerprint==files::checksum(layer),"redo brush");
            tips.undo();
        }
    }
    doc.begin();doc.segment({0,0},{80,80},{});
    doc.previewReset();doc.commit();require(!modified() && doc.current().pixels[0]==0,"cancel stroke");
    replace(Picture::blank(1600,1200));brush=0;setTool(Tool::Brush);
    renderTest(L"",1240,830);
    mirror=true;down(paper.left+width(paper)*.25f,my(paper),1);up(pointerX,pointerY);
    require(doc.current().pixels[600*1600+400] && doc.current().pixels[600*1600+1200],"mirror stroke");
    doc.undo();mirror=false;
    require(!modified(),"undo both halves of mirror");
    action({Cmd::Focus});renderTest(L"",1240,830);
    require(focus && hits.size()==2,"focus mode");action({Cmd::Focus});
    updater.available=true;
    renderTest(out+L"\\update.png",1200,740);
    require(target(5+min(194.f,std::floor(W*.5f)-77-358)+305,25).id==Cmd::Update,"update discovery");
    renderTest(L"",990,550);
    require(target(toolX+20,25).id==Cmd::Tool,"compact toolbar with update available");
    updater.available=false;
    // Exercise the same hit testing and input state machine as the native window.
    replace(Picture::blank(976,576));brush=0;brushSize[0]=12;opacity=100;setColor(0x2376a8);
    renderTest(L"",1000,650);
    auto control=[&](Cmd id) {
        for(auto h:hits)if(h.id==id)return h.box;
        throw std::runtime_error("missing control");
    };
    auto gesture=[&](int count) {
        for(int i=0;i<count;++i)touch(WM_POINTERDOWN,20+i,460.f+i*50,310);
        touch(WM_POINTERUPDATE,20,462,311);
        for(int i=0;i<count;++i)touch(WM_POINTERUP,20+i,460.f+i*50,310);
    };
    R sizeTrack=control(Cmd::SideSize);
    down(mx(sizeTrack),my(sizeTrack),1);move(mx(sizeTrack),sizeTrack.top+12,1);
    require(diameter()==200,"sidebar maximum size");
    up(pointerX,pointerY);click(Cmd::SideSize);click(Cmd::SideOpacity);
    require(diameter()==51 && strength()==50,"sidebar adjustment");
    click(Cmd::Tool,int(Tool::Smudge));click(Cmd::Tool,int(Tool::Smudge));
    require(panel==Panel::Brushes && groupIndex==0,"smudge library");
    renderTest(L"",1000,650);click(Cmd::Brush,0);renderTest(L"",1000,650);
    require(tool==Tool::Smudge && smudgeTip==0 && strength()==74 && diameter()==84,"smudge settings");
    click(Cmd::Tool,1);click(Cmd::Tool,1);renderTest(L"",1000,650);
    click(Cmd::Texture,2);click(Cmd::Brush,3);
    require(tool==Tool::Erase && eraserTip==3 && eraserGrain==Grain::Linen,"eraser library");
    setTool(Tool::Brush);renderTest(L"",1000,650);
    require(diameter()==51 && opacity==50 && texture()==Grain::None,"tools keep independent values");
    opacity=100;brushSize[0]=12;
    down(380,280,1);move(450,281,1);move(520,280,1);
    stillSince=GetTickCount64()-600;tick();
    require(mode==Snapped && snapped==Shape::Line,"hold line");
    move(530,280,1);up(530,280);
    auto lineState=doc.state;
    setColor(0xc81942);down(450,280,1);holdStroke();
    require(mode==Picking && chosen==0x2376a8,"hold samples under stroke");
    up(450,280);require(doc.state==lineState,"sampling left no mark");
    touchDraw=true;gesture(2);
    require(!modified() && zoom==1 && panX==0 && panY==0,"two finger undo without ghost stroke or drift");
    gesture(3);require(doc.state==lineState,"three finger redo");
    setTool(Tool::Fill);gesture(2);
    require(!modified(),"two finger undo with fill tool");
    gesture(3);touchDraw=false;setTool(Tool::Brush);
    down(360,210,1);move(635,212,1);move(635,420,1);move(360,420,1);move(360,210,1);
    holdStroke();require(mode==Snapped && snapped==Shape::Rect,"hold rectangle");
    up(360,210);
    setColor(0xefa938);
    auto chip=control(Cmd::Color);
    down(mx(chip),my(chip),1);move(500,340,1);up(500,340);
    auto pixel=[&](float xx,float yy) {auto q=local(xx,yy);return doc.current().pixels[int(q.y)*doc.w+int(q.x)];};
    require(pixel(500,340)==0xffefa938 && !pixel(680,340) && tool==Tool::Brush,"drop colour inside rectangle");
    auto filled=doc.current().pixels;
    doc.undo();require(!pixel(500,340),"undo drop");
    doc.undo(false);
    down(580,320,1);
    for(int i=1;i<=80;++i)move(500+80*std::cos(2*pi*i/80),320+50*std::sin(2*pi*i/80),1);
    holdStroke();require(mode==Snapped && snapped==Shape::Oval,"hold oval");
    up(580,320,true);require(doc.current().pixels==filled,"cancel snapped oval");
    setTool(Tool::Smudge);down(600,340,1);move(658,340,1);up(667,340);
    require(pixel(639,340)!=filled[(340-62)*976+639-12] && !pixel(780,340),"pull paint with smudge");
    auto blended=doc.current().pixels;
    doc.undo();require(doc.current().pixels==filled,"undo smudge");
    doc.undo(false);require(doc.current().pixels==blended,"redo smudge");doc.undo();
    click(Cmd::Layers);renderTest(L"",1000,650);click(Cmd::More,0);renderTest(L"",1000,650);
    click(Cmd::AlphaLock);require(doc.current().alphaLock,"lock layer alpha");
    doc.undo();require(!doc.current().alphaLock,"undo lock");doc.undo(false);
    panel=Panel::None;setTool(Tool::Brush);renderTest(L"",1000,650);
    setColor(0x22ccaa);down(520,340,1);move(710,340,1);up(710,340);
    require(pixel(520,340)==0xff22ccaa && !pixel(690,340),"locked paint");
    setTool(Tool::Smudge);down(570,340,1);move(675,340,1);up(675,340);
    doc.fill(10,10,{Brush::Ink,0xcc2288});
    for(size_t i=0;i<filled.size();++i)require((filled[i]>>24)==(doc.current().pixels[i]>>24),"preserve antialiased edges");
    files::save(doc,out+L"\\locked.drawdrey");
    auto locked=files::load(out+L"\\locked.drawdrey");
    require(locked.layers[0].alphaLock && locked.layers[0].pixels==doc.current().pixels,"alpha lock file roundtrip");
    click(Cmd::Color);renderTest(L"",1000,650);
    down(mx(hueBox),hueBox.top+8,1);up(pointerX,pointerY);
    require(hue<.001f && tool==Tool::Brush,"hue ring");
    down(mx(svBox),my(svBox),1);move(mx(svBox)+70,my(svBox)-70,1);up(pointerX,pointerY);
    require(chosen==0xff0000 && !recent.empty() && recent[0]==chosen,"colour disc rim");
    renderTest(L"",1000,650);auto second=recent.at(1);click(Cmd::Recent,1);
    require(chosen==second && panel==Panel::None,"reuse recent colour");
    renderTest(L"",1000,650);
    auto currentState=doc.state;
    touch(WM_POINTERDOWN,41,440,350);touch(WM_POINTERDOWN,42,560,350);
    touch(WM_POINTERUPDATE,42,440,470);touch(WM_POINTERUP,42,440,470);touch(WM_POINTERUP,41,440,350);
    auto underFingers=local(440,410);
    require(rotation>1.4f && std::abs(underFingers.x-488)<.01f && std::abs(underFingers.y-288)<.01f,"two finger rotation");
    renderTest(out+L"\\turn.png",1000,650);
    require(doc.state==currentState && !onPaper(14,65),"rotated hit test leaves artwork unchanged");
    action({Cmd::Fit});require(rotation==0 && zoom==1,"fit resets rotation");
    rightSide=true;renderTest(L"",1000,650);
    require(control(Cmd::SideSize).left>W-55,"right-hand slider placement");
    auto prefs=out+L"\\Preferences.bin";
    preferences(true,prefs);rightSide=false;holdGestures=false;
    preferences(false,prefs);
    require(rightSide && holdGestures,"restore drawing preferences");
    rightSide=false;
    // Selection preview is isolated from the project, even after rendering.
    replace(Picture::blank(976,576));brush=0;brushSize[0]=10;opacity=100;
    auto screenTest=[&](){renderTest(L"",1000,650);};
    screenTest();
    auto stamp=[&](float sx,float sy,U color) {
        setColor(color);down(sx,sy,1);up(sx,sy);
    };
    stamp(210,222,0xed6345);stamp(290,222,0x294ac8);stamp(250,310,0xa765ed);
    stamp(740,440,0x63dd56);
    auto original=doc.current().pixels;
    auto originalState=doc.state;
    click(Cmd::Select);screenTest();
    down(160,180,1);move(340,180,1);move(250,337,1);up(160,180);
    require(area.ready() && area.kind==Selection::Freehand,"freehand selection");
    down(250,260,1);move(370,300,1);up(370,300);
    renderTest(out+L"\\selection.png",1000,650);
    require(doc.current().pixels==original && doc.state==originalState,"floating preview leaves project intact");
    require(doc.merged[(262-62)*doc.w+330-12]==0xffed6345,"preview mapped to canvas coordinates");
    click(Cmd::Apply);screenTest();
    require(!area.open && !pixel(210,222) && pixel(330,262)==0xffed6345 && pixel(740,440)==0xff63dd56,"commit selected pixels only");
    doc.undo();require(doc.current().pixels==original && doc.state==originalState,"move in one undo");
    doc.undo(false);require(pixel(330,262)==0xffed6345,"redo selection");
    doc.undo();
    click(Cmd::Select);screenTest();
    click(Cmd::SelectKind,1);down(310,246,1);move(170,200,1);up(170,200);
    require(area.ready() && area.width()==90 && area.height()==10,"rectangle trims transparent pixels");
    screenTest();click(Cmd::FlipX);click(Cmd::CopyArea);
    down(250,222,1);move(450,222,1);up(450,222);
    click(Cmd::Apply);
    require(pixel(210,222)==0xffed6345 && pixel(410,222)==0xff294ac8 && pixel(490,222)==0xffed6345,"flip and duplicate");
    doc.undo();screenTest();
    click(Cmd::Select);screenTest();click(Cmd::SelectKind,2);
    down(173,193,1);move(319,314,1);up(319,314);
    require(area.ready() && area.height()>80,"ellipse selection");
    screenTest();
    auto grip=[&](int index) {
        Point g=area.grip(index,magnification());
        return Point{paper.left+g.x*magnification(),paper.top+g.y*magnification()};
    };
    auto corner=grip(2),fixed=grip(0);
    down(corner.x,corner.y,1);move(2*corner.x-fixed.x,2*corner.y-fixed.y,1);up(pointerX,pointerY);
    require(std::abs(area.pose.factor-2)<.001f && std::abs(grip(0).x-fixed.x)<.01f,"resize anchored at opposite corner");
    auto handle=grip(4);
    down(handle.x,handle.y,1);move(handle.x+75,handle.y+25,1);up(pointerX,pointerY);
    require(std::abs(area.pose.angle)>.1f,"rotate selection with handle");
    click(Cmd::Turn);click(Cmd::FlipY);screenTest();
    click(Cmd::Cancel);screenTest();
    require(doc.current().pixels==original && doc.state==originalState,"cancel every transform without affecting undo");
    click(Cmd::Select);screenTest();click(Cmd::SelectKind,3);screenTest();
    require(area.ready() && area.width()>500,"select whole layer");
    click(Cmd::RemoveArea);screenTest();
    require(!pixel(740,440) && !pixel(250,310),"delete selection");
    doc.undo();require(original==doc.current().pixels,"undo selection delete");
    click(Cmd::Layers);screenTest();click(Cmd::Add);screenTest();
    doc.begin();doc.segment({130,160},{410,160},{Brush::Ink,0x808080,35,255});doc.commit();
    click(Cmd::Layers);screenTest();click(Cmd::More,1);screenTest();
    click(Cmd::Clip);screenTest();click(Cmd::BlendList);
    renderTest(out+L"\\blending.png",1000,650);click(Cmd::BlendMode,int(Blend::Multiply));screenTest();
    require(doc.current().clipped && doc.current().mode==Blend::Multiply,"layer effects menu");
    doc.paper();doc.composite();
    int middle=(222-62)*doc.w+210-12;
    require(doc.merged[middle]==0xff773223 && doc.merged[middle+24]==0,"multiply clipped to paint");
    auto composed=doc.merged;
    doc.mergeDown();doc.composite();
    require(doc.layers.size()==1 && doc.merged==composed,"merge clipped layer preserves edges");
    doc.undo();doc.composite();require(doc.current().clipped && doc.merged==composed,"undo clipped merge");
    files::save(doc,out+L"\\effects.drawdrey");
    Document reopened;reopened.reset(files::load(out+L"\\effects.drawdrey"));reopened.composite();
    require(reopened.current().mode==Blend::Multiply && reopened.current().clipped && reopened.merged==composed,"version 4 effects roundtrip");
    doc.undo();doc.undo();require(doc.current().mode==Blend::Normal && doc.current().clipped,"undo blend");
    doc.undo();require(!doc.current().clipped,"undo clipping");
    for(int k=0;k<int(Blend::Count);++k) {
        auto effect=Blend(k);
        for(int a=0;a<=255;a+=5)for(int b=0;b<=255;b+=5) {
            U src=scale(0xffddff00,a),dst=scale(0xffff2288,b);
            U c=compositePixel(src,dst,effect);
            require((c>>24)==(over(src,dst)>>24) && max({(c>>16)&255,(c>>8)&255,c&255})<=c>>24,"blend premultiplied alpha");
            c=compositePixel(src,dst,effect,true);
            require((c>>24)==U(b) && max({(c>>16)&255,(c>>8)&255,c&255})<=c>>24,"mask preserves base alpha");
        }
    }
    replace(Picture::blank(976,576));screenTest();
    click(Cmd::File);screenTest();click(Cmd::Guides);screenTest();
    click(Cmd::Grid);click(Cmd::Mirror,4);renderTest(out+L"\\guides.png",1000,650);
    require(grid && mirror==4 && !modified(),"drawing guides are view only");
    click(Cmd::Close);screenTest();stamp(600,350,0x3186ca);
    for(int i=0;i<8;++i)require(pixel(500+100*std::cos(i*pi/4),350+100*std::sin(i*pi/4))==0xff3186ca,"eight radial repeats");
    doc.undo();require(!modified(),"undo radial repeats together");
    mirror=3;stamp(600,450,0xdd6743);
    require(pixel(400,450) && pixel(400,250) && pixel(600,250) && pixel(600,450),"quadrant symmetry");
    doc.undo();mirror=2;stamp(600,450,0x212121);
    require(pixel(600,250) && !pixel(400,450),"horizontal symmetry");
    // Inserting an image is provisional. Cancelling must preserve both the
    // project and its redo history. A completed insert is a single undo.
    doc.undo();mirror=0;grid=false;
    vector<U> image(80*60,0xff387cc1);image[0]=0;
    files::png(out+L"\\insert.png",80,60,image.data());
    insertImage(out+L"\\insert.png");screenTest();
    require(area.inserting && doc.layers.size()==1 && doc.merged[288*doc.w+488]==0xff387cc1,"preview inserted image");
    click(Cmd::Cancel);screenTest();
    require(!modified() && doc.canRedo() && doc.merged[288*doc.w+488]==0xffffffff,"cancel insert retains redo and original pixels");
    insertImage(out+L"\\insert.png");screenTest();
    down(500,350,1);move(600,375,1);up(600,375);
    click(Cmd::Apply);screenTest();
    require(doc.layers.size()==2 && doc.active==1 && pixel(600,375)==0xff387cc1 && !pixel(560,345),"position image on its own layer");
    doc.undo();require(!modified() && doc.active==0 && doc.layers.size()==1,"undo insert");
    doc.undo(false);require(doc.active==1 && pixel(600,375)==0xff387cc1,"redo insert");
    click(Cmd::Select);screenTest();click(Cmd::SelectKind,3);screenTest();
    down(600,375,1);move(-250,375,1);up(-250,375);click(Cmd::Apply);
    require(area.open && pixel(600,375)==0xff387cc1,"avoid dropping the entire selection off the canvas");
    click(Cmd::Cancel);screenTest();
    bool rejected=false;
    try {
        updates::Bytes bad(104);memcpy(bad.data(),"DDUP",4);bad[4]=2;
        updates::verify(bad);
    } catch(...) {rejected=true;}
    require(rejected,"unsigned release rejected");
    updates::Bytes mock{'M','Z',1,2,3};
    updates::Release sample{updates::installed+1,updates::digest(mock.data(),mock.size())};
    auto targetFile=out+L"\\mock-app.bin";
    files::replace(targetFile,[](files::File& f){f.put(1234);});
    auto backup=updates::install(targetFile,sample,mock);
    require(updates::read(targetFile,50)==mock && updates::read(backup,50).size()==4,"replacement and rollback");
    DeleteFileW(backup.c_str());
    mock[4]^=1;rejected=false;
    try {updates::install(targetFile,sample,mock);}catch(...){rejected=true;}
    require(rejected && updates::read(targetFile,50)[4]==3,"modified update rejected");
    rejected=false;sample.build=updates::installed;
    try {updates::install(targetFile,sample,updates::read(targetFile,50));}catch(...){rejected=true;}
    require(rejected,"older build rejected");
    brushTests(out);
    penPixelTests(out);
    referenceTests(out);
    windowTest();
    auto log=out+L"\\results.txt";
    FILE* f=nullptr; _wfopen_s(&f,log.c_str(),L"w");
    if(f) { fprintf(f,"Passed. 20,000 ink segments with 5,100 CPU composites in %llu ms (including setup). No display or pen hardware in timing.\n",elapsed);fclose(f); }
}
