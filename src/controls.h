#pragma once
void App::sidebar() {
    float h=clamp(H*.19f,104.f,154.f);
    float x=rightSide?W-dockWidth()-51:7,y=my(work)-h-66;
    R rail=rect(x,y,44,h*2+132);
    shadow(rail,12,.42f);fill(rail,chrome,12,.95f);edge(rail,border,12);
    hit(Cmd::Block,rail);
    auto track=[&](Cmd id,float top,float t) {
        R r=rect(x+1,top,42,h);hit(id,r);
        float a=r.top+12,b=r.bottom-12,c=b-(b-a)*t;
        bool on=hot.id==id || (mode==Slider && drag.id==id);
        line(x+22,a,x+22,b,0x494c50,5);
        line(x+22,c,x+22,b,on?accent:0x729e99,5);
        fill(rect(x+10,c-5,24,10),on?accent:ink,4);
    };
    track(Cmd::SideSize,y+6,std::sqrt((diameter()-1)/199));
    button(Cmd::Tool,rect(x+1,y+h+6,42,40),Icon::Pick,int(Tool::Pick),true,tool==Tool::Pick?accent:ink,20);
    track(Cmd::SideOpacity,y+h+46,strength()*.01f);
    line(x+10,rail.bottom-84,x+34,rail.bottom-84,border);
    button(Cmd::Undo,rect(x+1,rail.bottom-82,42,39),Icon::Undo,0,doc.canUndo(),ink,19);
    button(Cmd::Redo,rect(x+1,rail.bottom-43,42,39),Icon::Redo,0,doc.canRedo(),ink,19);
}

// An elliptical grid maps the full saturation/brightness square to a
// circle. Clamp drags to the rim before applying the inverse mapping.
inline P discSV(float x,float y) {
    float d=x*x+y*y;
    if(d>1) { float inv=1/std::sqrt(d);x*=inv;y*=inv; }
    float q=x*x-y*y;
    float k=std::sqrt(max(0.f,4+q*q-4*(x*x+y*y)));
    return {clamp(.5f+x/std::sqrt(2+q+k),0.f,1.f),clamp(.5f-y/std::sqrt(2-q+k),0.f,1.f)};
}
inline float discAngle(float x,float y) {
    float a=std::atan2(y,x)/(2*pi)+.25f;
    return a<0?a+1:a;
}
void App::colourWheel() {
    float cx=mx(menu),cy=menu.top+180;
    hueBox=rect(cx-125,cy-125,250,250);
    svBox=inset(hueBox,30);
    hit(Cmd::Hue,hueBox);hit(Cmd::SV,svBox);
    auto build=[&](ComPtr<ID2D1Bitmap>& image,int radius,bool outer) {
        int n=radius*2;
        vector<U> pixels(n*n);
        for(int j=0;j<n;j++)for(int i=0;i<n;i++) {
            float x=i+.5f-radius,y=j+.5f-radius;
            float r=std::sqrt(x*x+y*y);
            if(r>radius || (outer && r<radius-44))continue;
            U rgb;
            if(outer)rgb=hsv(discAngle(x,y),1,1);
            else {
                auto sv=discSV(x/radius,y/radius);
                rgb=hsv(hue,sv.x,sv.y);
            }
            pixels[j*n+i]=0xff000000|rgb;
        }
        if(!image)hr(rt->CreateBitmap(SizeU(n,n),pixels.data(),n*4,BitmapProperties(PixelFormat(
            DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),&image));
        else hr(image->CopyFromMemory(nullptr,pixels.data(),n*4));
    };
    if(!wheel)build(wheel,250,true);
    if(!disc || discHue!=hue) { build(disc,190,false);discHue=hue; }
    rt->DrawBitmap(wheel.Get(),hueBox);
    rt->DrawBitmap(disc.Get(),svBox);
    auto mark=[&](float x,float y,U c) {
        dot(x,y,8,c);ring(x,y,9,chrome,4,.65f);ring(x,y,8.5f,white,2.6f);
    };
    float angle=(hue-.25f)*2*pi;
    mark(cx+113*std::cos(angle),cy+113*std::sin(angle),hsv(hue,1,1));
    float x=saturation*2-1,y=1-value*2;
    mark(cx+95*x*std::sqrt(1-y*y*.5f),cy+95*y*std::sqrt(1-x*x*.5f),chosen);
}

void App::feedback() {
    if(mode==Slider && (drag.id==Cmd::SideSize || drag.id==Cmd::SideOpacity)) {
        float y=clamp(pointerY,toolbarHeight+72,H-70);
        R r=rect(rightSide?W-dockWidth()-185:63,y-62,122,124);
        card(r,10);
        bool size=drag.id==Cmd::SideSize;
        float radius=size?clamp(diameter()*magnification()/2,1.f,31.f):25;
        dot(mx(r),y-14,33,0xdddfe1);
        dot(mx(r),y-14,radius,tool==Tool::Erase?white:chosen,size?1:strength()/100.f);
        text(size?to_wstring(ir(diameter()))+L" px":to_wstring(strength())+L"%",
             rect(r.left,y+22,122,32),15,ink,600,Center);
    } else if(mode==Picking || mode==Dropping) {
        float x=clamp(pointerX,32.f,W-32),y=pointerY<108?pointerY+56:pointerY-56;
        dot(x,y,29,chrome,.66f);dot(x,y,27,white);dot(x,y,24,chosen);
        if(mode==Picking) {
            dot(x,y+14,8,pickStart);ring(x,y+14,8,white,1.6f);
        }
        ring(pointerX,pointerY,6,chrome,3);
        ring(pointerX,pointerY,6,white,1.6f);
    }
}
void App::guides() {
    float cx=mx(paper),cy=my(paper);
    if(pixelGrid && magnification()*dpi>=7) {
        // Limit the overlay to the visible part of a zoomed or rotated page.
        float l=float(doc.w),t=float(doc.h),r=0,b=0;
        for(auto p:{local(0,0),local(W,0),local(0,H),local(W,H)}) {
            l=min(l,p.x);r=max(r,p.x);t=min(t,p.y);b=max(b,p.y);
        }
        for(int i=max(1,int(l));i<=min(doc.w-1,int(r));++i) {
            float x=paper.left+i*magnification();
            line(x,paper.top,x,paper.bottom,0x768392,1/dpi,i%8?.33f:.57f);
        }
        for(int j=max(1,int(t));j<=min(doc.h-1,int(b));++j) {
            float y=paper.top+j*magnification();
            line(paper.left,y,paper.right,y,0x768392,1/dpi,j%8?.33f:.57f);
        }
    }
    if(grid) {
        float step=128*magnification();
        while(step<22)step*=2;
        for(float x=paper.left+step;x<paper.right;x+=step)line(x,paper.top,x,paper.bottom,0x687b89,1,.35f);
        for(float y=paper.top+step;y<paper.bottom;y+=step)line(paper.left,y,paper.right,y,0x687b89,1,.35f);
    }
    auto axis=[&](float x,float y,float u,float v) {
        line(x,y,u,v,chrome,2,.33f);line(x,y,u,v,accent,1,.9f);
    };
    if(mirror==1 || mirror>=3)axis(cx,paper.top,cx,paper.bottom);
    if(mirror>=2)axis(paper.left,cy,paper.right,cy);
    if(mirror==4) {
        float d=min(width(paper),height(paper))*.5f;
        axis(cx-d,cy-d,cx+d,cy+d);axis(cx-d,cy+d,cx+d,cy-d);
    }
}
