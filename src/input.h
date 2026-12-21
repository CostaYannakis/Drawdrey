#pragma once
bool App::save(bool saveAs,bool exporting) {
    dialog=true;
    wstring file=exporting||saveAs?L"":path;
    if (file.empty()) file=files::choose(hwnd,exporting?files::Export:files::Save,name);
    dialog=false;
    if (file.empty()) return false;
    try {
        if (exporting) {
            doc.composite(); files::png(file,doc.w,doc.h,doc.merged.data());
            toast(L"PNG exported");
        } else {
            files::save(doc,file); path=file; name=files::title(file); saved=doc.state;
            recovery.clear(); title(); toast(L"Drawing saved");
        }
        return true;
    } catch (...) {
        MessageBoxW(hwnd,L"Drawdrey couldn't save that file. Try a different name or folder, or check the free space.",
                    L"Couldn't save",MB_ICONERROR);
        return false;
    }
}
bool App::confirm() {
    if (!modified()) return true;
    dialog=true;
    int answer=MessageBoxW(hwnd,(L"Save changes to “"+name+L"” before continuing?").c_str(),
                          L"Drawdrey",MB_YESNOCANCEL|MB_ICONQUESTION);
    dialog=false;
    return answer==IDNO || (answer==IDYES && save());
}
void App::open(wstring file) {
    if (file.empty()) {
        dialog=true;file=files::choose(hwnd,files::Open,L"");dialog=false;
    }
    if (file.empty()) return;
    bool project=files::endsWith(file,L".drawdrey");
    try {
        Picture p=project?files::load(file):files::importImage(file);
        if(!confirm())return;
        // If the user saved over the file we were about to open, read the new version.
        if (project && !_wcsicmp(path.c_str(),file.c_str())) p=files::load(file);
        replace(std::move(p),project?file:L"",files::title(file));
        recovery.clear();
    } catch (...) {
        MessageBoxW(hwnd,L"Choose a Drawdrey drawing, PNG, JPEG or BMP. Images can be up to 4,096 pixels per side and 12 megapixels.",
                    L"Couldn't open picture",MB_ICONWARNING);
    }
}
void App::action(Hit h) {
    auto before=doc.state;
    auto was=panel;
    panel=Panel::None;
    int i=h.value;

    switch(h.id) {
    case Cmd::File:if(was!=Panel::File)panel=Panel::File;break;
    case Cmd::New:panel=Panel::New;break;
    case Cmd::NewSize:
        if (confirm()) { newPage(i);recovery.clear(); }
        break;
    case Cmd::Open:open();break;
    case Cmd::Save:save();break;
    case Cmd::SaveAs:save(true);break;
    case Cmd::Export:save(false,true);break;
    case Cmd::Help:panel=Panel::Help;break;
    case Cmd::Update:checkUpdate();break;
    case Cmd::Focus:{
        float old=fit;
        focus=!focus;layout();
        if(zoom!=1 || panX || panY) {panX*=fit/old;panY*=fit/old;layout();}
        break;}
    case Cmd::Undo:doc.undo();break;
    case Cmd::Redo:doc.undo(false);break;
    case Cmd::Tool:
        if(tool==Tool::Brush && !i && was!=Panel::Brushes) panel=Panel::Brushes;
        if(tool==Tool::Shapes && i==int(tool) && was!=Panel::Shapes) panel=Panel::Shapes;
        setTool(Tool(i));break;
    case Cmd::Shapes:panel=Panel::Shapes;break;
    case Cmd::Brushes:panel=Panel::Brushes;break;
    case Cmd::BrushGroup:groupIndex=i;panel=Panel::Brushes;break;
    case Cmd::Texture:grain=Grain(i);panel=Panel::Brushes;break;
    case Cmd::Shape:setTool(Tool::Shapes);shape=i;break;
    case Cmd::Brush:setTool(Tool::Brush);brush=i;break;
    case Cmd::Color:if(was!=Panel::Color)panel=Panel::Color;break;
    case Cmd::Settings:if(was!=Panel::Settings)panel=Panel::Settings;break;
    case Cmd::Layers:if(was!=Panel::Layers) {reveal();panel=Panel::Layers;}break;
    case Cmd::Zoom:if(was!=Panel::Zoom)panel=Panel::Zoom;break;
    case Cmd::Swatch:setColor(palette[i]);colorMode();break;
    case Cmd::Layer:doc.active=i;break;
    case Cmd::Visibility:doc.properties(i,!doc.layers[i].visible,doc.layers[i].opacity);panel=Panel::Layers;break;
    case Cmd::More:doc.active=i;panel=Panel::Layer;break;
    case Cmd::Scroll:first+=i;panel=Panel::Layers;break;
    case Cmd::Paper:doc.paper();panel=Panel::Layers;break;
    case Cmd::Add:
        if(doc.room())doc.addLayer();else toast(L"Layer limit reached for this canvas");
        break;
    case Cmd::Delete:doc.removeLayer();toast(L"Layer deleted   ·   Undo to restore");break;
    case Cmd::Clear:doc.clear();toast(L"Layer cleared   ·   Undo to restore");break;
    case Cmd::Up:doc.reorder(1);break;
    case Cmd::Down:doc.reorder(-1);break;
    case Cmd::Merge:doc.mergeDown();break;
    case Cmd::Duplicate:doc.addLayer(true);break;
    case Cmd::Pressure:pressure=!pressure;panel=was;break;
    case Cmd::Smooth:smooth=!smooth;panel=was;break;
    case Cmd::Mirror:mirror=!mirror;panel=was;break;
    case Cmd::Touch:touchDraw=!touchDraw;panel=was;break;
    case Cmd::ZoomIn:view(zoom*1.25f,mx(work),my(work));panel=was;break;
    case Cmd::ZoomOut:view(zoom*.8f,mx(work),my(work));panel=was;break;
    case Cmd::Fit:center();break;
    case Cmd::Actual:view(1/(fit*dpi),mx(work),my(work));break;
    default:break;
    }
    if(panel==Panel::Brushes && was!=Panel::Brushes)groupIndex=brush/5;
    if(was==Panel::Layer && (h.id==Cmd::Up || h.id==Cmd::Down || h.id==Cmd::Duplicate ||
       h.id==Cmd::Merge || h.id==Cmd::Close || h.id==Cmd::Delete)) panel=Panel::Layers;
    if(before!=doc.state) { if(h.id!=Cmd::Visibility && h.id!=Cmd::Paper)reveal(); changed(); }
    hot={};tooltip=false;hoverCanvas=false;repaint();
}
void App::adjust(float x,float y) {
    R r=drag.box;
    float t=clamp((x-r.left-10)/(width(r)-20),0.f,1.f);
    switch(drag.id) {
    case Cmd::Size:diameter()=1.f+ir(199*t*t);break;
    case Cmd::Opacity:strength()=max(1,ir(100*t));break;
    case Cmd::LayerOpacity:doc.current().opacity=ir(255*t);doc.dirty=doc.all();break;
    case Cmd::SV:
        saturation=clamp((x-svBox.left)/width(svBox),0.f,1.f);
        value=1-clamp((y-svBox.top)/height(svBox),0.f,1.f);
        chosen=hsv(hue,saturation,value);colorMode();break;
    case Cmd::Hue:
        hue=clamp((x-hueBox.left)/width(hueBox),0.f,1.f);
        chosen=hsv(hue,saturation,value);colorMode();break;
    default:break;
    }
    repaint();
}
void App::segment(Point p,Point q) {
    doc.segment(p,q,activeStyle);
    if(mirror) { p.x=doc.w-p.x;q.x=doc.w-q.x;doc.segment(p,q,activeStyle); }
}
void App::pick(float x,float y) {
    auto p=local(x,y);
    if(p.x<0||p.x>=doc.w||p.y<0||p.y>=doc.h)return;
    doc.composite();
    setColor(over(doc.merged[int(p.y)*doc.w+int(p.x)],0xffffffff)&0xffffff);
    repaint();
}
void App::down(float x,float y,float pressureValue,bool eraser,int button) {
    if (mode!=Idle || dialog) return;
    pointerX=x;pointerY=y;
    noticeUntil=0;tooltip=false;
    drag=target(x,y);hot=drag;
    if (panel!=Panel::None && !inside(menu,x,y)) {
        bool modal=panel==Panel::New || panel==Panel::Help;
        if(modal || y>=toolbarHeight || focus) {
            bool resume=!modal && panel!=Panel::File && panel!=Panel::Layer && (button==1 || button==3);
            panel=Panel::None;hot={};repaint();
            if(!resume)return;
        }
    }
    if (drag.id!=Cmd::None) {
        if(drag.id==Cmd::Size || drag.id==Cmd::Opacity || drag.id==Cmd::LayerOpacity ||
           drag.id==Cmd::SV || drag.id==Cmd::Hue) {
            mode=Slider;layerStart=doc.current().opacity;adjust(x,y);
        } else if (drag.id!=Cmd::Block) mode=Click;
        repaint();return;
    }
    if(panel!=Panel::None) return;
    start={x,y,1};
    if (space || button==2 || (tool==Tool::Hand && !eraser && button!=3)) {
        mode=Panning;originX=panX;originY=panY;return;
    }
    if(!inside(paper,x,y))return;
    if((tool==Tool::Pick && !eraser) || button==3) { mode=Picking;pick(x,y);return; }
    if(!doc.current().visible || !doc.current().opacity) { toast(L"Show the selected layer to draw on it");return; }
    reverse=eraser;
    bool erase=eraser || tool==Tool::Erase;
    activeStyle={erase?Brush::Ink:Brush(brush),chosen,erase?eraserSize:diameter(),
                 ir((erase?eraserOpacity:opacity)*2.55f),erase,erase?Grain::None:grain};
    start=last=raw=local(x,y,pressure?pressureValue:1);
    if(!erase && tool==Tool::Fill) {
        doc.fill(int(start.x),int(start.y),activeStyle);changed();return;
    }
    doc.begin();
    if(!erase && tool==Tool::Shapes) mode=Shaping;
    else { mode=Stroke;segment(start,start); }
    repaint();
}
void App::move(float x,float y,float p) {
    pointerX=x;pointerY=y;
    if(mode==Idle || mode==Click) {
        auto h=target(x,y);
        bool overCanvas=h.id==Cmd::None && inside(paper,x,y) && panel==Panel::None;
        if (!hot.same(h.id,h.value)) {hoverSince=GetTickCount64();tooltip=false;repaint();}
        if (hoverCanvas || overCanvas) repaint();
        hot=h;hoverCanvas=overCanvas;
        return;
    }
    if(mode==Panning) {
        panX=originX+x-start.x;panY=originY+y-start.y;layout();
    } else if (mode==Slider) adjust(x,y);
    else if (mode==Picking) pick(x,y);
    else if (mode==Stroke || mode==Shaping) {
        Point q=local(x,y,pressure?p:1.f);
        q.x=clamp(q.x,-float(doc.w)*2,doc.w*3.f);q.y=clamp(q.y,-float(doc.h)*2,doc.h*3.f);
        raw=q;
        if(mode==Shaping) doc.shape(start,q,activeStyle,Shape(shape));
        else {
            float dx=q.x-last.x,dy=q.y-last.y;
            float dist=std::sqrt(dx*dx+dy*dy)*magnification();
            if (smooth) q=last.mix(q,clamp(.44f+dist*.027f,.44f,.97f));
            segment(last,q);last=q;
        }
    }
    repaint();
}
void App::up(float x,float y,bool cancel) {
    auto old=mode;mode=Idle;pointer=-1;mouseButton=0;penDown=false;reverse=false;
    if(old==Click && !cancel && target(x,y).same(drag.id,drag.value)) { action(drag);return; }
    if(old==Stroke || old==Shaping) {
        if(cancel)doc.previewReset();
        else if (old==Stroke) {
            Point end=local(x,y,raw.p);
            segment(last,raw);
            if(abs(end.x-raw.x)+abs(end.y-raw.y)>.05f)segment(raw,end);
        } else doc.shape(start,local(x,y),activeStyle,Shape(shape));
        doc.commit();changed();
    } else if(old==Slider && drag.id==Cmd::LayerOpacity) {
        auto& layer=doc.current();
        int val=layer.opacity;layer.opacity=layerStart;
        if(!cancel)doc.properties(doc.active,layer.visible,val);
        doc.dirty=doc.all();changed();
    } else if(old==Picking && !cancel) {
        pick(x,y);if(tool==Tool::Pick)setTool(previous);
    }
    hoverCanvas=false;repaint();
}

void App::touch(UINT msg,U id,float x,float y) {
    ULONGLONG elapsed=GetTickCount64()-penTime;
    if (penDown || (penNear && elapsed<1000) || elapsed<240 || dialog || mouseButton) {
        contacts.clear();return;
    }
    if (msg==WM_POINTERDOWN) {
        if (contacts.empty()) {
            if (mode!=Idle)return;
            contacts[id]={x,y}; pointer=int(id);
            bool control=target(x,y).id!=Cmd::None;
            down(x,y,1,false,control||touchDraw?1:2);
        } else if (contacts.size()==1 && (mode==Panning || mode==Stroke || mode==Shaping)) {
            up(pointerX,pointerY,true);contacts[id]={x,y};
            mode=Panning;
        }
        return;
    }
    auto it=contacts.find(id);
    if(it==contacts.end())return;
    if(msg==WM_POINTERUP || msg==WM_POINTERCAPTURECHANGED) {
        contacts.erase(it);
        if(contacts.empty()) up(x,y,msg!=WM_POINTERUP);
        else {
            auto pt=contacts.begin()->second;
            start={pt.x,pt.y,1};originX=panX;originY=panY;
        }
        return;
    }
    if(contacts.size()==2) {
        auto other=(it==contacts.begin()?contacts.rbegin()->second:contacts.begin()->second);
        auto pt=it->second;
        float d0=std::hypot(pt.x-other.x,pt.y-other.y),d1=std::hypot(x-other.x,y-other.y);
        if(d0>5 && d1>5) view(zoom*d1/d0,(pt.x+other.x)*.5f,(pt.y+other.y)*.5f);
        panX+=(x-pt.x)*.5f;panY+=(y-pt.y)*.5f;layout();repaint();
    } else move(x,y,1);
    it->second={x,y};
}
void App::key(WPARAM code) {
    if(dialog)return;
    if(code==VK_ESCAPE) {
        if(mode!=Idle) up(pointerX,pointerY,true);
        else if(panel!=Panel::None) {panel=Panel::None;repaint();}
        else if(focus)action({Cmd::Focus});
        else setTool(Tool::Brush);
        repaint();return;
    }
    if(mode!=Idle)return;
    bool ctrl=GetKeyState(VK_CONTROL)<0,shift=GetKeyState(VK_SHIFT)<0;
    if(ctrl) {
        switch(code) {
        case 'Z':action({shift?Cmd::Redo:Cmd::Undo});break;
        case 'Y':action({Cmd::Redo});break;
        case 'N':action({Cmd::New});break;
        case 'S':action({shift?Cmd::SaveAs:Cmd::Save});break;
        case 'E':action({Cmd::Export});break;
        case 'O':action({Cmd::Open});break;
        case '0':action({Cmd::Fit});break;
        }
        return;
    }
    if(code==VK_SPACE){space=true;return;}
    panel=Panel::None;
    switch(code) {
    case VK_TAB:action({Cmd::Focus});break;
    case 'B':setTool(Tool::Brush);break;
    case 'E':setTool(Tool::Erase);break;
    case 'G':setTool(Tool::Fill);break;
    case 'I':setTool(Tool::Pick);break;
    case 'H':setTool(Tool::Hand);break;
    case 'U':setTool(Tool::Shapes);break;
    case VK_OEM_4:diameter()=max(1.f,diameter()-max(1.f,float(ir(diameter()*.1f))));break;
    case VK_OEM_6:diameter()=min(200.f,diameter()+max(1.f,float(ir(diameter()*.1f))));break;
    case '0':center();break;
    case VK_F1:action({Cmd::Help});break;
    }
    repaint();
}
void App::tick() {
    auto now=GetTickCount64();
    if (!tooltip && mode==Idle && panel==Panel::None && hot.id!=Cmd::None && hot.id!=Cmd::Block &&
        now-hoverSince>460 && !penDown && contacts.empty()) {tooltip=true;repaint();}
    if(noticeUntil && now>noticeUntil){noticeUntil=0;repaint();}
    if(mode!=Idle || dialog)return;
    if(!testing)pollUpdates();
    if(recovery.path.empty() || !IsWindow(hwnd))return;
    if (recovery.status==-1) {
        recovery.status=0;
        toast(L"Recovery copy failed. Please save your drawing.");
    }
    if (modified() && now-lastEdit>1800) recovery.start(doc);
    if (!modified() && recovery.revision)recovery.clear();
}


void App::checkUpdate() {
    if (updater.busy()) {
        updater.manual=true;
        toast(updater.downloading?L"Downloading update…":L"Checking for updates…");
    } else if(updater.available) {
        updater.start(true,true);toast(L"Downloading update…");
    } else {
        updater.start(true);toast(L"Checking for updates…");
    }
}
void App::pollUpdates() {
    using updates::Result;
    if(!updater.busy() && GetTickCount64()>=updater.due)updater.start(false);
    auto state=updater.poll();
    if(state==Result::Waiting)return;
    repaint();
    if(state==Result::Available) {
        if(updater.manual)toast(L"Update available. Tap Update to download.");
    } else if(state==Result::Ready) {
        auto data=std::move(updater.data);
        dialog=true;
        wstring message=L"Install Drawdrey build "+to_wstring(updater.release.build)+L" and restart?";
        if(modified())message+=L"\n\nSave your drawing to continue. Cancelling keeps this window open.";
        int answer=MessageBoxW(hwnd,message.c_str(),L"Drawdrey update",MB_OKCANCEL|MB_ICONQUESTION);
        dialog=false;
        if(answer!=IDOK || (modified() && !save()))return;
        try {
            auto exe=updates::executable();
            auto backup=updates::install(exe,updater.release,data);
            recovery.clear();
            if(singleton){CloseHandle(singleton);singleton=nullptr;}
            if(!updates::launch(exe,path)) {
                if(!MoveFileExW(backup.c_str(),exe.c_str(),MOVEFILE_REPLACE_EXISTING))
                    toast(L"Restart manually. The previous version is in the .bak file.");
                else toast(L"Restart failed. Your previous version was restored.");
                singleton=CreateMutexW(nullptr,FALSE,L"Local\\DrawdreyRecoveryWriter1");
                return;
            }
            DestroyWindow(hwnd);
        } catch(...) {
            MessageBoxW(hwnd,L"Drawdrey couldn't install the update. Close other copies and check that the app folder is writable. Your drawing is still open.",
                        L"Drawdrey update",MB_ICONWARNING);
        }
    } else if(updater.manual) {
        if(state==Result::Current)toast(L"You're using the latest build");
        else {
            const wchar_t* message=state==Result::Invalid?
                L"The release signature or file could not be verified. Nothing was installed.":
                state==Result::NoCli?L"Install GitHub CLI and sign in with access to CostaYannakis/Drawdrey to get private updates.":
                L"Could not reach the private release. Check the connection and GitHub CLI access to CostaYannakis/Drawdrey.";
            dialog=true;MessageBoxW(hwnd,message,L"Drawdrey update",MB_ICONWARNING);dialog=false;
        }
    }
}
