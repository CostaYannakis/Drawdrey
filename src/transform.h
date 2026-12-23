#pragma once
void App::selectionBar() {
    R bar=rect(0,0,W,toolbarHeight);
    fill(bar,chrome);hit(Cmd::Block,bar);
    float x=14;
    auto item=[&](Cmd id,const wchar_t* label,float w,bool active=false,int index=0) {
        R r=rect(x,6,w,38);hit(id,r,index);
        if(id==Cmd::Apply)fill(r,hot.id==id?accent:highlight,7);
        else if(active || hot.same(id,index))fill(r,active?soft:hoverBG,7);
        text(label,r,14,id==Cmd::Apply?chrome:active?accent:id==Cmd::RemoveArea?red:ink,600,Center);
        x+=w+5;
    };
    icon(Icon::Select,27,25,21,accent);
    text(area.inserting?L"Insert image":area.ready()?L"Transform":L"Select",rect(49,0,102,50),16,ink,600);
    x=155;
    if(area.ready()) {
        if(!area.inserting) {
            item(Cmd::Reselect,L"Reselect",82);
            item(Cmd::CopyArea,L"Copy",70,area.copy);
        }
        item(Cmd::FlipX,L"Flip left/right",115);
        item(Cmd::FlipY,L"Flip up/down",115);
        item(Cmd::Turn,L"Turn 90°",86);
        if(!area.inserting)item(Cmd::RemoveArea,L"Delete",72);
    } else {
        item(Cmd::SelectKind,L"Freehand",104,area.kind==Selection::Freehand,0);
        item(Cmd::SelectKind,L"Rectangle",104,area.kind==Selection::Rectangle,1);
        item(Cmd::SelectKind,L"Ellipse",93,area.kind==Selection::Ellipse,2);
        item(Cmd::SelectKind,L"Whole layer",119,false,3);
    }
    x=W-(area.ready()?190.f:101.f);
    item(Cmd::Cancel,L"Cancel",85);
    if(area.ready())item(Cmd::Apply,L"Done",87,true);
    if(mode==Idle && !noticeUntil) {
        auto label=area.ready()?L"Drag to move   ·   Corners resize   ·   Top handle rotates":
                   area.kind==Selection::Freehand?L"Draw a loop around part of this layer":L"Drag across this layer to select an area";
        R r=rect(W/2-202,H-55,404,35);
        fill(r,chrome,9,.88f);text(label,r,13,ink,500,Center);
    }
}
void App::selectionOutline() {
    float m=magnification();
    auto screen=[&](Point p)->P {return {paper.left+m*p.x,paper.top+m*p.y};};
    auto link=[&](P a,P b) {
        line(a.x,a.y,b.x,b.y,chrome,3,.78f);
        line(a.x,a.y,b.x,b.y,accent,1.35f);
    };
    if(area.ready()) {
        P g[5];
        for(int i=0;i<5;++i)g[i]=screen(area.grip(i,m));
        for(int i=0;i<4;++i)link(g[i],g[(i+1)%4]);
        link({(g[0].x+g[1].x)/2,(g[0].y+g[1].y)/2},g[4]);
        for(int i=0;i<5;++i) {
            dot(g[i].x,g[i].y,8,chrome);
            dot(g[i].x,g[i].y,6.5f,i==4?highlight:white);
        }
    } else if(area.path.size()>=2) {
        P a=screen(area.path.front()),b=screen(area.path.back());
        if(area.kind==Selection::Freehand) {
            P prev=a;
            for(auto p:area.path) {P q=screen(p);link(prev,q);prev=q;}
            line(b.x,b.y,a.x,a.y,chrome,2,.52f);line(b.x,b.y,a.x,a.y,accent,1,.84f);
        } else if(area.kind==Selection::Rectangle) {
            link(a,{b.x,a.y});link({b.x,a.y},b);link(b,{a.x,b.y});link({a.x,b.y},a);
        } else {
            auto oval=D2D1::Ellipse(P{(a.x+b.x)/2,(a.y+b.y)/2},std::abs(b.x-a.x)/2,std::abs(b.y-a.y)/2);
            rt->DrawEllipse(oval,color(chrome,.78f),3);
            rt->DrawEllipse(oval,color(accent),1.35f);
        }
    }
}
void App::insertImage(wstring file) {
    if(!doc.room()) {toast(L"Layer limit reached for this canvas");return;}
    if(file.empty()) {
        dialog=true;file=files::choose(hwnd,files::Insert,L"");dialog=false;
    }
    if(file.empty())return;
    try {
        auto image=files::importImage(file);
        if(std::none_of(image.layers[0].pixels.begin(),image.layers[0].pixels.end(),[](U c){return c!=0;})) {
            toast(L"That image is fully transparent");return;
        }
        area.insert(doc,std::move(image));repaint();
    } catch(...) {
        area.reset(doc);toast(L"Choose a PNG, JPEG or BMP up to 4096 px and 12 MP");
    }
}
void App::selectAction(Cmd id,int index) {
    if(id==Cmd::Select && !area.open) {
        if(!doc.current().visible || !doc.current().opacity) {toast(L"Show the layer before selecting");return;}
        if(doc.current().alphaLock) {toast(L"Turn off Alpha Lock to transform this layer");return;}
        area.open=true;
    } else if(id==Cmd::Cancel || id==Cmd::Reselect) {
        area.reset(doc,id==Cmd::Reselect);
    } else if(id==Cmd::SelectKind && !area.ready()) {
        area.kind=Selection::Kind(index);
        if(area.kind==Selection::Whole && !area.capture(doc)) {
            area.kind=Selection::Freehand;
            toast(L"This layer is empty");
        }
    } else if(area.ready()) {
        switch(id) {
        case Cmd::CopyArea:area.copy=!area.copy;break;
        case Cmd::FlipX:area.pose.flipX*=-1;break;
        case Cmd::FlipY:area.pose.flipY*=-1;break;
        case Cmd::Turn:area.pose.angle=std::remainder(area.pose.angle+pi*.5f,2*pi);break;
        case Cmd::Apply:case Cmd::RemoveArea:{
            if(area.inserting && id==Cmd::RemoveArea)return;
            area.render(doc,id==Cmd::RemoveArea,false,pixelArt());
            if(id==Cmd::Apply && !area.visible) {toast(L"Move the artwork back onto the canvas");return;}
            auto before=doc.state;
            if(area.inserting) {doc.insertImage(std::move(area.preview));reveal();}
            else doc.applyPixels(area.preview,area.previous);
            area.reset(doc);
            if(doc.state!=before)changed();
            break;}
        default:break;
        }
        area.refresh=area.ready();
    }
    hot={};tooltip=false;hoverCanvas=false;repaint();
}
void App::selectDown(Point p) {
    start=p;
    if(!area.ready()) {
        mode=Selecting;
        area.path={p};return;
    }
    mode=Moving;area.origin=area.pose;area.handle=-1;
    float m=magnification();
    float best=min(17.f/m,std::hypot(p.x-area.pose.center.x,p.y-area.pose.center.y));
    for(int i=0;i<5;++i) {
        auto h=area.grip(i,m);
        float d=std::hypot(h.x-p.x,h.y-p.y);
        if(d<best) {area.handle=i;best=d;}
    }
}
void App::selectMove(Point p) {
    if(!area.ready()) {
        if(area.path.empty())return;
        Point prev=area.path.back();
        if(area.kind!=Selection::Freehand)area.path.resize(1);
        else if(std::hypot(prev.x-p.x,prev.y-p.y)*magnification()<1.5f || area.path.size()>=8192)return;
        area.path.push_back(p);
    } else {
        auto center=area.origin.center;
        if(area.handle<0) {
            area.pose.center={center.x+ir(p.x-start.x),center.y+ir(p.y-start.y)};
        } else if(area.handle==4) {
            float delta=std::atan2(p.y-center.y,p.x-center.x)-std::atan2(start.y-center.y,start.x-center.x);
            float a=std::remainder(area.origin.angle+delta,2*pi);
            float snap=std::round(a/(pi*.5f))*pi*.5f;
            area.pose.angle=std::abs(snap-a)<.045f?snap:a;
        } else {
            // Scale about the opposite corner without distorting the aspect ratio.
            area.pose=area.origin;
            Point fixed=area.grip((area.handle+2)%4,magnification());
            float vx=center.x-fixed.x,vy=center.y-fixed.y;
            float ratio=1+((p.x-start.x)*vx+(p.y-start.y)*vy)/(2*(vx*vx+vy*vy));
            area.pose.factor=clamp(area.origin.factor*ratio,.02f,24.f);
            ratio=area.pose.factor/area.origin.factor;
            area.pose.center={fixed.x+vx*ratio,fixed.y+vy*ratio};
        }
        area.refresh=true;
    }
    repaint();
}
void App::selectUp(Point p,bool cancel) {
    if(cancel) {
        area.path.clear();
        if(area.ready()) {area.pose=area.origin;area.refresh=true;}
    } else {
        selectMove(p);
        if(!area.ready() && !area.capture(doc)) {
            area.path.clear();toast(L"No paint selected on this layer");
        }
    }
    repaint();
}
