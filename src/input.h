#pragma once
bool App::save(bool saveAs,bool exporting,int exportScale) {
    dialog=true;
    wstring file=exporting||saveAs?L"":path;
    if (file.empty()) file=files::choose(hwnd,exporting?files::Export:files::Save,exportScale==8?name+L" 8x":name);
    dialog=false;
    if (file.empty()) return false;
    try {
        if (exporting) {
            doc.composite(); files::png(file,doc.w,doc.h,doc.merged.data(),exportScale);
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
void App::preferences(bool write,const wstring& file) {
    if(file.empty())return;
    try {
        constexpr U version=2;
        if(write) {
            files::replace(file,[&](files::File& f){
                f.put(version);
                f.put(U(rightSide)|(U(holdGestures)<<1)|(U(touchDraw)<<2)|(U(pressure)<<3)|(U(stabilisation>0)<<4)|(U(response==2?0:response)<<5));
                f.put(stabilisation);
            });
        } else if(files::exists(file)) {
            files::File f;
            f.h=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
            U format=f.get();
            if(format!=1 && format!=version)return;
            U flags=f.get();
            U amount=format==1?((flags&16)?45u:0u):f.get();
            if(flags>127 || amount>100)return;
            response=(flags>>5)?int(flags>>5):2;
            rightSide=(flags&1)!=0;holdGestures=(flags&2)!=0;touchDraw=(flags&4)!=0;
            pressure=(flags&8)!=0;stabilisation=int(amount);
        }
    } catch(...) {
        if(write)toast(L"Preferences apply to this window only");
    }
}
void App::action(Hit h) {
    auto before=doc.state;
    auto was=panel;
    panel=Panel::None;
    int i=h.value;

    if(h.id>=Cmd::Reference) {
        refAction(h.id,i);hot={};tooltip=false;hoverCanvas=false;repaint();return;
    }
    if(area.open || h.id==Cmd::Select) {selectAction(h.id,i);return;}
    switch(h.id) {
    case Cmd::File:if(was!=Panel::File)panel=Panel::File;break;
    case Cmd::New:panel=Panel::New;break;
    case Cmd::NewSize:
        if (confirm()) { newPage(i);recovery.clear(); }
        break;
    case Cmd::Open:open();break;
    case Cmd::Insert:insertImage();break;
    case Cmd::Save:save();break;
    case Cmd::SaveAs:save(true);break;
    case Cmd::Export:save(false,true,i==8?8:1);break;
    case Cmd::Help:panel=Panel::Help;break;
    case Cmd::About:panel=Panel::About;break;
    case Cmd::Project:case Cmd::GetInstaller:{
        panel=was;
        auto url=h.id==Cmd::Project?L"https://github.com/CostaYannakis/Drawdrey":
            L"https://github.com/CostaYannakis/Drawdrey/releases/latest/download/Drawdrey-Setup.exe";
        if(reinterpret_cast<INT_PTR>(ShellExecuteW(hwnd,L"open",url,nullptr,nullptr,SW_SHOWNORMAL))<=32)
            toast(L"Could not open the browser");
        break;}
    case Cmd::Guides:panel=Panel::Guides;break;
    case Cmd::Grid:grid=!grid;panel=was;break;
    case Cmd::PixelGrid:pixelGrid=!pixelGrid;panel=was;break;
    case Cmd::Clip:
        if(doc.active || doc.current().clipped)
            doc.properties(doc.active,doc.current().visible,doc.current().opacity,false,true);
        panel=was;break;
    case Cmd::BlendList:panel=Panel::BlendList;break;
    case Cmd::BlendMode:doc.properties(doc.active,doc.current().visible,doc.current().opacity,false,false,Blend(i));panel=Panel::Layer;break;
    case Cmd::Update:checkUpdate();break;
    case Cmd::Focus:{
        float old=fit;
        focus=!focus;layout();
        if(zoom!=1 || panX || panY) {panX*=fit/old;panY*=fit/old;layout();}
        break;}
    case Cmd::Undo:doc.undo();break;
    case Cmd::Redo:doc.undo(false);break;
    case Cmd::Tool:
        if(usesTip() && int(tool)==i && was!=Panel::Brushes) panel=Panel::Brushes;
        if(tool==Tool::Shapes && i==int(tool) && was!=Panel::Shapes) panel=Panel::Shapes;
        setTool(Tool(i));break;
    case Cmd::Shapes:panel=Panel::Shapes;break;
    case Cmd::Brushes:panel=Panel::Brushes;break;
    case Cmd::Collection:
        if(collection(groupIndex)!=i)
            groupIndex=collection(groupOf(tip()))==i?groupOf(tip()):collectionStart[i];
        panel=Panel::Brushes;break;
    case Cmd::BrushGroup:groupIndex=i;panel=Panel::Brushes;break;
    case Cmd::Texture:texture()=Grain(i);panel=Panel::Brushes;break;
    case Cmd::Shape:setTool(Tool::Shapes);shape=i;break;
    case Cmd::Brush:
        tip()=i;
        if(i>=pixelStart && tool!=Tool::Brush)diameter()=brushInfo[i].diameter;
        break;
    case Cmd::Color:if(was!=Panel::Color)panel=Panel::Color;break;
    case Cmd::Settings:if(was!=Panel::Settings)panel=Panel::Settings;break;
    case Cmd::Layers:if(was!=Panel::Layers) {reveal();panel=Panel::Layers;}break;
    case Cmd::Zoom:if(was!=Panel::Zoom)panel=Panel::Zoom;break;
    case Cmd::Swatch:setColor(palette[i]);remember(chosen);colorMode();break;
    case Cmd::Recent:if(i<int(recent.size())) {setColor(recent[i]);remember(chosen);colorMode();}break;
    case Cmd::SwapSide:rightSide=!rightSide;panel=was;break;
    case Cmd::Hold:holdGestures=!holdGestures;panel=was;break;
    case Cmd::AlphaLock:doc.properties(doc.active,doc.current().visible,doc.current().opacity,true);panel=was;break;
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
    case Cmd::Response:pressure=i!=0;if(pressure)response=i;panel=was;break;
    case Cmd::Mirror:mirror=i;panel=was;break;
    case Cmd::Touch:touchDraw=!touchDraw;panel=was;break;
    case Cmd::ZoomIn:view(zoom*1.25f,mx(work),my(work));panel=was;break;
    case Cmd::ZoomOut:view(zoom*.8f,mx(work),my(work));panel=was;break;
    case Cmd::Fit:center();break;
    case Cmd::Actual:view(1/(fit*dpi),mx(work),my(work));break;
    default:break;
    }
    if(!testing && (h.id==Cmd::SwapSide || h.id==Cmd::Hold || h.id==Cmd::Touch || h.id==Cmd::Pressure || h.id==Cmd::Response))
        preferences(true,files::dataPath(L"Preferences.bin"));
    if(panel==Panel::Brushes && was!=Panel::Brushes)groupIndex=groupOf(tip());
    if(was==Panel::BlendList && h.id==Cmd::Close)panel=Panel::Layer;
    if(was==Panel::Layer && (h.id==Cmd::Up || h.id==Cmd::Down || h.id==Cmd::Duplicate ||
       h.id==Cmd::Merge || h.id==Cmd::Close || h.id==Cmd::Delete)) panel=Panel::Layers;
    if(before!=doc.state) { if(h.id!=Cmd::Visibility && h.id!=Cmd::Paper)reveal(); changed(); }
    hot={};tooltip=false;hoverCanvas=false;repaint();
}
void App::adjust(float x,float y) {
    R r=drag.box;
    float t=clamp((x-r.left-10)/(width(r)-20),0.f,1.f);
    if(drag.id==Cmd::SideSize || drag.id==Cmd::SideOpacity)
        t=clamp((r.bottom-y-12)/(height(r)-24),0.f,1.f);
    switch(drag.id) {
    case Cmd::SideSize:case Cmd::Size:diameter()=1.f+ir(199*t*t);break;
    case Cmd::Stabilise:stabilisation=ir(100*t);break;
    case Cmd::SideOpacity:case Cmd::Opacity:strength()=max(1,ir(100*t));break;
    case Cmd::LayerOpacity:doc.current().opacity=ir(255*t);doc.dirty=doc.all();break;
    case Cmd::SV:{
        float r0=width(svBox)/2;
        auto sv=discSV((x-mx(svBox))/r0,(y-my(svBox))/r0);
        saturation=sv.x;value=sv.y;
        chosen=hsv(hue,saturation,value);colorMode();break;}
    case Cmd::Hue:
        hue=discAngle(x-mx(hueBox),y-my(hueBox));
        chosen=hsv(hue,saturation,value);colorMode();break;
    default:break;
    }
    repaint();
}
// When the pen lifts the final distance is known. Redraw the saved path
// into the same edit so short flicks and mouse strokes can taper at both ends.
void App::finishTaper() {
    float length=0;
    auto distance=[](Point a,Point b){return std::hypot(b.x-a.x,b.y-a.y);};
    for(size_t i=1;i<taperPath.size();++i)length+=distance(taperPath[i-1],taperPath[i]);
    if(length<max(4.f,activeStyle.size*.45f))return;
    float span=min(length*.40f,max(7.f,activeStyle.size*1.55f));
    auto tapered=[&](Point p,float d) {
        float t=media::sat(min(d,length-d)/span);
        p.p*=.025f+.975f*std::sqrt(t*(2-t));
        return p;
    };
    doc.previewReset();
    float travelled=0;
    Point prev=tapered(taperPath.front(),0);
    for(size_t i=1;i<taperPath.size();++i) {
        Point a=taperPath[i-1],b=taperPath[i];
        float step=distance(a,b);
        if(step<=0)continue;
        float next=travelled+step;
        // Split sparse tablet samples at fixed points along the two ramps.
        auto drawTo=[&](float d) {
            Point q=tapered(a.mix(b,media::sat((d-travelled)/step)),d);
            segment(prev,q);prev=q;
        };
        if(travelled<span || next>length-span) {
            for(int j=1;j<=8;++j) {
                float d=span*j/8;
                if(d>travelled && d<next)drawTo(d);
            }
            for(int j=8;j>0;--j) {
                float d=length-span*j/8;
                if(d>travelled && d<next)drawTo(d);
            }
        }
        drawTo(next);travelled=next;
    }
}
void App::inkTo(Point p,bool finish) {
    stabiliser.push(p,finish,[&](Point next) {
        if(tapering) {
            if(taperPath.size()<8192)taperPath.push_back(next);
            else tapering=false;
        }
        segment(last,next);last=next;
    });
}
void App::segment(Point p,Point q) {
    int lane=0;
    auto stroke=[&]() {
        if(tool==Tool::Smudge && !activeStyle.erase)doc.smudge(p,q,activeStyle,lane++);
        else doc.segment(p,q,activeStyle,lane++);
    };
    stroke();
    if(mirror==1 || mirror==3) {p.x=doc.w-p.x;q.x=doc.w-q.x;p.tx=-p.tx;q.tx=-q.tx;stroke();}
    if(mirror==2 || mirror==3) {p.y=doc.h-p.y;q.y=doc.h-q.y;p.ty=-p.ty;q.ty=-q.ty;stroke();}
    if(mirror==3) {p.x=doc.w-p.x;q.x=doc.w-q.x;p.tx=-p.tx;q.tx=-q.tx;stroke();}
    if(mirror==4) {
        Point a=p,b=q;
        for(int i=1;i<8;++i) {
            float c=std::cos(i*pi/4),s=std::sin(i*pi/4);
            auto turn=[&](Point v)->Point {
                float x=v.x-doc.w*.5f,y=v.y-doc.h*.5f;
                return {doc.w*.5f+c*x-s*y,doc.h*.5f+s*x+c*y,v.p,c*v.tx-s*v.ty,s*v.tx+c*v.ty};
            };
            p=turn(a);q=turn(b);stroke();
        }
    }
}
void App::pick(float x,float y) {
    if(inDock(x,y))return;
    auto p=local(x,y);
    if(p.x<0||p.x>=doc.w||p.y<0||p.y>=doc.h)return;
    doc.composite();
    setColor(over(doc.merged[int(p.y)*doc.w+int(p.x)],0xffffffff)&0xffffff);
    repaint();
}
void App::down(float x,float y,float pressureValue,bool eraser,int button,P tilt) {
    if (mode!=Idle || dialog) return;
    if(ref.edit && GetFocus()==ref.edit)SetFocus(hwnd);
    pointerX=x;pointerY=y;
    noticeUntil=0;tooltip=false;
    drag=target(x,y);hot=drag;
    if(web && drag.id!=Cmd::RefBack && drag.id!=Cmd::RefWeb && drag.id!=Cmd::RefPaste)return;
    if (panel!=Panel::None && !inside(menu,x,y)) {
        bool modal=panel==Panel::New || panel==Panel::Help || panel==Panel::About;
        if(modal || y>=toolbarHeight || focus) {
            bool resume=!modal && panel!=Panel::File && panel!=Panel::Layer && (button==1 || button==3);
            panel=Panel::None;hot={};repaint();
            if(!resume)return;
        }
    }
    if(drag.id==Cmd::RefPan || drag.id==Cmd::RefResize) {
        start={x,y};originX=ref.dx;originY=ref.dy;
        mode=drag.id==Cmd::RefPan?PanReference:SizeReference;
        hoverCanvas=false;return;
    }
    if (drag.id!=Cmd::None) {
        if(drag.id==Cmd::SV || drag.id==Cmd::Hue) {
            float r=std::hypot(x-mx(hueBox),y-my(hueBox));
            if(r>width(hueBox)/2+3)return;
            drag.id=r<=width(svBox)/2+4?Cmd::SV:Cmd::Hue;
        }
        if(drag.id==Cmd::SideSize || drag.id==Cmd::SideOpacity || drag.id==Cmd::Size || drag.id==Cmd::Opacity || drag.id==Cmd::LayerOpacity ||
           drag.id==Cmd::SV || drag.id==Cmd::Hue || drag.id==Cmd::Stabilise) {
            mode=Slider;layerStart=doc.current().opacity;oldStabilisation=stabilisation;adjust(x,y);
        } else if (drag.id!=Cmd::Block) mode=Click;
        repaint();return;
    }
    if(panel!=Panel::None) return;
    if(inDock(x,y))return;
    start={x,y,1};
    if (space || button==2 || (!area.open && tool==Tool::Hand && !eraser && button!=3)) {
        mode=Panning;originX=panX;originY=panY;return;
    }
    if(area.open) {selectDown(local(x,y));return;}
    if(!onPaper(x,y))return;
    if((tool==Tool::Pick && !eraser) || button==3) { mode=Picking;pickStart=chosen;pick(x,y);return; }
    if(!doc.current().visible || !doc.current().opacity) { toast(L"Show the selected layer to draw on it");return; }
    bool erase=eraser || tool==Tool::Erase;
    if(erase && doc.current().alphaLock) {toast(L"Turn off Alpha Lock to erase on this layer");return;}
    reverse=eraser;
    activeStyle={Brush(erase?eraseTip():tip()),chosen,erase?eraseSize():diameter(),
                 ir((erase?eraserOpacity:strength())*2.55f),erase,erase?eraserGrain:texture()};
    raw=local(x,y,force(pressureValue));
    raw.tx=tilt.x;raw.ty=tilt.y;
    anchor=start=last=raw;
    bool pixel=media::pixel(activeStyle.brush);
    stabiliser.reset(start,magnification(),pixel || tool==Tool::Smudge?0:stabilisation);
    if(!erase && tool==Tool::Fill) { mode=Filling;return; }
    tapering=tool==Tool::Brush && !erase && media::tapered(activeStyle.brush);
    taperPath.clear();
    if(tapering)taperPath.push_back(start);
    strokePath.clear();stillSince=GetTickCount64();
    if(tool==Tool::Brush && holdGestures && !erase && !mirror && !pixel)strokePath.push_back(start);
    doc.begin();
    if(!erase && tool==Tool::Shapes) mode=Shaping;
    else { mode=Stroke;segment(start,start); }
    repaint();
}
void App::move(float x,float y,float p,P tilt) {
    // Keep the last visible pen position when a zoomed drawing extends behind the panel.
    if((mode==Stroke || mode==Shaping || mode==Snapped) && inDock(x,y)) {
        stillSince=GetTickCount64();return;
    }
    pointerX=x;pointerY=y;
    if(mode==Click && drag.id==Cmd::Color && y>=toolbarHeight) {
        mode=Dropping;panel=Panel::None;hot={};
        // A fast release can arrive before the next paint removes the popup.
        if(hits.size()>baseHits)hits.resize(baseHits);
    }
    if(mode==Idle || mode==Click) {
        auto h=target(x,y);
        bool overCanvas=h.id==Cmd::None && onPaper(x,y) && panel==Panel::None;
        if (!hot.same(h.id,h.value)) {hoverSince=GetTickCount64();tooltip=false;repaint();}
        if (hoverCanvas || overCanvas) repaint();
        hot=h;hoverCanvas=overCanvas;
        return;
    }
    if(mode==Selecting || mode==Moving) {selectMove(local(x,y));return;}
    if(mode==PanReference) {
        ref.dx=originX+x-start.x;ref.dy=originY+y-start.y;
        ref.destination();
    } else if(mode==SizeReference) {
        ref.fraction=clamp((W-x+4)/W,278.f/W,.46f);toggleReference(true);
    } else if(mode==Panning) {
        panX=originX+x-start.x;panY=originY+y-start.y;layout();
    } else if (mode==Slider) adjust(x,y);
    else if (mode==Picking) pick(x,y);
    else if (mode==Snapped)drawSnap(local(x,y));
    else if (mode==Stroke || mode==Shaping) {
        Point q=local(x,y,force(p));
        q.tx=tilt.x;q.ty=tilt.y;
        q.x=clamp(q.x,-float(doc.w)*2,doc.w*3.f);q.y=clamp(q.y,-float(doc.h)*2,doc.h*3.f);
        raw=q;
        if(mode==Shaping) doc.shape(start,q,activeStyle,Shape(shape));
        else {
            if(!strokePath.empty() && std::hypot(q.x-anchor.x,q.y-anchor.y)*magnification()>=2.5f) {
                anchor=q;stillSince=GetTickCount64();
                if(strokePath.size()<8192)strokePath.push_back(q);
                else strokePath.clear();
            }
            float dx=q.x-last.x,dy=q.y-last.y;
            float dist=std::sqrt(dx*dx+dy*dy)*magnification();
            if(tool==Tool::Smudge && !activeStyle.erase && !media::pixel(activeStyle.brush) &&
                dist<magnification()*max(1.f,activeStyle.size*.08f*q.p))return;
            inkTo(q,false);
        }
    }
    repaint();
}
void App::up(float x,float y,bool cancel) {
    auto old=mode;mode=Idle;pointer=-1;mouseButton=0;penDown=false;reverse=false;
    if(old==Selecting || old==Moving) {selectUp(local(x,y),cancel);return;}
    if(old==Click && !cancel && target(x,y).same(drag.id,drag.value)) { action(drag);return; }
    if((old==Dropping || old==Filling) && !cancel)drop(x,y);
    if(old==Stroke || old==Shaping || old==Snapped) {
        if(inDock(x,y)){x=pointerX;y=pointerY;}
        auto before=doc.state;
        if(cancel)doc.previewReset();
        else if (old==Stroke) {
            Point end=local(x,y,raw.p);
            end.tx=raw.tx;end.ty=raw.ty;
            inkTo(end,true);
            if(tapering)finishTaper();
        } else if(old==Snapped)drawSnap(local(x,y));
        else doc.shape(start,local(x,y),activeStyle,Shape(shape));
        doc.commit();
        if(doc.state!=before && !activeStyle.erase && tool!=Tool::Smudge)remember(activeStyle.color);
        changed();
    } else if(old==Slider && drag.id==Cmd::Stabilise) {
        if(cancel)stabilisation=oldStabilisation;
        else if(!testing)preferences(true,files::dataPath(L"Preferences.bin"));
    } else if(old==Slider && (drag.id==Cmd::Hue || drag.id==Cmd::SV)) {
        if(!cancel)remember(chosen);
    } else if(old==Slider && drag.id==Cmd::LayerOpacity) {
        auto& layer=doc.current();
        int val=layer.opacity;layer.opacity=layerStart;
        if(!cancel)doc.properties(doc.active,layer.visible,val);
        doc.dirty=doc.all();changed();
    } else if(old==Picking) {
        if(cancel)setColor(pickStart);
        else {pick(x,y);remember(chosen);if(tool==Tool::Pick)setTool(previous);}
    }
    hoverCanvas=false;repaint();
}

void App::key(WPARAM code) {
    if(dialog)return;
    if(web) {
        if(code==VK_ESCAPE)exitImageSearch();
        else if(code=='V' && GetKeyState(VK_CONTROL)<0 && mode==Idle)action({Cmd::RefPaste});
        return;
    }
    if(code==VK_ESCAPE) {
        if(mode!=Idle) up(pointerX,pointerY,true);
        else if(area.open)action({Cmd::Cancel});
        else if(panel!=Panel::None) {panel=Panel::None;repaint();}
        else if(focus)action({Cmd::Focus});
        else setTool(Tool::Brush);
        repaint();return;
    }
    if(mode!=Idle)return;
    bool ctrl=GetKeyState(VK_CONTROL)<0,shift=GetKeyState(VK_SHIFT)<0;
    if(area.open) {
        if(code==VK_RETURN && area.ready())action({Cmd::Apply});
        else if(code==VK_DELETE && area.ready())action({Cmd::RemoveArea});
        else if(code==VK_SPACE)space=true;
        else if(code=='0')center();
        else if(ctrl && code=='Z')action({Cmd::Cancel});
        return;
    }
    if(ctrl) {
        switch(code) {
        case 'V':action({Cmd::RefPaste});break;
        case 'Z':action({shift?Cmd::Redo:Cmd::Undo});break;
        case 'Y':action({Cmd::Redo});break;
        case 'N':action({Cmd::New});break;
        case 'S':action({shift?Cmd::SaveAs:Cmd::Save});break;
        case 'E':action({Cmd::Export});break;
        case 'O':action({shift?Cmd::Insert:Cmd::Open});break;
        case '0':action({Cmd::Fit});break;
        }
        return;
    }
    if(code==VK_SPACE){space=true;return;}
    panel=Panel::None;
    switch(code) {
    case VK_TAB:action({Cmd::Focus});break;
    case 'V':action({Cmd::Select});break;
    case 'D':action({Cmd::Guides});break;
    case 'P':action({Cmd::PixelGrid});break;
    case 'R':action({Cmd::Reference});break;
    case 'B':setTool(Tool::Brush);break;
    case 'S':setTool(Tool::Smudge);break;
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
    if(web && mode==Idle && !dialog && (web->back || web->picked)) {
        auto image=web->picked;
        exitImageSearch();
        if(image) {
            ref.term=image->title;
            ref.pin(std::move(image));toggleReference(true);
        }
    }
    if(ref.poll() && ref.open && ref.browsing)repaint();
    if (!tooltip && mode==Idle && panel==Panel::None && hot.id!=Cmd::None && hot.id!=Cmd::Block &&
        now-hoverSince>460 && !penDown && contacts.empty()) {tooltip=true;repaint();}
    if(noticeUntil && now>noticeUntil){noticeUntil=0;repaint();}
    if(mode==Stroke && now-stillSince>=510) {stillSince=now;holdStroke();}
    if(mode!=Idle || dialog)return;
    if(!testing && !area.open)pollUpdates();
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
                L"Could not reach the Drawdrey release on GitHub. Check your connection and try again.";
            dialog=true;MessageBoxW(hwnd,message,L"Drawdrey update",MB_ICONWARNING);dialog=false;
        }
    }
}
