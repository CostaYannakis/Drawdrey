#pragma once
inline float uiScale(int widthPx,int heightPx,float natural) {
    return min({natural,widthPx/990.f,heightPx/550.f});
}
void App::drawWindow() {
    RECT r;GetClientRect(hwnd,&r);
    int w=r.right,h=r.bottom;
    if(w<=0 || h<=0)return;
    dpi=uiScale(w,h,GetDpiForWindow(hwnd)/96.f);
    W=w/dpi;H=h/dpi;
    if (!window) {
        auto props=RenderTargetProperties();
        hr(factory->CreateHwndRenderTarget(props,HwndRenderTargetProperties(hwnd,SizeU(w,h),
            D2D1_PRESENT_OPTIONS_IMMEDIATELY),&window));
        attach(window.Get());
    }
    rt->SetDpi(96*dpi,96*dpi);
    lastFrame=GetTickCount64();
    rt->BeginDraw();
    scene();
    auto result=rt->EndDraw();
    if (result==D2DERR_RECREATE_TARGET) { discardGraphics();repaint(); }
    else hr(result);
}
inline float pressureFactor(const POINTER_PEN_INFO& info) {
    if(!(info.penMask&PEN_MASK_PRESSURE))return 1;
    return .14f+.86f*std::sqrt(clamp(info.pressure/1024.f,0.f,1.f));
}
inline P penTilt(const POINTER_PEN_INFO& info,float rotation) {
    float x=(info.penMask&PEN_MASK_TILT_X)?info.tiltX/60.f:0;
    float y=(info.penMask&PEN_MASK_TILT_Y)?info.tiltY/60.f:0;
    float norm=max(1.f,std::hypot(x,y)),c=std::cos(rotation),s=std::sin(rotation);
    return {(x*c+y*s)/norm,(y*c-x*s)/norm};
}
inline bool fromPointer() {
    return (GetMessageExtraInfo() & 0xffffff00)==0xff515700;
}
LRESULT App::message(UINT msg,WPARAM w,LPARAM l) {
    auto client=[&](POINT p) { ScreenToClient(hwnd,&p);return P{p.x/dpi,p.y/dpi}; };
    const float x=GET_X_LPARAM(l)/dpi,y=GET_Y_LPARAM(l)/dpi;
    switch(msg) {
    case WM_GETMINMAXINFO:{
        auto* info=reinterpret_cast<MINMAXINFO*>(l);
        info->ptMinTrackSize={750,530};return 0;}
    case WM_DPICHANGED:{
        auto q=reinterpret_cast<RECT*>(l);
        SetWindowPos(hwnd,nullptr,q->left,q->top,q->right-q->left,q->bottom-q->top,SWP_NOZORDER|SWP_NOACTIVATE);
        return 0;}
    case WM_SIZE:
        if (window && w!=SIZE_MINIMIZED) {
            if (FAILED(window->Resize(SizeU(LOWORD(l),HIWORD(l)))))discardGraphics();
        }
        repaint();return 0;
    case WM_PAINT:{
        PAINTSTRUCT ps;BeginPaint(hwnd,&ps);
        try { drawWindow(); }
        catch (...) { EndPaint(hwnd,&ps); throw; }
        EndPaint(hwnd,&ps);return 0;}
    case WM_ERASEBKGND:return 1;
    case WM_CTLCOLOREDIT:
        if(ref.edit && HWND(l)==ref.edit) {
            HDC dc=HDC(w);
            SetTextColor(dc,RGB(240,241,243));SetBkColor(dc,RGB(26,27,30));
            SetDCBrushColor(dc,RGB(26,27,30));return LRESULT(GetStockObject(DC_BRUSH));
        }
        break;
    case WM_COMMAND:
        if(ref.edit && HWND(l)==ref.edit && HIWORD(w)==EN_KILLFOCUS) {
            wchar_t buffer[129]{};GetWindowTextW(ref.edit,buffer,_countof(buffer));
            ref.term=buffer;ShowWindow(ref.edit,SW_HIDE);repaint();
        }
        return 0;
    case WM_APP+1:
        if(!web && ref.open && ref.browsing && mode==Idle && !dialog)action({Cmd::RefSearch});
        return 0;
    case WM_SETCURSOR:
        if(LOWORD(l)==HTCLIENT) {
            auto cursor=IDC_ARROW;
            if(mode==SizeReference || hot.id==Cmd::RefResize)cursor=IDC_SIZEWE;
            else if(hot.id==Cmd::RefEdit)cursor=IDC_IBEAM;
            else if(mode==PanReference || hot.id==Cmd::RefPan || mode==Panning || mode==Moving || (area.ready() && hoverCanvas) || (hoverCanvas && (tool==Tool::Hand || space)))cursor=IDC_SIZEALL;
            else if(hoverCanvas || mode==Stroke || mode==Shaping || mode==Selecting)cursor=IDC_CROSS;
            else if(hot.id!=Cmd::None && hot.id!=Cmd::Block)cursor=IDC_HAND;
            SetCursor(LoadCursorW(nullptr,cursor));return TRUE;
        } break;
    case WM_TIMER:tick();return 0;
    case WM_KEYDOWN:
        if(!(l&(1u<<30)) || w==VK_OEM_4 || w==VK_OEM_6 || (GetKeyState(VK_CONTROL)<0 && (w=='Z'||w=='Y')))key(w);
        return 0;
    case WM_KEYUP:if (w==VK_SPACE)space=false;return 0;
    case WM_KILLFOCUS:
        space=false;penNear=false;contacts.clear();
        if(mode!=Idle)up(pointerX,pointerY,mode==Click || mode==Dropping || mode==Filling);
        return 0;
    case WM_MOUSEWHEEL:{
        if (mode!=Idle || dialog || web)return 0;
        auto p=client({GET_X_LPARAM(l),GET_Y_LPARAM(l)});
        int delta=GET_WHEEL_DELTA_WPARAM(w);
        if(panel==Panel::Layers && inside(layerCard,p.x,p.y)) { first+=delta>0?-1:1;layout();repaint(); }
        else if(panel==Panel::None && inDock(p.x,p.y)) {
            if(inside(ref.frame,p.x,p.y)) {ref.magnify(std::pow(1.16f,delta/120.f),p.x,p.y);repaint();}
        } else if(panel==Panel::None) view(zoom*std::pow(1.16f,delta/120.f),p.x,p.y);
        return 0;}
    case WM_LBUTTONDOWN:case WM_MBUTTONDOWN:case WM_RBUTTONDOWN:
        if(!fromPointer() && pointer<0 && contacts.empty() && mode==Idle) {
            int button=msg==WM_LBUTTONDOWN?1:msg==WM_MBUTTONDOWN?2:3;
            down(x,y,1,false,button);
            if(mode!=Idle) {mouseButton=button;SetCapture(hwnd);}
        }
        return 0;
    case WM_MOUSEMOVE:
        if(!fromPointer() && pointer<0 && contacts.empty()) {
            if (!tracking) {
                TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,hwnd,0};TrackMouseEvent(&t);tracking=true;
            }
            move(x,y,1);
        }
        return 0;
    case WM_MOUSELEAVE:tracking=false;hoverCanvas=false;hot={};repaint();return 0;
    case WM_LBUTTONUP:case WM_MBUTTONUP:case WM_RBUTTONUP:
        if(!fromPointer() && mouseButton==(msg==WM_LBUTTONUP?1:msg==WM_MBUTTONUP?2:3)) {
            up(x,y); if(GetCapture()==hwnd)ReleaseCapture();
        }
        return 0;
    case WM_CAPTURECHANGED:if(mouseButton)up(pointerX,pointerY,mode==Click || mode==Dropping || mode==Filling);return 0;
    case 0x02CC: // WM_TABLET_QUERYSYSTEMGESTURESTATUS: turn off press-and-hold and flicks.
        return 0x00000001|0x00000008|0x00000010|0x00010000;
    case WM_POINTERLEAVE:{
        U id=GET_POINTERID_WPARAM(w);
        POINTER_INPUT_TYPE kind{};
        if(GetPointerType(id,&kind) && kind==PT_PEN) {
            penNear=false;hoverCanvas=false;hot={};repaint();
        }
        return 0;}
    case WM_POINTERCAPTURECHANGED:{
        U id=GET_POINTERID_WPARAM(w);
        if(contacts.count(id))touch(msg,id,pointerX,pointerY);
        else if (pointer==int(id)) up(pointerX,pointerY,mode==Click || mode==Dropping || mode==Filling);
        return 0;}
    case WM_POINTERENTER:case WM_POINTERDOWN:case WM_POINTERUPDATE:case WM_POINTERUP:{
        U id=GET_POINTERID_WPARAM(w);
        POINTER_INFO info{};
        if(!GetPointerInfo(id,&info))break;
        auto p=client(info.ptPixelLocation);
        if(info.pointerType==PT_TOUCH) {
            if(msg!=WM_POINTERENTER) touch(msg,id,p.x,p.y);
            return 0;
        }
        if(info.pointerType!=PT_PEN)break;
        POINTER_PEN_INFO tip{};
        if (!GetPointerPenInfo(id,&tip))break;
        penTime=GetTickCount64();
        penNear=(info.pointerFlags&POINTER_FLAG_INRANGE)!=0;
        if(!contacts.empty()) {
            contacts.clear();up(pointerX,pointerY,true);
        }
        if(msg==WM_POINTERDOWN && mode==Idle) {
            bool eraser=(tip.penFlags&(PEN_FLAG_ERASER|PEN_FLAG_INVERTED))!=0;
            pointer=int(id);penDown=true;down(p.x,p.y,pressureFactor(tip),eraser,1,penTilt(tip,rotation));
        } else if(msg==WM_POINTERUPDATE && (pointer==int(id) || mode==Idle)) {
            UINT32 n=min(info.historyCount,64u);
            POINTER_PEN_INFO trail[64];
            if(mode==Stroke && n>1 && GetPointerPenInfoHistory(id,&n,trail)) {
                for(int i=int(min(n,64u))-1;i>=0;--i) {
                    auto q=client(trail[i].pointerInfo.ptPixelLocation);
                    move(q.x,q.y,pressureFactor(trail[i]),penTilt(trail[i],rotation));
                }
            } else move(p.x,p.y,pressureFactor(tip),penTilt(tip,rotation));
            // A busy pen queue can otherwise postpone WM_PAINT until the pen stops.
            if((mode==Stroke || mode==Shaping || mode==Snapped) && GetTickCount64()-lastFrame>=8)UpdateWindow(hwnd);
            if((mode==Selecting || mode==Moving) && GetTickCount64()-lastFrame>=16)UpdateWindow(hwnd);
        } else if(msg==WM_POINTERUP && pointer==int(id))
            up(p.x,p.y,(info.pointerFlags&POINTER_FLAG_CANCELED)!=0);
        return 0;}
    case WM_DROPFILES:{
        HDROP drop=reinterpret_cast<HDROP>(w);wchar_t file[32768]={};
        POINT pos{};bool toRef=DragQueryPoint(drop,&pos) && inDock(pos.x/dpi,pos.y/dpi);
        DragQueryFileW(drop,0,file,_countof(file));DragFinish(drop);
        if(*file && !web && mode==Idle && !dialog && !area.open) {
            if(toRef)loadReference(file);else open(file);
        }
        return 0;}
    case WM_CLOSE:
        if(dialog)return 0;
        if(area.open) {toast(L"Choose Done or Cancel before closing");return 0;}
        if(mode!=Idle)up(pointerX,pointerY,mode==Click || mode==Dropping || mode==Filling);
        if(confirm()) {recovery.clear();DestroyWindow(hwnd);}
        return 0;
    case WM_ENDSESSION:
        if(w && modified()){ recovery.wait(); recovery.start(doc); recovery.wait(); }
        return 0;
    case WM_DESTROY:web.reset();KillTimer(hwnd,1);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(hwnd,msg,w,l);
}
inline LRESULT CALLBACK dispatch(HWND handle,UINT msg,WPARAM w,LPARAM l) {
    App* app=reinterpret_cast<App*>(GetWindowLongPtrW(handle,GWLP_USERDATA));
    if(msg==WM_NCCREATE) {
        app=static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
        app->hwnd=handle;SetWindowLongPtrW(handle,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(app));
    }
    if(!app)return DefWindowProcW(handle,msg,w,l);
    try {return app->message(msg,w,l);}
    catch(...) {
        if(msg==WM_PAINT) {
            app->discardGraphics();
            HDC dc=GetDC(handle);
            RECT r{};GetClientRect(handle,&r);
            FillRect(dc,&r,GetSysColorBrush(COLOR_WINDOW));
            DrawTextW(dc,L"Display unavailable. Resize to retry or use Ctrl+S to save.",-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            ReleaseDC(handle,dc);
        } else {
            app->mode=App::Idle; app->pointer=-1; app->mouseButton=0;
            app->toast(L"Couldn't finish. Save your work and try again.");
        }
        return 0;
    }
}
inline int run(App& app,HINSTANCE instance,int show,const wstring& file) {
    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc=dispatch;wc.hInstance=instance;
    wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(1));wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    wc.lpszClassName=L"DrawdreyStudioWindow";
    files::check(RegisterClassExW(&wc)!=0);
    HANDLE installLock=app.installedCopy?CreateMutexW(nullptr,FALSE,L"Local\\DrawdreyInstalledApp"):nullptr;
    app.replace(Picture::blank(1,1));
    RECT desktop{};SystemParametersInfoW(SPI_GETWORKAREA,0,&desktop,0);
    int width=int((desktop.right-desktop.left)*.9f),height=int((desktop.bottom-desktop.top)*.9f);
    auto handle=CreateWindowExW(0,wc.lpszClassName,L"Untitled  —  Drawdrey",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
        (desktop.right+desktop.left-width)/2,(desktop.bottom+desktop.top-height)/2,width,height,
        nullptr,nullptr,instance,&app);
    files::check(handle!=nullptr);
    BOOL dark=TRUE;DwmSetWindowAttribute(handle,20,&dark,sizeof(dark));
    COLORREF titleColor=RGB(26,27,30);
    DwmSetWindowAttribute(handle,35,&titleColor,sizeof(titleColor));
    DragAcceptFiles(handle,TRUE);
    ShowWindow(handle,show==SW_SHOWNORMAL || show==SW_SHOWDEFAULT?SW_SHOWMAXIMIZED:show);
    RECT area{};GetClientRect(handle,&area);
    if(area.right>0 && area.bottom>0) {
        app.dpi=uiScale(area.right,area.bottom,GetDpiForWindow(handle)/96.f);
        app.W=area.right/app.dpi;app.H=area.bottom/app.dpi;
    }
    app.preferences(false,files::dataPath(L"Preferences.bin"));
    app.newPage();
    UpdateWindow(handle);
    app.singleton=CreateMutexW(nullptr,FALSE,L"Local\\DrawdreyRecoveryWriter1");
    bool primary=app.singleton && GetLastError()!=ERROR_ALREADY_EXISTS;
    if (primary) {
        app.recovery.path=files::dataPath(L"Recovery.drawdrey");
        if(files::exists(app.recovery.path)) {
            int answer=MessageBoxW(handle,L"Drawdrey found a drawing from an interrupted session. Restore it now?",
                L"Recover drawing",MB_YESNO|MB_ICONQUESTION);
            if(answer==IDYES) {
                try {app.replace(files::load(app.recovery.path),L"",L"Recovered drawing",true);}
                catch(...) {
                    MessageBoxW(handle,L"The recovery file couldn't be read. Your saved projects are unchanged.",
                                L"Drawdrey",MB_ICONWARNING);
                    app.recovery.path.clear();
                }
            } else app.recovery.clear();
        }
    } else app.toast(L"Save regularly. Recovery is active in the first window.");
    if(file==L"--about")app.action({Cmd::About});
    else if(!file.empty())app.open(file);
    app.updater.due=GetTickCount64()+2500;
    SetTimer(handle,1,160,nullptr);
    MSG m{};
    while(GetMessageW(&m,nullptr,0,0)>0) {
        if(app.ref.edit && m.hwnd==app.ref.edit && m.message==WM_KEYDOWN &&
           (m.wParam==VK_RETURN || m.wParam==VK_ESCAPE || m.wParam==VK_TAB)) {
            SetFocus(handle);
            if(m.wParam==VK_RETURN)SendMessageW(handle,WM_APP+1,0,0);
            continue;
        }
        TranslateMessage(&m);DispatchMessageW(&m);
    }
    app.recovery.wait();
    if(app.singleton)CloseHandle(app.singleton);
    if(installLock)CloseHandle(installLock);
    return int(m.wParam);
}
