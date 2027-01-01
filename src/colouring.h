#pragma once
#include "paint.h"

namespace paint {
// Draw the colouring sheet with the same raster brush as a freehand stroke.
// Closed foreground shapes also clear the lines behind them.
class ColouringPage {
    Document d;
    vector<Point> path;
    void start(float x,float y) {path={{2*x,2*y}};}
    void curve(float x,float y,float u,float v,float a,float b) {
        auto p=path.back();
        for(int i=1;i<=32;i++) {
            float t=i/32.f,k=1-t;
            path.push_back({k*k*k*p.x+6*k*k*t*x+6*k*t*t*u+2*t*t*t*a,
                            k*k*k*p.y+6*k*k*t*y+6*k*t*t*v+2*t*t*t*b});
        }
    }
    void stroke(bool closed=true,float size=5.6f,bool solid=false) {
        if(closed) {
            path.push_back(path.front());
            int top=d.h,bottom=0;
            for(auto p:path){top=min(top,int(p.y));bottom=max(bottom,int(p.y)+1);}
            vector<float> cuts;
            for(int y=max(0,top);y<min(bottom,d.h);y++) {
                cuts.clear();
                for(size_t i=1;i<path.size();i++) {
                    Point a=path[i-1],b=path[i];
                    if((a.y>y+.5f)!=(b.y>y+.5f))cuts.push_back(a.x+(b.x-a.x)*(y+.5f-a.y)/(b.y-a.y));
                }
                std::sort(cuts.begin(),cuts.end());
                for(size_t j=1;j<cuts.size();j+=2)
                    std::fill(d.current().pixels.begin()+d.w*y+clamp(ir(cuts[j-1]),0,d.w),
                              d.current().pixels.begin()+d.w*y+clamp(ir(cuts[j]),0,d.w),solid?0xff42354b:0);
            }
        }
        d.begin();
        for(size_t i=1;i<path.size();i++)d.segment(path[i-1],path[i],{Brush::Ink,0x42354b,size*2});
        d.commit();
    }
    void oval(float x,float y,float rx,float ry,float a=0,float size=5.6f,bool solid=false) {
        path.clear();
        for(int i=0;i<96;i++) {
            float t=i*pi/48,u=rx*std::cos(t),v=ry*std::sin(t);
            path.push_back({2*(x+u*std::cos(a)-v*std::sin(a)),2*(y+v*std::cos(a)+u*std::sin(a))});
        }
        stroke(true,size,solid);
    }
    void star(float x,float y,float r) {
        start(x,y-r);curve(x+.18f*r,y-.32f*r,x+.32f*r,y-.18f*r,x+.82f*r,y);
        curve(x+.32f*r,y+.18f*r,x+.18f*r,y+.32f*r,x,y+r);
        curve(x-.18f*r,y+.32f*r,x-.32f*r,y+.18f*r,x-.82f*r,y);
        curve(x-.32f*r,y-.18f*r,x-.18f*r,y-.32f*r,x,y-r);stroke(true,4.5f);
    }
    void flower(float x,float y,float r,int n,float size) {
        path.clear();
        for(int i=0;i<n*40;i++) {
            float t=i*2*pi/(n*40)-pi*.5f;
            float k=r*(.65f+.35f*std::sqrt(max(0.f,.5f+.5f*std::cos(n*(t+pi*.5f)))));
            path.push_back({2*(x+std::cos(t)*k),2*(y+std::sin(t)*k)});
        }
        stroke(true,size);oval(x,y,r*.35f,r*.35f,0,size);
    }
    void heart(float x,float y,float s) {
        start(x,y-.38f*s);
        curve(x-.7f*s,y-1.37f*s,x-1.72f*s,y-.26f*s,x,y+s);
        curve(x+1.72f*s,y-.26f*s,x+.7f*s,y-1.37f*s,x,y-.38f*s);
        stroke(true,4.8f);
    }
    void sprout(float x,float y,float lean) {
        start(x,y);curve(x,y-26,x+lean*.7f,y-60,x+lean,y-87);stroke(false,5);
        oval(x-17+lean*.3f,y-24,25,11,.65f,4.9f);
        oval(x+20+lean*.5f,y-39,25,11,-.72f,4.9f);
        flower(x+lean,y-90,38,6,5);
    }
public:
    Picture make() {
        d.reset(Picture::blank(1600,1200));
        d.addLayer();
        start(62,526);curve(206,495,312,535,432,521);curve(531,509,629,500,738,525);stroke(false,5);
        sprout(149,513,-17);sprout(649,510,16);
        star(122,243,27);star(203,310,15);star(646,136,30);star(597,190,12);
        heart(181,142,36);heart(650,301,31);
        oval(85,333,8,8,0,4);oval(716,211,8,8,0,4);oval(217,216,6,6,0,4);
        oval(548,461,41,40);
        oval(400,419,128,110);
        oval(320,497,51,46,.5f);oval(480,497,51,46,-.5f);
        oval(320,500,22,19,.55f,4);oval(480,500,22,19,-.55f,4);
        oval(317,157,52,116,-.31f);
        oval(483,157,52,116,.31f);
        oval(317,157,25,79,-.31f,4.5f);oval(483,157,25,79,.31f,4.5f);
        start(400,168);
        curve(493,168,561,220,561,284);
        curve(561,354,494,369,400,369);
        curve(306,369,239,354,239,284);
        curve(239,220,307,168,400,168);stroke();
        for(float side:{-1.f,1.f}) {
            float x=400+side*66;
            oval(x,268,10,14,0,4,true);oval(x-3,263,3,3,0,1);
            oval(400+side*102,302,22,13,0,4);
        }
        start(376,297);curve(379,310,396,309,400,297);
        curve(404,309,421,310,424,297);stroke(false,5);
        start(392,286);curve(392,281,408,281,408,286);curve(408,295,392,295,392,286);stroke(true,4,true);
        start(400,291);curve(400,294,400,296,400,298);stroke(false,4);
        flower(400,421,74,8,5.5f);
        oval(311,407,41,29,.64f);oval(489,407,41,29,-.64f);
        for(int i:{0,1}) {
            float x=208+404.f*i;
            start(x,487);curve(x-4,479,x-8,473,x-15,470);stroke(false,4.5f);
            start(x+9,487);curve(x+10,480,x+13,475,x+18,470);stroke(false,4.5f);
        }
        d.active=0;
        return std::move(static_cast<Picture&>(d));
    }
};
} // namespace paint
