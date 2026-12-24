#pragma once
// Drawdrey keeps the reference in the view, outside the Document, so opening
// a new canvas, undoing, exporting and saving recovery files never touch it.
void App::toggleReference(bool show) {
    if(ref.edit && GetFocus()==ref.edit)SetFocus(hwnd);
    float old=fit;
    ref.open=show;
    if(show)focus=false;
    layout();
    if(old>0){panX*=fit/old;panY*=fit/old;layout();}
    repaint();
}
void App::loadReference(wstring file,bool paste) {
    if(!paste && file.empty()) {
        dialog=true;
        file=files::choose(hwnd,files::Reference,L"");
        dialog=false;
        if(file.empty())return;
    }
    try {
        auto image=paste?references::fromClipboard(hwnd):references::fromFile(file);
        if(web)exitImageSearch();
        ref.pin(std::move(image));toggleReference(true);
    } catch(...) {
        if(web){web->hint=L"Right-click a picture, choose Copy image, then paste";repaint();return;}
        toast(paste?L"Copy an image first, then choose Paste image":L"Could not open that reference photo");
    }
}

// A native edit control lets Windows handle selection, clipboard text,
// international input and the touch keyboard. It only covers the query field.
void App::positionEdit() {
    auto& e=ref;
    if(!e.edit)return;
    int size=max(10,ir(15*dpi));
    if(e.fontHeight!=size) {
        HFONT font=CreateFontW(-size,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        SendMessageW(e.edit,WM_SETFONT,WPARAM(font),TRUE);
        if(e.font)DeleteObject(e.font);
        e.font=font;e.fontHeight=size;
    }
    int x=ir((e.field.left+9)*dpi),y=ir((my(e.field)-10)*dpi);
    int w=ir((width(e.field)-18)*dpi),h=ir(22*dpi);
    RECT box{};GetWindowRect(e.edit,&box);
    POINT pt{box.left,box.top};ScreenToClient(hwnd,&pt);
    if(pt.x!=x || pt.y!=y || box.right-box.left!=w || box.bottom-box.top!=h)
        SetWindowPos(e.edit,nullptr,x,y,w,h,SWP_NOACTIVATE|SWP_NOZORDER);
}
void App::editReference() {
    if(!hwnd)return;
    if(!ref.edit) {
        ref.edit=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_TABSTOP|ES_AUTOHSCROLL,
            0,0,1,1,hwnd,HMENU(INT_PTR(101)),GetModuleHandleW(nullptr),nullptr);
        if(!ref.edit){toast(L"Could not open the search field");return;}
        SendMessageW(ref.edit,EM_SETLIMITTEXT,128,0);
    }
    positionEdit();
    SetWindowTextW(ref.edit,ref.term.c_str());
    ShowWindow(ref.edit,SW_SHOW);SetFocus(ref.edit);
    SendMessageW(ref.edit,EM_SETSEL,0,-1);
}
void App::refAction(Cmd id,int i) {
    auto launch=[&](const wstring& url) {
        if(reinterpret_cast<INT_PTR>(ShellExecuteW(hwnd,L"open",url.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)
            toast(L"Could not open the browser");
    };
    switch(id) {
    case Cmd::Reference:toggleReference(!ref.open || focus);break;
    case Cmd::RefEdit:editReference();break;
    case Cmd::RefFile:loadReference();break;
    case Cmd::RefPaste:loadReference(L"",true);break;
    case Cmd::RefBrowse:ref.browsing=!ref.browsing;break;
    case Cmd::RefClear:ref.clear();break;
    case Cmd::RefBack:exitImageSearch();break;
    case Cmd::RefSearch:case Cmd::RefWeb:case Cmd::RefWiki:{
        auto a=ref.term.find_first_not_of(L" \r\n\t"),b=ref.term.find_last_not_of(L" \r\n\t");
        if(a==wstring::npos){editReference();toast(L"Type a subject to search for");break;}
        ref.term=ref.term.substr(a,b-a+1);
        if(id==Cmd::RefWeb) {
            if(web)exitImageSearch();
            launch(references::googleImagesUrl(ref.term));
            toast(L"Copy an image in your browser, then paste it here");
        } else if(id==Cmd::RefWiki)ref.find();
        else {
            ref.search.stop=true;ref.queued.clear();ref.lastTerm.clear();ref.results.clear();
            web=std::make_shared<references::GoogleImages>();
            web->resize({0,ir(58*dpi),ir(W*dpi),ir(H*dpi)});
            web->start(hwnd,ref.term,hwnd?files::dataPath(L"ImageSearch"):L"");
        }
        break;}
    case Cmd::RefPin:
        if(i>=0 && i<int(ref.results.size()))ref.pin(ref.results[i]);
        break;
    case Cmd::RefSource:
        if(ref.photo && ref.photo->page)launch(L"https://en.wikipedia.org/?curid="+to_wstring(ref.photo->page));
        else if(ref.photo && ref.photo->google)launch(references::googleImagesUrl(ref.photo->title));
        break;
    case Cmd::RefFit:ref.resetView();break;
    case Cmd::RefZoom:ref.magnify(i>0?1.35f:1/1.35f,mx(ref.frame),my(ref.frame));break;
    default:break;
    }
}

void App::exitImageSearch() {
    web.reset();
    if(hwnd)SetFocus(hwnd);
    hot={};tooltip=false;hoverCanvas=false;repaint();
}
void App::drawImageSearch() {
    R all=rect(0,0,W,H);
    hit(Cmd::Block,all);fill(all,chrome);
    web->resize({0,ir(58*dpi),ir(W*dpi),ir(H*dpi)});
    auto actionButton=[&](Cmd id,R bounds,const wchar_t* label,bool primary=false) {
        hit(id,bounds);
        fill(bounds,primary?(hot.same(id)?accent:highlight):(hot.same(id)?border:hoverBG),6);
        text(label,bounds,14,primary?chrome:ink,600,Center);
    };
    actionButton(Cmd::RefBack,rect(12,10,156,38),L"‹   Back to drawing");
    text(L"Google Images",rect(188,0,136,58),16,ink,700);
    text(web->failed?L"Search unavailable":web->hint,rect(326,0,W-627,58),14,secondary,500);
    actionButton(Cmd::RefWeb,rect(W-292,10,154,38),L"Open in browser  ↗");
    actionButton(Cmd::RefPaste,rect(W-130,10,118,38),L"Paste image",true);
    if(!web->loaded || web->failed) {
        icon(Icon::Search,W/2,H/2-56,40,highlight);
        text(web->failed?L"Google Images couldn’t open here":L"Opening Google Images…",
             rect(0,H/2-20,W,36),20,ink,600,Center);
        if(web->failed) {
            text(L"Open the search in your browser, copy a picture, then choose Paste image.",
                 rect(0,H/2+24,W,30),15,secondary,500,Center);
            actionButton(Cmd::RefWeb,rect(W/2-103,H/2+76,206,42),L"Open in browser  ↗",true);
        }
    }
}

void App::drawReference() {
    float w=dockWidth();if(!w)return;
    float x=W-w,left=x+16,right=W-16,inner=w-32;
    R dock=rect(x,toolbarHeight,w,H-toolbarHeight);
    hit(Cmd::Block,dock);fill(dock,surface);
    R grip=rect(x,toolbarHeight,10,H-toolbarHeight);
    hit(Cmd::RefResize,grip);
    line(x,toolbarHeight,x,H,0x101114);
    line(x+4,my(grip)-18,x+4,my(grip)+18,mode==SizeReference || hot.same(Cmd::RefResize)?accent:border,3);
    bool browse=ref.browsing || !ref.photo;
    float titleX=left;
    if(browse && ref.photo) {
        button(Cmd::RefBrowse,rect(left-6,59,36,36),Icon::Back,0,true,secondary,19);
        titleX+=34;
    }
    text(L"Reference",rect(titleX,57,right-titleX-75,40),18,ink,700);
    if(ref.photo || !ref.lastTerm.empty() || !ref.term.empty())button(Cmd::RefClear,rect(right-68,59,36,36),Icon::Trash,0,true,secondary,18);
    button(Cmd::Reference,rect(right-29,59,36,36),Icon::Close,0,true,secondary,18);

    auto command=[&](Cmd id,R r,const wchar_t* label,bool primary=false) {
        hit(id,r);
        fill(r,primary?(hot.same(id)?accent:highlight):(hot.same(id)?border:hoverBG),6);
        text(label,r,14,primary?chrome:ink,600,Center);
    };
    auto picture=[&](references::Photo& image,R dest) {
        if(!image.bitmap)hr(rt->CreateBitmap(SizeU(image.w,image.h),image.pixels.data(),image.w*4,
            BitmapProperties(PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),&image.bitmap));
        rt->DrawBitmap(image.bitmap.Get(),dest);
    };
    if(!browse) {
        auto& image=*ref.photo;
        ref.frame=rect(left,104,inner,H-298);
        auto dest=ref.destination();
        fill(ref.frame,chrome,6);hit(Cmd::RefPan,ref.frame);
        rt->PushAxisAlignedClip(ref.frame,D2D1_ANTIALIAS_MODE_ALIASED);
        fill(dest,0xf4f4f5);
        picture(image,dest);
        rt->PopAxisAlignedClip();
        text(image.title,rect(left,H-189,inner,28),15,ink,600);
        R source=rect(left,H-162,inner,28);
        if(image.page || image.google) {
            hit(Cmd::RefSource,source);
            text(image.google?L"Google Images  ↗":L"Wikipedia  ↗",source,13,hot.same(Cmd::RefSource)?accent:highlight,600);
        } else text(L"Local image",source,13,secondary);
        line(left,H-125,right,H-125,border);
        float center=mx(ref.frame);
        button(Cmd::RefZoom,rect(center-101,H-115,44,42),Icon::Minus,-1,ref.zoom>1,ink,18);
        button(Cmd::RefZoom,rect(center+57,H-115,44,42),Icon::Plus,1,ref.zoom<16,ink,18);
        command(Cmd::RefFit,rect(center-51,H-112,102,36),ref.zoom==1?L"Fit":L"Reset zoom");
        command(Cmd::RefBrowse,rect(left,H-58,inner,42),L"Change reference");
        return;
    }

    ref.field=rect(left,106,inner-52,40);
    hit(Cmd::RefEdit,ref.field);fill(ref.field,chrome,6);
    bool editing=ref.edit && GetFocus()==ref.edit;
    edge(ref.field,editing?highlight:border,6);
    if(editing)positionEdit();
    else text(ref.term.empty()?L"Search Google Images":ref.term,
              rect(left+10,106,width(ref.field)-18,40),14,ref.term.empty()?faint:ink);
    R find=rect(right-44,106,44,40);
    fill(find,hot.same(Cmd::RefSearch)?accent:highlight,6);
    hit(Cmd::RefSearch,find);icon(Icon::Search,mx(find),my(find),21,chrome);
    bool busy=ref.search.busy() && !ref.lastTerm.empty();
    R results=rect(left,183,inner,H-310);
    if(!ref.results.empty()) {
        text(busy?L"Loading images…":L"Wikipedia  ·  Tap an image to pin it",rect(left,150,inner,30),13,secondary);
        float col=(inner-8)/2,row=min((height(results)-16)/3,col+30);
        for(int i=0;i<int(ref.results.size());++i) {
            auto& image=*ref.results[i];
            R cardBox=rect(left+(i%2)*(col+8),results.top+(i/2)*(row+8),col,row);
            hit(Cmd::RefPin,cardBox,i);
            bool over=hot.same(Cmd::RefPin,i);
            fill(cardBox,chrome,6);
            R preview=rect(cardBox.left+4,cardBox.top+4,col-8,row-31);
            float scale=min(width(preview)/image.w,height(preview)/image.h);
            float bw=image.w*scale,bh=image.h*scale;
            R dest=rect(mx(preview)-bw/2,my(preview)-bh/2,bw,bh);
            fill(dest,0xf4f4f5);picture(image,dest);
            text(image.title,rect(cardBox.left+7,cardBox.bottom-27,col-14,25),12,over?accent:ink,500,Center);
            if(over)edge(cardBox,highlight,6,1.5f);
        }
    } else {
        float cy=my(results);
        icon(busy?Icon::Search:Icon::Photo,mx(results),cy-51,40,highlight);
        const wchar_t* headline=busy?L"Searching Wikipedia…":ref.lastTerm.empty()?L"Google Images":
            ref.search.failed?L"Could not load images":L"No pictures found";
        text(headline,rect(left,cy-16,inner,30),16,ink,600,Center);
        text(ref.lastTerm.empty()?L"Search above, then tap a picture":L"Try another search or open a file.",
            rect(left,cy+16,inner,22),14,secondary,500,Center);
        text(ref.lastTerm.empty()?L"to pin it beside your drawing.":L"Photos stay out of your drawing.",rect(left,cy+40,inner,22),14,secondary,500,Center);
    }
    line(left,H-115,right,H-115,border);
    command(Cmd::RefWiki,rect(left,H-104,(inner-8)/2,39),L"Wikipedia");
    command(Cmd::RefWeb,rect(left+(inner+8)/2,H-104,(inner-8)/2,39),L"Browser  ↗");
    command(Cmd::RefFile,rect(left,H-55,(inner-8)/2,39),L"Open file");
    command(Cmd::RefPaste,rect(left+(inner+8)/2,H-55,(inner-8)/2,39),L"Paste image");
}
