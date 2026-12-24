#pragma once
void App::drawPicture() {
    rt->Clear(ColorF(0x343639));
    shadow(paper,0,.6f);
    if (!doc.white) {
        if(!checker) {
            U pixels[24*24];
            for(int j=0;j<24;++j) for(int i=0;i<24;++i)
                pixels[j*24+i]=((i<12)==(j<12))?0xffeae9ef:0xffffffff;
            hr(rt->CreateBitmap(SizeU(24,24),pixels,24*4,BitmapProperties(PixelFormat(
                DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),&checker));
        }
        ComPtr<ID2D1BitmapBrush> bg;
        hr(rt->CreateBitmapBrush(checker.Get(),BitmapBrushProperties(D2D1_EXTEND_MODE_WRAP,D2D1_EXTEND_MODE_WRAP),&bg));
        rt->FillRectangle(paper,bg.Get());
    }
    if(area.ready())area.render(doc,false,mode==Moving,pixelArt());
    Box b=doc.composite(area.ready() && !area.inserting?&area.preview:nullptr);
    if(area.inserting) {
        for(int y=b.t;y<b.b;++y)for(int x=b.l;x<b.r;++x) {
            int i=y*doc.w+x;
            doc.merged[i]=over(area.preview[i],doc.merged[i]);
        }
    }
    if (!bitmap) {
        hr(rt->CreateBitmap(SizeU(doc.w,doc.h),doc.merged.data(),doc.w*4,BitmapProperties(PixelFormat(
            DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),&bitmap));
    } else if (!b.empty()) {
        D2D1_RECT_U q=RectU(b.l,b.t,b.r,b.b);
        hr(bitmap->CopyFromMemory(&q,doc.merged.data()+b.t*doc.w+b.l,doc.w*4));
    }
    rt->DrawBitmap(bitmap.Get(),paper,1,pixelArt() || magnification()*dpi>=4 ?
                   D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR:D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
    edge(inset(paper,-.5f),0x131417,0,1,.65f);
}

void App::sample(R r,int type,U tint) {
    bool pixel=type>=pixelStart;
    U key=tint|(U(texture())<<24);
    if (!samples[type] || sampleColor[type]!=key) {
        samples[type].Reset(); sampleColor[type]=key;
        Document preview;preview.reset(Picture::blank(pixel?88:384,pixel?23:96));preview.white=false;
        preview.begin();
        Style s{Brush(type),tint,brushInfo[type].preview,255,false,texture()};
        Point a{16,68,.1f};
        for (int i=0;i<=180;i++) {
            float t=i/180.f;
            float wave=std::sin(2*pi*t);
            Point p{16+352*t+28*wave,48+25*std::cos(3*pi*t+.3f),
                .10f+std::pow(std::sin(t*pi),2.f)*.98f+.26f*std::sin(t*pi)};
            if(type>=int(Brush::GPen)) {
                p={20+344*t,48+15*std::sin(t*pi*2.3f+.4f),
                    .12f+.88f*std::sqrt(max(0.f,std::sin(t*pi)))};
                if(media::stamps(s.brush))p.p=.70f+.30f*std::sin(t*pi);
            }
            if(pixel)p={6+76*t,11.5f+3.25f*std::sin(2*pi*t)};
            if(i)preview.segment(a,p,s);
            a=p;
        }
        preview.commit(); preview.composite();
        hr(rt->CreateBitmap(SizeU(preview.w,preview.h),preview.merged.data(),preview.w*4,BitmapProperties(PixelFormat(
            DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),&samples[type]));
    }
    rt->DrawBitmap(samples[type].Get(),r,1,pixel?D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR:
                   D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
}
void App::thumbnail(R r,int i) {
    if (!thumbs[i]) {
        U pixels[80*60];
        auto& px=doc.layers[i].pixels;
        float s=min(80.f/doc.w,60.f/doc.h);
        for (int y=0;y<60;y++) for (int x=0;x<80;x++) {
            int alpha=0,redSum=0,g=0,b=0;
            for (int j=0;j<4;j++) for(int k=0;k<4;k++) {
                int u=int((x-40+(k+.5f)*.25f)/s+doc.w*.5f);
                int v=int((y-30+(j+.5f)*.25f)/s+doc.h*.5f);
                if(u<0 || u>=doc.w || v<0 || v>=doc.h)continue;
                U c=px[v*doc.w+u];
                alpha+=c>>24;redSum+=(c>>16)&255;g+=(c>>8)&255;b+=c&255;
            }
            pixels[y*80+x]=(U(alpha/16)<<24)|(redSum/16<<16)|(g/16<<8)|b/16;
        }
        hr(rt->CreateBitmap(SizeU(80,60),pixels,80*4,BitmapProperties(PixelFormat(
            DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),&thumbs[i]));
    }
    fill(r,white,4); rt->DrawBitmap(thumbs[i].Get(),r);edge(r,0xd9d4ea,4);
}
void App::header() {
    R strip=rect(0,0,W,toolbarHeight);
    fill(strip,chrome);hit(Cmd::Block,strip);
    line(0,49.5f,W,49.5f,0x0d0f11);
    auto divider=[&](float x){line(x+.5f,15,x+.5f,35,0x414348);};
    auto group=[&](R q,Cmd id,Panel open) {
        hit(id,q);
        if(panel==open || hot.same(id))fill(inset(q,2),panel==open?soft:hoverBG,6);
    };
    bool showUpdate=updater.available;
    float pos=std::floor(W*.5f)-77;
    float fileW=min(194.f,pos-(showUpdate?358:280));
    R file=rect(5,5,fileW,40);
    group(file,Cmd::File,Panel::File);
    logo(27,25,12);
    if(fileW>=106)text(name,rect(49,4,fileW-72,41),14,ink,600);
    icon(Icon::Chevron,file.right-15,26,15,secondary,1.8f);
    divider(file.right+7);
    button(Cmd::Save,rect(file.right+12,5,40,40),Icon::Save,0,true,secondary,18);
    auto toolButton=[&](float xx,Tool which) {
        int i=int(which);
        R r=rect(xx,4,42,42);hit(Cmd::Tool,r,i);
        bool active=tool==which;
        if(active || hot.same(Cmd::Tool,i))fill(inset(r,1),active?soft:hoverBG,8);
        icon(tools[i],mx(r),25,which==Tool::Smudge?24.f:22.f,active?accent:ink,1.7f);
    };
    button(Cmd::Select,rect(file.right+54,5,40,40),Icon::Select,0,true,ink,21);
    toolButton(file.right+96,Tool::Shapes);
    toolButton(file.right+138,Tool::Fill);
    toolButton(file.right+180,Tool::Hand);
    button(Cmd::Focus,rect(file.right+223,5,40,40),Icon::Focus,0,true,secondary,19);
    if(showUpdate) {
        R r=rect(file.right+269,7,76,36);
        hit(Cmd::Update,r);
        fill(r,hot.same(Cmd::Update)?accent:highlight,6);
        text(updater.downloading?L"Getting…":L"Update",r,13,chrome,600,Center);
    }
    R control=rect(pos,5,154,40);
    group(control,Cmd::Settings,Panel::Settings);
    float x=control.left;
    if(tip()>=pixelStart)fill(rect(x+12,21,8,8),ink);
    else dot(x+16,25,clamp(3.f+std::sqrt(diameter())*.48f,3.f,8.f),ink);
    text(to_wstring(ir(diameter()))+L" px",rect(x+29,4,51,41),13,ink,500);
    icon(Icon::Opacity,x+92,25,17,secondary,1.8f);
    text(to_wstring(strength())+L"%",rect(x+106,4,46,41),13,ink,500);
    R z=rect(toolX-100,5,80,40);
    group(z,Cmd::Zoom,Panel::Zoom);
    text(to_wstring(ir(magnification()*dpi*100))+L"%",rect(z.left+1,4,55,41),13,secondary,500,Right);
    icon(Icon::Chevron,z.right-12,25,14,secondary);
    divider(toolX-10);
    toolButton(toolX,Tool::Brush);
    toolButton(toolX+45,Tool::Smudge);
    toolButton(toolX+90,Tool::Erase);
    divider(toolX+139);
    R layer=rect(W-91,4,42,42);
    group(layer,Cmd::Layers,Panel::Layers);
    icon(Icon::Layers,mx(layer),25,22,panel==Panel::Layers?accent:ink,1.7f);
    R colorButton=rect(W-49,4,42,42);group(colorButton,Cmd::Color,Panel::Color);
    dot(mx(colorButton),25,13.5f,chosen);
    ring(mx(colorButton),25,14.5f,ink,1.8f);
    sidebar();
}

void App::hint() {
    if (!tooltip || panel!=Panel::None || mode!=Idle || focus) return;
    wstring label;
    switch(hot.id) {
    case Cmd::Tool:
        label=toolName[hot.value];
        if (hot.value==0 || hot.value==4 || hot.value==1 || hot.value==6)label+=L"  ·  Tap again for options";
        break;
    case Cmd::File:label=L"File, export and help";break;
    case Cmd::Select:label=L"Select and transform  ·  V";break;
    case Cmd::Save:label=L"Save  ·  Ctrl S";break;
    case Cmd::Update:label=L"Install latest build";break;
    case Cmd::Undo:label=L"Undo  ·  Ctrl Z";break;
    case Cmd::Redo:label=L"Redo  ·  Ctrl Y";break;
    case Cmd::Layers:label=L"Layers";break;
    case Cmd::Settings:label=tip()>=pixelStart?L"Size, opacity and pixel grid":
        tool==Tool::Smudge?L"Size and strength":L"Size, opacity and stabiliser";break;
    case Cmd::Color:label=L"Colour  ·  Drag to fill";break;
    case Cmd::SideSize:label=L"Size  ·  Drag up or down";break;
    case Cmd::SideOpacity:label=tool==Tool::Smudge?L"Strength":L"Opacity";break;
    case Cmd::Zoom:label=L"Zoom and fit";break;
    case Cmd::Focus:label=L"Focus  ·  Tab";break;
    default:return;
    }
    float w=label.size()*6.5f+24;
    R r=rect(clamp(mx(hot.box)-w/2,6.f,W-w-6),56,w,29);
    if(hot.box.top>=toolbarHeight) r=rect(rightSide?W-dockWidth()-w-60:60,pointerY-14,w,29);
    fill(r,chrome,5,.97f);text(label,r,12,ink,500,Center);
}

void App::slider(float x,float y,float w,Cmd id,const wstring& label,const wstring& number,float t) {
    text(label,rect(x,y,w-64,24),14,ink,500);
    text(number,rect(x+w-80,y,80,24),14,secondary,500,Right);
    float r=x+w; y+=41;
    hit(id,rect(x-10,y-17,w+20,35));
    line(x,y,r,y,0x505358,4);
    float v=x+w*clamp(t,0.f,1.f);
    line(x,y,v,y,highlight,4);
    dot(v,y,7,ink);
}
void App::layers() {
    if (thumbState!=doc.state) {
        for (auto& t:thumbs) t.Reset();
        thumbState=doc.state;
    }
    pane(layerCard);
    float x=layerCard.left,y=layerCard.top;
    icon(Icon::Layers,x+29,y+28,21,secondary);
    text(L"Layers",rect(x+49,y,120,55),17,ink,700);
    R add=rect(x+188,y+10,36,36);
    fill(add,hot.same(Cmd::Add)?0x34514e:soft,11);
    hit(Cmd::Add,add);icon(Icon::Plus,mx(add),my(add),20,accent,2.2f);
    y+=55;
    for(int j=0;j<rows;++j) {
        int i=int(doc.layers.size())-1-j-first;
        if(i<0) break;
        R row=rect(x+9,y,216,53);
        bool on=doc.active==i;
        if(on || hot.same(Cmd::Layer,i))fill(row,on?soft:hoverBG,6);
        hit(Cmd::Layer,row,i);
        auto& l=doc.layers[i];
        button(Cmd::Visibility,rect(x+10,y+5,38,43),l.visible?Icon::Eye:Icon::Hidden,i,true,on?accent:secondary,20);
        thumbnail(rect(x+51,y+12,39,29),i);
        if(l.clipped && i>0) {
            fill(rect(x+47,y+10,9,12),chrome,2);
            line(x+50,y+12,x+50,y+18,accent,1.5f);line(x+50,y+18,x+54,y+18,accent,1.5f);
        }
        bool detail=l.opacity<255 || l.alphaLock || l.mode!=Blend::Normal || l.clipped;
        text(L"Layer "+to_wstring(l.id),rect(x+101,y+(detail?5:0),88,detail?24.f:52.f),
             14,on?accent:ink,600);
        if(detail) {
            wstring info=l.mode!=Blend::Normal?wstring(blendNames[int(l.mode)])+L"  ":l.clipped && i>0?L"Clipped  ":l.alphaLock?L"Locked  ":L"";
            if(l.opacity<255)info+=to_wstring(ir(l.opacity/2.55f))+L"%";
            text(info,rect(x+101,y+26,85,20),12,secondary);
        }
        button(Cmd::More,rect(x+185,y+5,38,43),Icon::Dots,i,true,on?accent:secondary,20);
        y+=56;
    }
    if (int(doc.layers.size())>rows) {
        button(Cmd::Scroll,rect(x+20,y,50,33),Icon::Up,-1,first>0);
        text(to_wstring(first+1)+L" – "+to_wstring(first+rows)+L" / "+to_wstring(doc.layers.size()),
            rect(x+65,y,104,33),13,secondary,600,Center);
        button(Cmd::Scroll,rect(x+164,y,50,33),Icon::Down,1,first+rows<int(doc.layers.size()));
        y+=34;
    }
    R paperRow=rect(x+10,y,214,43);
    if (hot.same(Cmd::Paper)) fill(paperRow,hoverBG,6);
    hit(Cmd::Paper,paperRow);
    icon(doc.white?Icon::Eye:Icon::Hidden,x+29,y+21,20,secondary);
    text(doc.white?L"Paper":L"Transparent",rect(x+51,y,143,42),14,secondary,500);
    R chip=rect(x+187,y+10,24,22);fill(chip,white,5);
    if (!doc.white) {
        fill(rect(chip.left,chip.top,12,11),border,2); fill(rect(mx(chip),my(chip),12,11),border,2);
    }
    edge(chip,border,5);
}
void App::popup() {
    bool middle=panel==Panel::New || panel==Panel::Help || panel==Panel::About;
    float x=toolX,y=58,w=270,h=0;
    switch(panel) {
        case Panel::File:x=8;h=482;break;
        case Panel::New:w=362;h=475;break;
        case Panel::Brushes:w=452;x=W-w-10;h=groupIndex>=pixelGroup?405.f:478.f;break;
        case Panel::Color:w=302;x=W-w-10;h=484;break;
        case Panel::Shapes:x=111;h=217;break;
        case Panel::Layer:h=474;x=W-w-10;break;
        case Panel::BlendList:h=420;x=W-w-10;break;
        case Panel::Guides:h=405;x=10;break;
        case Panel::Layers:menu=layerCard;layers();return;
        case Panel::Zoom:w=225;x=toolX-240;h=218;break;
        case Panel::Settings:x=(W-w)/2;h=tip()>=pixelStart?276.f:tool==Tool::Smudge?266.f:397.f;break;
        case Panel::Help:w=480;h=526;break;
        case Panel::About:w=458;h=330;break;
        default:return;
    }
    if (middle) {
        fill(rect(0,0,W,H),0x090b0e,0,.36f);
        x=(W-w)/2;y=(H-h)/2;
    }
    menu=rect(x,y,w,h);
    pane(menu);
    auto heading=[&](wstring label) {
        text(label,rect(x+21,y+9,w-66,40),18,ink,700);
        button(Cmd::Close,rect(x+w-47,y+10,36,36),Icon::Close,0,true,secondary,18);
    };
    float row=y+12;
    bool largePng=panel==Panel::File && Picture::valid(doc.w*8,doc.h*8,1);
    auto item=[&](Cmd id,Icon glyph,const wstring& label,const wstring& hint=L"",bool enabled=true,
                  int index=0,bool danger=false) {
        float step=panel==Panel::Layer?38.f:largePng?38.f:panel==Panel::File?42.f:49.f;
        R r=rect(x+10,row,w-20,step-1);
        if(enabled) {
            hit(id,r,index);
            if(hot.same(id,index))fill(r,hoverBG,6);
        }
        U c=enabled?(danger?red:ink):0x72767b;
        icon(glyph,x+33,my(r),20,c);
        text(label,rect(x+56,row,w-76,step-1),panel==Panel::Layer?14:15,c,600);
        if (!hint.empty()) text(hint,rect(x+w-108,row,83,step-1),13,secondary,500,Right);
        row+=step;
    };
    auto toggle=[&](Cmd id,const wchar_t* label,bool on) {
        R r=rect(x+10,row,w-20,42);hit(id,r);
        if(hot.same(id))fill(r,hoverBG,10);
        text(label,rect(x+20,row,w-85,42),14,ink,600);
        fill(rect(x+w-59,row+10,38,22),on?highlight:0x505357,11);
        dot(x+w-(on?32:48),row+21,8,white);
        row+=43;
    };
    switch(panel) {
    case Panel::File:
        item(Cmd::New,Icon::NewFile,L"New canvas",L"Ctrl N");
        item(Cmd::Open,Icon::Open,L"Open",L"Ctrl O");
        item(Cmd::Insert,Icon::Layers,L"Insert image",L"Ctrl Shift O");
        item(Cmd::Reference,Icon::Photo,ref.open?L"Hide reference":L"Reference photo",L"R");
        item(Cmd::Save,Icon::Save,L"Save",L"Ctrl S");
        item(Cmd::SaveAs,Icon::Copy,L"Save as…",L"Ctrl Shift S");
        item(Cmd::Export,Icon::Export,L"Export PNG",L"Ctrl E");
        if(largePng)item(Cmd::Export,Icon::Export,L"Export PNG at 8×",L"",true,8);
        item(Cmd::Guides,Icon::Grid,L"Drawing guides",L"D");
        item(Cmd::Help,Icon::Help,L"Help and preferences",L"F1");
        item(Cmd::Update,Icon::Down,updater.downloading?L"Downloading…":
            updater.busy()?L"Checking…":updater.available?L"Install update":L"Check for updates",
            L"B"+to_wstring(updates::installed));
        item(Cmd::About,Icon::Info,L"About Drawdrey",L"v" DRAWDREY_VERSION);
        break;
    case Panel::About:{
        heading(L"About Drawdrey");
        fill(rect(x+23,y+65,74,74),chrome,14);
        logo(x+60,y+102,25);
        text(L"Drawdrey",rect(x+115,y+59,w-134,38),25,ink,700);
        text(L"Version " DRAWDREY_VERSION L"   ·   Build "+to_wstring(updates::installed)+L"   ·   Windows x64",
            rect(x+116,y+96,w-136,23),14,secondary);
        text(installedCopy?L"Installed for this user":L"Portable copy",rect(x+116,y+119,w-136,22),13,highlight,600);
        line(x+23,y+162,x+w-23,y+162,border);
        text(L"Created by " DRAWDREY_AUTHOR,rect(x+23,y+177,w-46,28),16,ink,600);
        text(L"Drawdrey is a drawing app for Windows pens and tablets.",rect(x+23,y+211,w-46,22),15,secondary);
        text(L"You can draw and save your work offline.",rect(x+23,y+233,w-46,22),15,secondary);
        auto link=[&](Cmd id,float offset,const wchar_t* label,bool primary) {
            R r=rect(x+offset,y+271,200,38);
            hit(id,r);
            fill(r,primary?(hot.same(id)?accent:highlight):(hot.same(id)?border:hoverBG),7);
            text(label,r,14,primary?chrome:ink,600,Center);
        };
        link(Cmd::Project,23,L"Project on GitHub",false);
        if(installedCopy)link(Cmd::Update,235,updater.available?L"Install update":L"Check for updates",true);
        else link(Cmd::GetInstaller,235,L"Get installer",true);
        break;}
    case Panel::Settings:{
        text(tool==Tool::Brush?brushInfo[brush].name:toolName[int(tool)],rect(x+18,y+8,w-80,32),15,ink,600);
        if(usesTip() || tool==Tool::Shapes) {
            R choose=rect(x+10,y+4,w-60,40);
            hit(usesTip()?Cmd::Brushes:Cmd::Shapes,choose);
            icon(Icon::Chevron,choose.right-16,y+25,15,secondary);
        }
        button(Cmd::Close,rect(x+w-45,y+6,36,36),Icon::Close,0,true,secondary,17);
        slider(x+21,y+48,w-42,Cmd::Size,L"Size",to_wstring(ir(diameter()))+L" px",std::sqrt((diameter()-1)/199));
        slider(x+21,y+111,w-42,Cmd::Opacity,tool==Tool::Smudge?L"Strength":L"Opacity",to_wstring(strength())+L"%",strength()/100.f);
        line(x+20,y+177,x+w-20,y+177,border);
        if(tip()>=pixelStart) {
            row=y+184;toggle(Cmd::PixelGrid,L"Pixel grid",pixelGrid);
            text(L"Fixed width · No smoothing",rect(x+20,y+230,w-36,28),14,secondary);
            break;
        }
        text(L"Pen pressure",rect(x+20,y+183,172,25),14,ink,500);
        constexpr const wchar_t* levels[]={L"Off",L"Light",L"Normal",L"Firm"};
        for(int i=0;i<4;++i) {
            R q=rect(x+12+i*61.5f,y+213,61.5f,39);hit(Cmd::Response,q,i);
            bool on=i==(pressure?response:0);
            fill(inset(q,1),on?soft:hot.same(Cmd::Response,i)?hoverBG:chrome,6);
            text(levels[i],q,13,on?accent:secondary,600,Center);
        }
        if(tool!=Tool::Smudge) {
            slider(x+21,y+266,w-42,Cmd::Stabilise,L"Stabiliser",
                   stabilisation?to_wstring(stabilisation)+L"%":L"Off",stabilisation*.01f);
            R box=rect(x+18,y+333,w-36,48);
            fill(box,chrome,6);
            Stabiliser demo;
            Point prev{box.left+10,my(box)},lastRaw=prev;
            demo.reset(prev,1,stabilisation);
            for(int j=1;j<=52;j++) {
                float t=j/52.f;
                Point p{box.left+10+t*(width(box)-20),my(box)+11*std::sin(t*pi*2)+
                        (j<52?9*(media::noise(j,54)-.5f):0)};
                line(lastRaw.x,lastRaw.y,p.x,p.y,faint,1,.55f);
                demo.push(p,j==52,[&](Point q){
                    line(prev.x,prev.y,q.x,q.y,highlight,2);prev=q;
                });
                lastRaw=p;
            }
        }
        break;}
    case Panel::Zoom:
        item(Cmd::Fit,Icon::Fit,L"Fit canvas",L"0");
        item(Cmd::Actual,Icon::Rect,L"Actual size",L"100%");
        item(Cmd::ZoomIn,Icon::Plus,L"Zoom in");
        item(Cmd::ZoomOut,Icon::Minus,L"Zoom out");break;
    case Panel::New:
        heading(L"New canvas");row=y+55;
        for(int i=0;i<int(_countof(sizes));i++) {
            R r=rect(x+9,row,w-18,52);hit(Cmd::NewSize,r,i);
            if(hot.same(Cmd::NewSize,i))fill(r,hoverBG,6);
            auto [a,b]=pageSize(i);
            float scale=27.f/max(a,b);
            edge(rect(x+37-a*.5f*scale,row+26-b*.5f*scale,a*scale,b*scale),i?secondary:highlight,1,1.5f);
            text(sizes[i],rect(x+68,row,w-190,52),14,i?ink:accent,500);
            text(to_wstring(a)+L" × "+to_wstring(b),rect(x+w-141,row,118,52),13,secondary,500,Right);
            row+=52;
        }
        line(x+20,row+3,x+w-20,row+3,border);
        text(L"Pixel art",rect(x+20,row+10,108,24),15,ink,600);
        text(L"Square canvas · px",rect(x+125,row+10,w-146,24),13,secondary,500,Right);
        for(int i=int(_countof(sizes));i<int(_countof(dimensions));i++) {
            R r=rect(x+16+(i-_countof(sizes))*66,row+42,65,44);
            hit(Cmd::NewSize,r,i);
            fill(inset(r,2),hot.same(Cmd::NewSize,i)?hoverBG:soft,6);
            text(to_wstring(dimensions[i][0]),r,15,accent,600,Center);
        }
        break;
    case Panel::Brushes:{
        heading(tool==Tool::Erase?L"Eraser brushes":tool==Tool::Smudge?L"Smudge brushes":L"Brush library");
        int book=collection(groupIndex);
        bool pixels=book==2;
        constexpr const wchar_t* tabs[]={L"Studio",L"Jelly",L"Pixel"};
        fill(rect(x+163,y+9,237,39),chrome,8);
        for(int i=0;i<3;++i) {
            R r=rect(x+165+78*i,y+11,77,35);
            hit(Cmd::Collection,r,i);
            bool on=i==book;
            if(on || hot.same(Cmd::Collection,i))fill(r,on?soft:hoverBG,6);
            int count=firstTip(collectionStart[i+1])-firstTip(collectionStart[i]);
            text(wstring(tabs[i])+L"  "+to_wstring(count),r,13,on?accent:ink,600,Center);
        }
        constexpr const wchar_t* details[]={
            L"Smooth ink",L"Fine grain",L"Translucent",L"Soft fade",L"Fine bristles",
            L"Rough edge",L"Loose grain",L"Wax texture",L"Dense colour",L"Split bristles",
            L"Pigment pools",L"Fine mist",L"Dot pattern",L"Fine lines",L"Angled edge",
            L"Tapered lines",L"Even outlines",L"Flat colour",L"Fine strands",L"Soft shading",
            L"High shine",L"Broken glints",L"Wet shimmer",L"Clear centre",L"Pearl sheen",
            L"Bright core",L"Diffuse halo",L"Tap or drag",L"Fine sparks",L"Soft circles",
            L"Matte paint",L"Paint ridges",L"Wet edges",L"Split fibres",L"Soft pools",
            L"Fine lead",L"Deep shade",L"Chalk grain",L"Tinted edges",L"Tapered ink",
            L"Juicy shine",L"Warm gloss",L"See-through",L"Soft lustre",L"Tap or drag",
            L"Smooth taper",L"Light grain",L"Grainy tilt",L"Fine points",L"Even lines",
            L"Opaque colour",L"Build up colour",L"Creamy edges",L"Light layers",L"Wet splatter",
            L"Airy tint",L"Fine powder",L"Picks up colour",L"Milky tint",L"Lit edge",
            L"Bright taper",L"Short dashes",L"Twin glints",L"Silky strands",L"Soft sheen",
            L"Tiny sparkles",L"Rough flecks",L"Glossy hearts",L"Clear centres",L"Cut facets",
            L"Single cells",L"Square nib",L"Broad blocks",L"Chunky flecks",L"Fine specks",L"Thick spray",
            L"Round spray",L"Paired angles",L"Leaf clusters",L"Petals",L"Star glints"
        };
        static_assert(_countof(details)==brushCount);
        line(x+125,y+57,x+125,y+h-68,border);
        int startGroup=collectionStart[book],limit=collectionStart[book+1];
        for(int i=startGroup;i<limit;++i) {
            R r=rect(x+10,y+56+(i-startGroup)*45,105,42);hit(Cmd::BrushGroup,r,i);
            bool on=i==groupIndex;
            if(on || hot.same(Cmd::BrushGroup,i))fill(r,on?soft:hoverBG,7);
            text(brushGroups[i],rect(r.left+12,r.top,88,42),14,on?accent:ink,on?600:500);
            if(i==groupOf(tip()) && !on)dot(r.right-9,my(r),2.5f,highlight);
        }
        float col=x+136;
        row=y+55;
        for(int i=firstTip(groupIndex);i<firstTip(groupIndex+1);i++) {
            R r=rect(col,row,w-146,58);hit(Cmd::Brush,r,i);
            bool on=i==tip();
            if(on || hot.same(Cmd::Brush,i))fill(r,on?soft:hoverBG,7);
            text(brushInfo[i].name,rect(col+11,row+6,115,25),14,on?accent:ink,600);
            text(details[i],rect(col+11,row+29,115,21),12,on?highlight:secondary,500);
            constexpr U swatches[]={0xbd8aff,0x9bc2ff,0xee7198,0x58c6eb,0xca97ff,
                                    0x5196ff,0xb278ff,0xffbf5d,0xff92d8,0x54ceef};
            constexpr U jellyColours[]={0xfa477f,0xf28b31,0x51cfea,0xb876fb,0x4ee7db,
                0xffa3b2,0xffcdba,0xca9bff,0xf6a7ee,0xffdca6,
                0xfb91a6,0xf76296,0xfcb873,0xb590fa,0x49cfed,
                0xff7d99,0xf79fc1,0xce9aff,0xffc29b,0x64e3f0,
                0xffccec,0xff6e94,0x85ceff,0xf1acff,0x978cff,
                0xffe99d,0xffad6c,0xf45287,0x7ddcf9,0xbe94ff};
            static_assert(_countof(jellyColours)==pixelStart-jellyStart);
            U tint=on?accent:ink;
            if(i>=int(Brush::Gloss) && i<=int(Brush::Bokeh) && tool==Tool::Brush)
                tint=swatches[i-int(Brush::Gloss)];
            if(book==1 && tool==Tool::Brush)tint=jellyColours[i-jellyStart];
            if(pixels && tool==Tool::Brush) {
                constexpr U colours[]={0x98e7df,0x87cceb,0xb6a3f6,0xffb783,0xffdd8e,0xd99ef2,0x75dacf,
                                       0xade481,0x5cd9a1,0xff95b8,0xffdf8d};
                tint=colours[i-pixelStart];
            }
            sample(rect(col+120,row+6,175,46),i,tint);
            row+=59;
        }
        if(pixels) {
            text(pixelGrid && magnification()*dpi<7?L"Zoom in to see the pixel grid":
                 L"Whole pixels · Fixed width · No smoothing",rect(col+10,y+300,292,32),13,secondary);
        } else {
            text(L"Texture",rect(col+10,row,120,26),13,secondary,600);
            constexpr const wchar_t* grains[]={L"None",L"Paper",L"Linen",L"Speckle"};
            for(int i=0;i<4;++i) {
                R r=rect(col+i*76.5f,row+27,76.5f,37);hit(Cmd::Texture,r,i);
                bool on=int(texture())==i;
                fill(inset(r,1),on?soft:hot.same(Cmd::Texture,i)?hoverBG:chrome,6);
                text(grains[i],r,13,on?accent:secondary,600,Center);
            }
        }
        line(x+16,y+h-54,x+w-16,y+h-54,border);
        auto option=[&](Cmd id,float xx,const wchar_t* label,bool on) {
            R r=rect(xx,y+h-49,209,42);hit(id,r);
            if(hot.same(id))fill(r,hoverBG,8);
            text(label,rect(xx+10,r.top,146,42),14,ink,600);
            fill(rect(xx+161,r.top+10,38,22),on?highlight:0x505357,11);
            dot(xx+(on?188:172),my(r),8,white);
        };
        if(pixels)option(Cmd::PixelGrid,x+10,L"Pixel grid",pixelGrid);
        else option(Cmd::Pressure,x+10,L"Pen pressure",pressure);
        R more=rect(x+232,y+h-49,209,42);
        auto cmd=pixels?Cmd::New:Cmd::Settings;
        hit(cmd,more);
        if(hot.same(cmd))fill(more,hoverBG,7);
        wstring label=pixels?L"New pixel canvas":tool==Tool::Smudge?L"Smudge settings":
            L"Stabiliser   "+(stabilisation?to_wstring(stabilisation)+L"%":wstring(L"Off"));
        text(label,rect(more.left+10,more.top,173,42),14,ink,600);
        icon(Icon::Chevron,more.right-18,my(more),16,secondary);
        break;}
    case Panel::Shapes:
        heading(L"Shapes");row=y+56;
        item(Cmd::Shape,Icon::Line,L"Line",L"",true,0);
        item(Cmd::Shape,Icon::Oval,L"Ellipse",L"",true,1);
        item(Cmd::Shape,Icon::Rect,L"Rectangle",L"",true,2);break;
    case Panel::Guides:{
        heading(L"Drawing guides");
        row=y+55;
        for(int i=0;i<5;++i) {
            R r=rect(x+10,row,w-20,43);hit(Cmd::Mirror,r,i);
            if(mirror==i || hot.same(Cmd::Mirror,i))fill(r,mirror==i?soft:hoverBG,7);
            U c=mirror==i?accent:secondary;
            float cx=x+34,cy=my(r);
            if(i==0)icon(Icon::Clear,cx,cy,19,c);
            if(i==1 || i>=3)line(cx,cy-9,cx,cy+9,c,1.6f);
            if(i>=2)line(cx-9,cy,cx+9,cy,c,1.6f);
            if(i==4) {line(cx-7,cy-7,cx+7,cy+7,c,1.6f);line(cx-7,cy+7,cx+7,cy-7,c,1.6f);}
            text(guideNames[i],rect(x+58,row,150,43),15,mirror==i?accent:ink,600);
            if(mirror==i)icon(Icon::Check,x+w-34,cy,18,accent);
            row+=44;
        }
        row+=5;toggle(Cmd::Grid,L"Square grid",grid);
        toggle(Cmd::PixelGrid,L"Pixel grid  ·  P",pixelGrid);
        text(L"Guides stay out of exported images.",rect(x+20,row,w-35,30),13,secondary);
        break;}
    case Panel::BlendList:
        heading(L"Blend mode");row=y+54;
        for(int i=0;i<int(Blend::Count);i++) {
            R r=rect(x+10,row,w-20,43);hit(Cmd::BlendMode,r,i);
            bool selected=doc.current().mode==Blend(i);
            if(selected || hot.same(Cmd::BlendMode,i))fill(r,selected?soft:hoverBG,6);
            dot(x+33,row+21,11,0xec9459);dot(x+44,row+21,11,0x5f89cf);
            dot(x+39,row+21,6,compositePixel(0xff5f89cf,0xffec9459,Blend(i))&0xffffff);
            text(blendNames[i],rect(x+67,row,w-113,43),15,selected?accent:ink,600);
            if(selected)icon(Icon::Check,x+w-34,row+21,19,accent);
            row+=44;
        }
        break;
    case Panel::Layer:
        heading(L"Layer "+to_wstring(doc.current().id));
        slider(x+22,y+60,w-44,Cmd::LayerOpacity,L"Opacity",to_wstring(ir(doc.current().opacity/2.55f))+L"%",
               doc.current().opacity/255.f);
        row=y+110;
        item(Cmd::BlendList,Icon::Layers,L"Blend mode",blendNames[int(doc.current().mode)]);
        toggle(Cmd::AlphaLock,L"Alpha Lock",doc.current().alphaLock);
        if(doc.active || doc.current().clipped)toggle(Cmd::Clip,L"Clipping Mask",doc.current().clipped);
        else item(Cmd::Clip,Icon::Merge,L"Clipping Mask",L"",false);
        item(Cmd::Up,Icon::Up,L"Move up",L"",doc.active+1<int(doc.layers.size()));
        item(Cmd::Down,Icon::Down,L"Move down",L"",doc.active>0);
        item(Cmd::Duplicate,Icon::Copy,L"Duplicate",L"",doc.room());
        item(Cmd::Merge,Icon::Merge,L"Merge down",L"",doc.canMerge());
        item(Cmd::Clear,Icon::Clear,L"Clear layer");
        item(Cmd::Delete,Icon::Delete,L"Delete layer",L"",doc.layers.size()>1,0,true);break;
    case Panel::Color:{
        heading(L"Colour");
        dot(x+115,y+29,12,chosen);ring(x+115,y+29,12,border);
        wchar_t hex[16]; swprintf_s(hex,L"#%06X",chosen);
        text(hex,rect(x+139,y+9,102,40),14,secondary,600);
        colourWheel();
        text(L"Recent",rect(x+21,y+314,152,25),13,secondary,600);
        for(int i=0;i<6;++i) {
            float cx=x+41+44*i,cy=y+358;
            R chip=rect(cx-17,cy-13,34,26);
            if(i<int(recent.size())) {
                hit(Cmd::Recent,rect(cx-21,cy-18,42,36),i);
                fill(chip,recent[i],5);
            }
            edge(chip,hot.same(Cmd::Recent,i)?ink:border,5);
        }
        line(x+19,y+384,x+w-19,y+384,border);
        for(int i=0;i<12;i++) {
            float cx=x+41+44*(i%6),cy=y+408+42*(i/6);
            hit(Cmd::Swatch,rect(cx-21,cy-21,42,42),i);
            dot(cx,cy,13,palette[i]);ring(cx,cy,13,white,1,.12f);
            if(palette[i]==chosen || hot.same(Cmd::Swatch,i))ring(cx,cy,16,ink,1.5f);
        }
        break;}
    case Panel::Help:{
        heading(L"Drawing tips");
        auto tip=[&](float yy,const wchar_t* label,const wchar_t* desc) {
            text(label,rect(x+23,y+yy,132,32),14,ink,600);
            text(desc,rect(x+151,y+yy,w-162,32),14,secondary,500);
        };
        tip(50,L"Brush tips",L"Tap the active brush, smudge or eraser.");
        tip(82,L"Side controls",L"Drag for size above and opacity below.");
        tip(114,L"Colours",L"Drag the colour circle onto an area to fill.");
        tip(146,L"Hold still",L"Pick a colour, or draw then hold to snap.");
        tip(178,L"Undo and redo",L"Tap with two fingers to undo, three to redo.");
        tip(210,L"Move and zoom",L"Drag to pan. Pinch to zoom, twist to rotate.");
        tip(242,L"Layers",L"Tap ••• for Alpha Lock and other options.");
        tip(274,L"Save",L"Save layers as .drawdrey or export a PNG.");
        tip(306,L"Shortcuts",L"V select   D guides   R reference   Tab focus");
        line(x+24,y+337,x+w-24,y+337,border);
        row=y+340;
        toggle(Cmd::SwapSide,L"Side controls on the right",rightSide);
        toggle(Cmd::Hold,L"Hold to pick colours and snap shapes",holdGestures);
        toggle(Cmd::Touch,L"Draw with a finger",touchDraw);
        item(Cmd::Guides,Icon::Grid,L"Drawing guides",guideNames[mirror]);
        break;}
    default:break;
    }
}

void App::scene() {
    layout(); hits.clear();
    if(web){drawImageSearch();baseHits=hits.size();return;}
    if(rotation)rt->SetTransform(Matrix3x2F::Rotation(rotation*180/pi,{mx(paper),my(paper)}));
    drawPicture();
    if(grid || pixelGrid || mirror)guides();
    if(area.open)selectionOutline();
    if(rotation)rt->SetTransform(Matrix3x2F::Identity());
    if(area.open)selectionBar();
    else if (!focus) header();
    else {
        R back=rect(W-48,5,42,42);
        hit(Cmd::Block,back);
        fill(inset(back,4),chrome,6,hot.same(Cmd::Focus)?.95f:.55f);
        button(Cmd::Focus,back,Icon::Close,0,true,ink,16);
    }
    drawReference();
    baseHits=hits.size();
    popup();hint();feedback();
    if (GetTickCount64()<noticeUntil) {
        float w=min(515.f,notice.size()*8.1f+58);
        R q=rect(mx(work)-w/2,focus?16.f:64.f,w,42);
        fill(q,chrome,7,.94f);
        text(notice,inset(q,6),14,white,600,Center);
    }
    if (!area.open && hoverCanvas && panel==Panel::None && !space && (mode==Idle || mode==Stroke || mode==Slider)
        && (usesTip() || reverse) && !testing) {
        float size=reverse?eraseSize():diameter();
        if((reverse?eraseTip():tip())>=pixelStart) {
            Point p=local(pointerX,pointerY);
            float m=magnification();
            int n=ir(size);
            R cell=rect(paper.left+(std::floor(p.x)-n/2)*m,paper.top+(std::floor(p.y)-n/2)*m,n*m,n*m);
            if(rotation)rt->SetTransform(Matrix3x2F::Rotation(rotation*180/pi,{mx(paper),my(paper)}));
            edge(cell,white,0,2,.9f);edge(cell,chrome,0,1,.9f);
            if(rotation)rt->SetTransform(Matrix3x2F::Identity());
            return;
        }
        float r=size*.5f*magnification()*(mode==Stroke?raw.p:1);
        if (r>2) {
            ring(pointerX,pointerY,r,white,2,.84f);ring(pointerX,pointerY,r,chrome,1,.85f);
        }
    }
}
