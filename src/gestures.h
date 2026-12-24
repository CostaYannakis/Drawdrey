#pragma once
void App::drop(float x,float y) {
    if(!onPaper(x,y) || target(x,y).id!=Cmd::None)return;
    if(!doc.current().visible || !doc.current().opacity) {
        toast(L"Show the selected layer to fill it");return;
    }
    Point p=local(x,y);
    auto before=doc.state;
    doc.fill(int(p.x),int(p.y),{Brush::Ink,chosen,1,ir(opacity*2.55f)});
    if(doc.state!=before) {remember(chosen);changed();}
}
void App::drawSnap(Point end) {
    Point a=snapA,b=snapB;
    if(snapped==Shape::Line)b=end;
    else {
        // Keep the fitted centre fixed as the artist resizes the loop.
        float x=(a.x+b.x)/2,y=(a.y+b.y)/2;
        float scale=clamp(std::hypot(end.x-x,end.y-y)/max(1.f,std::hypot(snapEnd.x-x,snapEnd.y-y)),.05f,5.f);
        a={x+(a.x-x)*scale,y+(a.y-y)*scale};
        b={x+(b.x-x)*scale,y+(b.y-y)*scale};
    }
    doc.shape(a,b,activeStyle,snapped,true);
}
void App::holdStroke() {
    if(mode!=Stroke || !holdGestures || tool!=Tool::Brush || reverse || mirror || strokePath.empty())return;
    float left=start.x,right=start.x,top=start.y,bottom=start.y,length=0;
    Point prev=start;
    for(auto p:strokePath) {
        left=min(left,p.x);right=max(right,p.x);top=min(top,p.y);bottom=max(bottom,p.y);
        length+=std::hypot(p.x-prev.x,p.y-prev.y);prev=p;
    }
    float w=right-left,h=bottom-top,span=std::hypot(w,h);
    if(span*magnification()<5) {
        // Sample what was under the pen before its initial dot.
        doc.previewReset();doc.commit();
        mode=Picking;pickStart=chosen;pick(pointerX,pointerY);return;
    }
    if(span*magnification()<28)return;
    float dx=raw.x-start.x,dy=raw.y-start.y,chord=std::hypot(dx,dy);
    if(chord>span*.9f && length<chord*1.22f) {
        for(auto p:strokePath)if(std::abs(dx*(p.y-start.y)-dy*(p.x-start.x))>chord*chord*.08f)return;
        snapped=Shape::Line;snapA=start;snapB=raw;
    } else {
        if(chord>span*.24f || min(w,h)<span*.16f || length<1.28f*(w+h) || length>2.38f*(w+h))return;
        float errOval=0,errRect=0;
        for(auto p:strokePath) {
            float u=std::abs((2*p.x-left-right)/w),v=std::abs((2*p.y-top-bottom)/h);
            errOval+=std::abs(std::hypot(u,v)-1);
            errRect+=std::abs(max(u,v)-1);
        }
        if(min(errOval,errRect)>strokePath.size()*.13f)return;
        snapped=errRect<errOval?Shape::Rect:Shape::Oval;
        snapA={left,top};snapB={right,bottom};
    }
    mode=Snapped;snapEnd=raw;drawSnap(raw);
    toast(wstring(shapeName[int(snapped)])+L"  ·  Drag to adjust");
}

void App::touch(UINT msg,U id,float x,float y) {
    auto now=GetTickCount64(),elapsed=now-penTime;
    if(penDown || (penNear && elapsed<1000) || elapsed<240 || dialog || mouseButton)return;
    if(msg==WM_POINTERDOWN) {
        if(contacts.empty()) {
            if(mode!=Idle)return;
            bool control=target(x,y).id!=Cmd::None;
            touchStart=now;fingers=1;canTap=!area.open && !control && panel==Panel::None;
            initialZoom=zoom;initialX=panX;initialY=panY;initialRotation=rotation;twist=0;
            touchOrigins.clear();pointer=int(id);
            contacts[id]=touchOrigins[id]={x,y};
            down(x,y,1,false,control||touchDraw||area.open?1:2);
        } else if(mode==PanReference && contacts.size()==1 && inside(ref.frame,x,y)) {
            canTap=false;contacts[id]=touchOrigins[id]={x,y};
        } else if(mode==Panning || mode==Selecting || mode==Moving || mode==Stroke || mode==Shaping || mode==Filling || mode==Picking || mode==Snapped) {
            if(contacts.size()==1) { up(pointerX,pointerY,true);mode=Panning; }
            contacts[id]=touchOrigins[id]={x,y};
            if(++fingers>3 || target(x,y).id!=Cmd::None)canTap=false;
        }
        return;
    }
    auto it=contacts.find(id);
    if(it==contacts.end())return;
    auto origin=touchOrigins[id];
    if(now-touchStart>310 || std::hypot(x-origin.x,y-origin.y)>11 || msg==WM_POINTERCAPTURECHANGED)canTap=false;
    if(msg==WM_POINTERUP || msg==WM_POINTERCAPTURECHANGED) {
        contacts.erase(it);
        if(contacts.empty()) {
            up(x,y,msg!=WM_POINTERUP);
            if(fingers>=2 && canTap) {
                zoom=initialZoom;panX=initialX;panY=initialY;rotation=initialRotation;layout();
                action({fingers==2?Cmd::Undo:Cmd::Redo});
            }
        } else {
            auto pt=contacts.begin()->second;
            start={pt.x,pt.y,1};originX=panX;originY=panY;
            if(mode==PanReference){originX=ref.dx;originY=ref.dy;}
        }
        return;
    }
    if(contacts.size()==2) {
        auto other=(it==contacts.begin()?contacts.rbegin()->second:contacts.begin()->second);
        auto pt=it->second;
        float d0=std::hypot(pt.x-other.x,pt.y-other.y),d1=std::hypot(x-other.x,y-other.y);
        if(mode==PanReference) {
            if(d0>5 && d1>5)ref.magnify(d1/d0,(pt.x+other.x)*.5f,(pt.y+other.y)*.5f);
            ref.dx+=(x-pt.x)*.5f;ref.dy+=(y-pt.y)*.5f;
            ref.destination();it->second={x,y};repaint();return;
        }
        if(d0>5 && d1>5) {
            // Ignore small changes in finger angle during a straight pinch.
            auto turn=[](float a){return a-clamp(a,-.075f,.075f);};
            float previousTurn=turn(twist);
            if(min(d0,d1)>28) {
                float a=std::atan2(y-other.y,x-other.x)-std::atan2(pt.y-other.y,pt.x-other.x);
                twist+=std::remainder(a,2*pi);
            }
            view(zoom*d1/d0,(pt.x+other.x)*.5f,(pt.y+other.y)*.5f,turn(twist)-previousTurn);
        }
        panX+=(x-pt.x)*.5f;panY+=(y-pt.y)*.5f;layout();repaint();
    } else if(contacts.size()==1)move(x,y,1);
    it->second={x,y};
}
