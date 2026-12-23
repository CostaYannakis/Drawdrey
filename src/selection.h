#pragma once
#include "paint.h"

namespace paint {
// A floating selection belongs to the view. The layer, undo stack and
// recovery file keep the original pixels until the artist chooses Done.
struct Selection {
    enum Kind { Freehand, Rectangle, Ellipse, Whole };
    struct Pose {
        Point center;
        float factor=1,angle=0;
        int flipX=1,flipY=1;
    } pose,origin;
    bool open=false,copy=false,refresh=false,inserting=false,visible=true;
    Kind kind=Freehand;
    vector<Point> path;
    vector<U> pixels,preview;
    Box source,previous;
    int handle=-1;
    int width() const {return source.r-source.l;}
    int height() const {return source.b-source.t;}
    bool ready() const {return !pixels.empty();}
    Point position(float x,float y) const {
        float c=std::cos(pose.angle),s=std::sin(pose.angle);
        return {pose.center.x+c*x-s*y,pose.center.y+s*x+c*y};
    }
    Point grip(int i,float mag) const {
        float w=width()*.5f*pose.factor,h=height()*.5f*pose.factor;
        if(i==4)return position(0,-h-36/mag);
        return position(i==0 || i==3?-w:w,i<2?-h:h);
    }
    void reset(Document& doc,bool stay=false) {
        doc.dirty.add(previous);
        *this=Selection();
        open=stay;
    }
    void insert(Document& doc,Picture image) {
        reset(doc,true);inserting=true;refresh=true;
        source=image.all();
        preview.resize(doc.count());
        pixels=std::move(image.layers[0].pixels);
        pose.factor=min({1.f,float(doc.w)/width(),float(doc.h)/height()});
        pose.center={doc.w*.5f,doc.h*.5f};
        if(pose.factor==1)pose.center={float((doc.w-width())/2)+width()*.5f,float((doc.h-height())/2)+height()*.5f};
    }
    bool capture(Document& doc) {
        if(kind!=Whole && path.size()<(kind==Freehand?3u:2u))return false;
        const auto& original=doc.current().pixels;
        Box bounds{doc.w,doc.h,0,0};
        vector<int> spans;
        auto span=[&](int y,float l,float r) {
            int a=max(0,int(std::ceil(l-.5f))),b=min(doc.w,int(std::ceil(r-.5f)));
            auto row=original.data()+y*doc.w;
            while(a<b && !row[a])++a;
            while(a<b && !row[b-1])--b;
            if(a>=b)return;
            bounds.add({a,y,b,y+1});
            spans.insert(spans.end(),{y,a,b});
        };
        if(kind==Freehand) {
            // Even-odd scan conversion, including the closing edge.
            vector<vector<float>> rows(doc.h);
            Point a=path.back();
            for(Point b:path) {
                int t=max(0,int(std::ceil(min(a.y,b.y)-.5f)));
                int end=min(doc.h,int(std::ceil(max(a.y,b.y)-.5f)));
                for(int y=t;y<end;++y)rows[y].push_back(a.x+(b.x-a.x)*(y+.5f-a.y)/(b.y-a.y));
                a=b;
            }
            for(int y=0;y<doc.h;++y) {
                auto& row=rows[y];
                std::sort(row.begin(),row.end());
                for(size_t j=1;j<row.size();j+=2)span(y,row[j-1],row[j]);
            }
        } else {
            Point a{},b{float(doc.w),float(doc.h)};
            if(kind!=Whole) {a=path.front();b=path.back();}
            float cx=(a.x+b.x)/2,cy=(a.y+b.y)/2;
            float rx=std::abs(a.x-b.x)/2,ry=std::abs(a.y-b.y)/2;
            if(rx<.5f || ry<.5f)return false;
            for(int y=0;y<doc.h;++y) {
                float v=(y+.5f-cy)/ry;
                if(v< -1 || v>=1)continue;
                float dx=kind==Ellipse?rx*std::sqrt(1-v*v):rx;
                span(y,cx-dx,cx+dx);
            }
        }
        if(bounds.empty())return false;
        source=bounds;
        pose.center={(source.l+source.r)*.5f,(source.t+source.b)*.5f};
        pixels.resize(size_t(width())*height());
        for(size_t j=0;j<spans.size();j+=3) {
            int y=spans[j],a=spans[j+1],b=spans[j+2];
            std::copy_n(original.data()+y*doc.w+a,b-a,pixels.data()+(y-source.t)*width()+a-source.l);
        }
        preview=original;path.clear();previous=source;
        return true;
    }
    U sample(float u,float v) const {
        int x=int(std::floor(u)),y=int(std::floor(v));
        int fx=ir((u-x)*255),fy=ir((v-y)*255);
        auto at=[&](int i,int j)->U {
            return i>=0 && j>=0 && i<width() && j<height()?pixels[j*width()+i]:0;
        };
        if(!fx && !fy)return at(x,y);
        return blend(blend(at(x,y),at(x+1,y),fx),blend(at(x,y+1),at(x+1,y+1),fx),fy);
    }
    void render(Document& doc,bool remove=false,bool dragging=false,bool pixelArt=false) {
        if(!ready() || (!refresh && !remove))return;
        auto& original=doc.current().pixels;
        for(int y=previous.t;y<previous.b;++y) {
            int i=y*doc.w+previous.l,n=previous.r-previous.l;
            if(inserting)std::fill_n(preview.data()+i,n,0u);
            else std::copy_n(original.data()+i,n,preview.data()+i);
        }
        doc.dirty.add(previous);
        previous=inserting?Box{}:source;
        if(!inserting && (!copy || remove)) {
            for(int y=0;y<height();++y)for(int x=0;x<width();++x)
                if(pixels[y*width()+x])preview[(y+source.t)*doc.w+source.l+x]=0;
        }
        if(!remove) {
            float c=std::cos(pose.angle),s=std::sin(pose.angle);
            float dx=(std::abs(c)*width()+std::abs(s)*height()+2)*pose.factor/2;
            float dy=(std::abs(s)*width()+std::abs(c)*height()+2)*pose.factor/2;
            Point p=pose.center;
            Box to{max(0,int(p.x-dx)),max(0,int(p.y-dy)),min(doc.w,int(p.x+dx)+1),min(doc.h,int(p.y+dy)+1)};
            previous.add(to);
            float ix=pose.flipX/pose.factor,iy=pose.flipY/pose.factor;
            visible=false;
            bool aligned=pose.angle==0 && pose.factor==1;
            // For a large live preview defer bilinear sampling until release.
            bool fast=dragging && !aligned && !to.empty() && (to.r-to.l)*(to.b-to.t)>750000;
            for(int y=to.t;y<to.b;++y) {
                if(aligned) {
                    int left=ir(p.x-width()*.5f),top=ir(p.y-height()*.5f);
                    int v=pose.flipY==1?y-top:height()-1-y+top;
                    if(v<0 || v>=height())continue;
                    for(int x=max(0,left);x<min(doc.w,left+width());++x) {
                        int u=pose.flipX==1?x-left:width()-1-x+left;
                        U src=pixels[v*width()+u];
                        if(src) {visible=true;U& dst=preview[y*doc.w+x];dst=over(src,dst);}
                    }
                    continue;
                }
                for(int x=to.l;x<to.r;++x) {
                    float a=x+.5f-p.x,b=y+.5f-p.y;
                    float u=(c*a+s*b)*ix+(width()-1)*.5f,v=(c*b-s*a)*iy+(height()-1)*.5f;
                    if(u<=-1 || v<=-1 || u>=width() || v>=height())continue;
                    U src;
                    if(fast || pixelArt) {
                        int sx=ir(u),sy=ir(v);
                        if(sx<0 || sx>=width() || sy<0 || sy>=height())continue;
                        src=pixels[sy*width()+sx];
                    } else src=sample(u,v);
                    if(src)visible=true;
                    auto& dst=preview[y*doc.w+x];
                    dst=over(src,dst);
                }
            }
        }
        doc.dirty.add(previous);refresh=false;
    }
};
} // namespace paint
