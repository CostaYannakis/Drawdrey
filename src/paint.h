#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>
#include <utility>
#include <stdexcept>

namespace paint {
using U = uint32_t;
using std::min;
using std::max;
using std::clamp;
using std::vector;
using std::wstring;
constexpr int tile = 64, maxSide = 4096, maxLayers = 12;
constexpr size_t maxPixels = 12u * 1024 * 1024, layerBudget = 48u * 1024 * 1024;
constexpr float pi = 3.14159265f;
inline int ir(float n) { return int(std::floor(n + .5f)); }
inline int times(int x, int a) { return (x * a + 127) / 255; }
inline U scale(U c, int a) {
    return (U(times(c >> 24, a)) << 24) | (times((c >> 16) & 255, a) << 16)
         | (times((c >> 8) & 255, a) << 8) | times(c & 255, a);
}
inline U over(U src, U dst) {
    int a = src >> 24;
    return a == 255 ? src : a == 0 ? dst : src + scale(dst, 255 - a);
}
// Interpolate premultiplied colour and coverage together to avoid dark fringes.
inline U blend(U a,U b,int amount) {
    auto mix=[&](int shift) {
        return ((((a>>shift)&255)*(255-amount)+((b>>shift)&255)*amount+127)/255)<<shift;
    };
    return mix(24)|mix(16)|mix(8)|mix(0);
}
inline U tint(U base,U color,int amount) {
    return blend(base,scale(0xff000000u|color,base>>24),amount);
}
struct Point {
    float x = 0, y = 0, p = 1, tx = 0, ty = 0;
    Point mix(Point b, float t) const { return {x+(b.x-x)*t, y+(b.y-y)*t, p+(b.p-p)*t,tx+(b.tx-tx)*t,ty+(b.ty-ty)*t}; }
};
struct Box {
    int l = 0, t = 0, r = 0, b = 0;
    bool empty() const { return r <= l || b <= t; }
    void add(Box q) {
        if (q.empty()) return;
        if (empty()) *this = q;
        else { l=min(l,q.l); t=min(t,q.t); r=max(r,q.r); b=max(b,q.b); }
    }
};
#include "media.h"
enum class Grain { None, Paper, Linen, Speckle };
enum class Shape { Line, Oval, Rect };
struct Style {
    Brush brush = Brush::Ink;
    U color = 0x302c43;
    float size = 12;
    int alpha = 255;
    bool erase = false;
    Grain grain = Grain::None;
};
enum class Blend { Normal, Multiply, Screen, Overlay, Darken, Lighten, Add, Difference, Count };

// Premultiplied source-over. For a clipping mask, keep the base coverage
// and blend only where the base already has pigment (source-atop).
inline U compositePixel(U src,U dst,Blend mode,bool clipped=false) {
    if(!src)return dst;
    if(!dst)return clipped?0:src;
    if(!clipped && mode==Blend::Normal)return over(src,dst);
    int a=src>>24,b=dst>>24;
    int alpha=clipped?b:a+times(b,255-a);
    auto channel=[&](int shift) {
        int s=(src>>shift)&255,d=(dst>>shift)&255;
        int x=s*b,y=d*a,z=a*b;
        int mix=x;
        switch(mode) {
        case Blend::Multiply:mix=s*d;break;
        case Blend::Screen:mix=x+y-s*d;break;
        case Blend::Overlay:mix=2*d<=b?2*s*d:z-2*(a-s)*(b-d);break;
        case Blend::Darken:mix=min(x,y);break;
        case Blend::Lighten:mix=max(x,y);break;
        case Blend::Add:mix=min(z,x+y);break;
        case Blend::Difference:mix=std::abs(x-y);break;
        default:break;
        }
        return U((mix+d*(255-a)+(clipped?0:s*(255-b))+127)/255)<<shift;
    };
    return (U(alpha)<<24)|channel(16)|channel(8)|channel(0);
}
struct Layer {
    vector<U> pixels;
    int id = 1;
    int opacity = 255;
    bool visible = true, alphaLock = false, clipped = false;
    Blend mode=Blend::Normal;
};
struct Tile {
    Box box;
    vector<U> original;
};
struct Edit {
    enum Type { Pixels, Insert, Remove, Swap, Properties, Merge, Paper } type = Pixels;
    int index = 0, other = 0;
    uint64_t state = 0;
    vector<Tile> patches;
    Layer layer;
    size_t bytes() const {
        size_t n = layer.pixels.size();
        for (auto& s : patches) n += s.original.size();
        return n*sizeof(U) + patches.size()*sizeof(Tile);
    }
};
struct Picture {
    int w = 0, h = 0, active = 0, nextId = 2;
    bool white = true;
    vector<Layer> layers;
    size_t count() const { return size_t(w)*h; }
    Box all() const { return {0,0,w,h}; }
    bool room() const { return layers.size()<maxLayers && (layers.size()+1)*count()<=layerBudget; }
    static bool valid(U w, U h, U n) {
        return w && h && w<=maxSide && h<=maxSide && w*h<=maxPixels &&
               n && n<=maxLayers && n*w*h<=layerBudget;
    }
    static Picture blank(int w, int h) {
        if (!valid(w,h,1)) throw std::runtime_error("Invalid size");
        Picture p; p.w=w; p.h=h;
        p.layers.push_back(Layer{vector<U>(p.count())});
        return p;
    }
};
class Document : public Picture {
    std::deque<Edit> undoStack, redoStack;
    uint64_t serial = 1;
    size_t memory = 0;
    Edit pending;
    vector<int> tileMap;
    // Fine distance steps keep directional reflections smooth across pen samples.
    vector<uint16_t> mask;
    int cols = 0;
    bool editing = false;
    void push(Edit e) {
        e.state=state; state=++serial;
        for (auto& f : redoStack) memory-=f.bytes();
        redoStack.clear();
        memory+=e.bytes();
        undoStack.push_back(std::move(e));
        while ((memory>128u*1024*1024 || undoStack.size()>160) && undoStack.size()>1) {
            memory-=undoStack.front().bytes(); undoStack.pop_front();
        }
    }
    void capture(int tx, int ty) {
        int& key=tileMap[ty*cols+tx];
        if (key>=0) return;
        int x=tx*tile, y=ty*tile;
        Box b{x,y,min(x+tile,w),min(y+tile,h)};
        key=int(pending.patches.size());
        Tile s{b,vector<U>(size_t(b.b-y)*tile)};
        for (int j=y;j<b.b;++j) {
            std::copy_n(current().pixels.data()+j*w+x,b.r-x,s.original.data()+(j-y)*tile);
            std::fill_n(mask.data()+j*w+x,b.r-x,uint16_t(0));
        }
        pending.patches.push_back(std::move(s));
    }
    void exchange(Edit& e, bool back) {
        int k=e.index;
        if (e.type==Edit::Merge) std::swap(layers[k].opacity,e.other);
        if (e.type==Edit::Pixels || e.type==Edit::Merge) {
            for (auto& s:e.patches) {
                auto b=s.box;
                for (int j=b.t;j<b.b;++j) {
                    U* row=layers[k].pixels.data()+j*w+b.l;
                    std::swap_ranges(row,row+(b.r-b.l),s.original.data()+(j-b.t)*tile);
                }
                dirty.add(b);
            }
        }
        if (e.type!=Edit::Pixels) dirty=all();
        active=k;
        if (e.type==Edit::Insert || e.type==Edit::Remove || e.type==Edit::Merge) {
            int pos=k+int(e.type==Edit::Merge);
            if ((e.type==Edit::Insert)==back) {
                e.layer=std::move(layers[pos]); layers.erase(layers.begin()+pos);
                active=e.type==Edit::Insert ? e.other : min(k,int(layers.size())-1);
            } else {
                layers.insert(layers.begin()+pos,std::move(e.layer)); active=pos;
            }
        } else if (e.type==Edit::Swap) {
            std::swap(layers[k],layers[e.other]); active=back?k:e.other;
        } else if (e.type==Edit::Properties) {
            std::swap(layers[k].mode,e.layer.mode);
            std::swap(layers[k].clipped,e.layer.clipped);
            std::swap(layers[k].alphaLock,e.layer.alphaLock);
            std::swap(layers[k].visible,e.layer.visible); std::swap(layers[k].opacity,e.layer.opacity);
        } else if (e.type==Edit::Paper) white=!white;
        std::swap(e.state,state);
    }
    static float texture(int x,int y) {return media::noise(x,y);}
    // Grain stays fixed in canvas coordinates. Successive pointer samples cover the
    // same fibres, so the texture survives slow strokes and high input rates.
    static float tooth(int x,int y,Grain grain) {
        switch(grain) {
        case Grain::Paper:return .24f+.5f*texture(x,y)+.26f*texture(x/3,y/3);
        case Grain::Linen:{
            bool vertical=((x/6+y/6)&1)!=0;
            int p=(vertical?x:y)%6;
            return (.72f+.28f*texture(x,y))*(p==0?.23f:p==1?.61f:1.f);}
        case Grain::Speckle:
            return texture(x/2,y/2)<.27f || texture(x,y)<.14f ? 0.f:1.f;
        default:return 1;
        }
    }
    static float pigment(Brush brush,int x,int y,float d,float radius) {
        float f=d/radius;
        switch (brush) {
        case Brush::Charcoal:
            return clamp(1.45f-.94f*f+.6f*texture(x/6,y/6)-texture(x,y),0.f,1.f)*(.18f+.82f*texture(x/2,y/2));
        case Brush::Chalk:
            return clamp(1.45f-f+.4f*texture(x/5,y/5)-texture(x,y),0.f,1.f)*
                   (texture(x/3,y/3)<.19f?0.f:.95f);
        case Brush::Crayon:{
            float grit=.53f*texture(x,y)+.47f*texture((x+y)/4,(x-y+4096)/3);
            return clamp((grit-.24f-.17f*f)*4.9f,0.f,1.f);}
        case Brush::Pastel:
            return clamp(1.36f-f*f+.4f*texture(x/10,y/10),0.f,1.f)*(.48f+.48f*texture(x,y));
        case Brush::Dry:{
            // A bundle of uneven, discontinuous bristles.
            int fibre=(x+3*y)/4;
            float v=texture(fibre,19)+.26f*texture(x/24,y/8);
            return v<.39f?0.f:clamp((v-.29f)*1.65f,0.f,1.f)*(.72f+.28f*texture(x,y));}
        case Brush::Wash:{
            float ripple=.5f+.5f*std::sin(x*.087f+std::sin(y*.15f))*std::cos(y*.073f+std::sin(x*.12f));
            return (.22f+.15f*ripple+.05f*texture(x,y)+.18f*f*f)*clamp((1-f)*9,0.f,1.f);}
        case Brush::Spray:{
            float chance=.45f*(1-f)*(1-f);
            return texture(x/2,y/2)<chance ? .72f+.28f*texture(x,y) :
                (texture(x,y)<chance*.65f?.78f:0.f);}
        case Brush::Dots:{
            float a=float((x+(y/8%2)*5)%10)-4.5f,b=float(y%8)-3.5f;
            return clamp(3.45f-f*1.25f-std::sqrt(a*a+b*b),0.f,1.f);}
        case Brush::Hatch:
            return ((x+y)%10<2 || ((x-y+4100)%10<2 && f<.76f))?1.f:0.f;
        default:return 1.f;
        }
    }
    // Symmetric copies share one undo operation but have independent
    // distance counters. Stamp spacing is measured in canvas pixels.
    struct Track {double length=0,next=0;int stamp=0;U pickup=0;};
    std::array<Track,8> tracks{};
    void deposit(int x,int y,const Style& s,int alpha,int score,U color) {
        auto& layer=current();
        int i=y*w+x,k=(y/tile)*cols+x/tile;
        if(layer.alphaLock && !layer.pixels[i])return;
        if(tileMap[k]<0)capture(x/tile,y/tile);
        if(mask[i]>=score)return;
        mask[i]=uint16_t(score);
        U base=pending.patches[tileMap[k]].original[(y%tile)*tile+x%tile];
        layer.pixels[i]=s.erase?scale(base,255-alpha):
            layer.alphaLock?tint(base,color,alpha):over(scale(0xff000000u|color,alpha),base);
    }
    #include "pixel.h"
    void stamp(Point p,float size,const Style& s,float opacity,bool star) {
        float r=max(.8f,size);
        Box q{max(0,int(p.x-r)),max(0,int(p.y-r)),min(w,int(p.x+r)+1),min(h,int(p.y+r)+1)};
        if(q.empty())return;
        dirty.add(q);
        for(int y=q.t;y<q.b;++y)for(int x=q.l;x<q.r;++x) {
            float u=(x+.5f-p.x)/r,v=(y+.5f-p.y)/r;
            float f=std::sqrt(u*u+v*v);
            if(f>=1)continue;
            if(s.brush>=Brush::Jelly && !star) {
                auto mark=media::jellyStamp(s.brush,u,v,f,r);
                float density=media::sat(mark.coverage);
                if(s.grain!=Grain::None)density*=tooth(x,y,s.grain);
                int alpha=ir(s.alpha*opacity*density);
                if(alpha>0)deposit(x,y,s,alpha,alpha,mark.color(s.color));
                continue;
            }
            float a,light;
            if(star) {
                u=std::abs(u);v=std::abs(v);
                float rays=media::sat((1-u-v-10*u*v)*max(1.f,r*.36f));
                a=media::sat(rays+.32f*media::sq(1-f));
                light=media::peak(f,.45f)*.94f;
            } else if(s.brush==Brush::Bokeh) {
                a=media::sat((1-f)*r*.72f)*(.36f+.24f*media::peak(f-.86f,.13f));
                light=.18f+.26f*f;
            } else {
                a=media::sat((1-f)*r*1.4f);
                light=.67f*(1-f);
            }
            if(s.grain!=Grain::None)a*=tooth(x,y,s.grain);
            int alpha=ir(s.alpha*opacity*a);
            if(alpha>0)deposit(x,y,s,alpha,alpha,blend(s.color,0xffffff,ir(light*255)));
        }
    }
    void scatter(Point a,Point b,const Style& s,Track& track) {
        float length=std::hypot(b.x-a.x,b.y-a.y);
        double end=track.length+length;
        float gap=s.brush==Brush::Star?.92f:s.brush==Brush::Bokeh?.49f:.17f;
        if(s.brush==Brush::Hearts || s.brush==Brush::DewDrop || s.brush==Brush::Gems)gap=1.05f;
        if(s.brush==Brush::Bubbles || s.brush==Brush::EyeLight)gap=.86f;
        if(s.brush==Brush::Puddle)gap=.28f;
        while(track.next<=end) {
            // Round only the final stamp position, not the fraction of a
            // long segment. Dense and sparse input then land on the same pixel.
            double t=length>0?clamp((track.next-track.length)/length,0.,1.):0.;
            Point p{float(a.x+(b.x-a.x)*t),float(a.y+(b.y-a.y)*t),float(a.p+(b.p-a.p)*t)};
            float r=max(1.f,s.size*.5f*media::sat(p.p));
            int i=track.stamp++;
            if(s.brush==Brush::Star) {
                stamp(p,r*(i%2?.59f:1.f),s,1,true);
            } else if(s.brush==Brush::Bokeh) {
                if(i) {p.x+=r*(texture(i,3)-.5f);p.y+=r*(texture(i,7)-.5f);}
                stamp(p,r*(.46f+.54f*texture(i,62)),s,.65f+.35f*texture(i,9),false);
            } else if(s.brush==Brush::Puddle || s.brush==Brush::Sugar || s.brush==Brush::Crumbs) {
                for(int j=0;j<6;j++) {
                    int k=i*6+j;
                    Point q=p;
                    float size=.04f+.085f*texture(k,83);
                    if(s.brush==Brush::Puddle) {
                        float angle=2*pi*texture(k,61),radius=r*(1.02f+.38f*texture(k,63));
                        q.x+=radius*std::cos(angle);q.y+=radius*std::sin(angle);
                        size*=.55f;
                    } else {
                        if(k) {q.x+=r*1.48f*(texture(k,24)-.5f);q.y+=r*1.48f*(texture(k,57)-.5f);}
                        if(s.brush==Brush::Crumbs)size*=1.65f;
                    }
                    bool star=s.brush==Brush::Sugar && k%17==0;
                    stamp(q,r*(star?.33f:size),s,.42f+.58f*texture(k,18),star);
                }
            } else if(s.brush>=Brush::Jelly) {
                float scale=i?.62f+.38f*texture(i,52):1.f;
                if(i && s.brush==Brush::Bubbles)p.y+=r*.75f*(texture(i,19)-.5f);
                stamp(p,r*scale,s,1,false);
            } else {
                for(int j=0;j<8;j++) {
                    int k=i*8+j;
                    Point q=p;
                    if(k) {q.x+=1.5f*r*(texture(k,1)-.5f);q.y+=1.5f*r*(texture(k,2)-.5f);}
                    bool star=k%13==0;
                    stamp(q,r*(star?.43f:.04f+.08f*texture(k,3)),s,star?1:.45f+.55f*texture(k,4),star);
                }
            }
            track.next+=max(1.f,gap*s.size);
        }
        track.length=end;
    }
    void paintTip(Point a,Point b,const Style& s,Track& track) {
        if(media::stamps(s.brush)) {scatter(a,b,s,track);return;}
        float r0=max(.5f,s.size*.5f*media::width(s.brush,a.p));
        float r1=max(.5f,s.size*.5f*media::width(s.brush,b.p));
        float dx=b.x-a.x,dy=b.y-a.y,rr=max(r0,r1)+1;
        if(min(std::abs(dx),std::abs(dy))>max(48.f,rr*2)) {
            auto mid=a.mix(b,.5f);
            paintTip(a,mid,s,track);paintTip(mid,b,s,track);return;
        }
        float distance=std::sqrt(dx*dx+dy*dy),along=float(track.length);
        if(s.brush==Brush::Puddle)scatter(a,b,s,track);
        else track.length+=distance;
        U paintColor=s.color;
        // Carry the pigment under the initial tap for the whole stroke.
        // Transparent starts use the selected colour without darkening it.
        if(s.brush==Brush::Melt) {
            if(!track.stamp++ && a.x>=0 && a.y>=0 && a.x<w && a.y<h)
                track.pickup=current().pixels[int(a.y)*w+int(a.x)];
            paintColor=over(scale(track.pickup,174),0xff000000|s.color)&0xffffff;
        }
        // A tilted pencil lays down the side of the lead. Project both
        // the centreline and its footprint using the same ellipse.
        float tx=0,ty=0,k=0;
        if(media::pencil(s.brush)) {
            tx=(a.tx+b.tx)*.5f;ty=(a.ty+b.ty)*.5f;
            float mag2=tx*tx+ty*ty;
            if(mag2>.0001f) {
                float stretch=1+1.65f*std::sqrt(mag2);
                k=(1-1/(stretch*stretch))/mag2;rr*=stretch;
            }
        }
        float vx=dx-k*tx*(tx*dx+ty*dy),vy=dy-k*ty*(tx*dx+ty*dy);
        float inv=1.f/max(.00001f,dx*vx+dy*vy);
        Box q{max(0,int(min(a.x,b.x)-rr)),max(0,int(min(a.y,b.y)-rr)),
              min(w,int(max(a.x,b.x)+rr)+1),min(h,int(max(a.y,b.y)+rr)+1)};
        if(q.empty())return;
        dirty.add(q);
        for(int y=q.t;y<q.b;++y) {
            float by=y+.5f-a.y;
            for(int x=q.l;x<q.r;++x) {
                float bx=x+.5f-a.x,t=media::sat((bx*vx+by*vy)*inv);
                float u=bx-t*dx,v=by-t*dy,r=r0+(r1-r0)*t;
                float d2=u*u+v*v-k*media::sq(u*tx+v*ty);
                if(d2>media::sq(r+.5f))continue;
                float d=std::sqrt(max(0.f,d2)),f=d/r;
                int score=1+ir(65534*media::sat(1-d/(r+.5f)));
                int i=y*w+x;
                if(tileMap[(y/tile)*cols+x/tile]>=0 && mask[i]>=score)continue;
                auto m=media::profile(s.brush,x,y,min(1.f,f),u/r,v/r,r,
                                      media::sat(a.p+(b.p-a.p)*t),along+t*distance);
                float coverage=media::sat(r+.5f-d)*media::sat(m.coverage);
                if(s.grain!=Grain::None)coverage*=tooth(x,y,s.grain);
                deposit(x,y,s,ir(s.alpha*coverage),score,m.color(paintColor));
            }
        }
    }
public:
    Box dirty;
    vector<U> merged;
    uint64_t state=1;
    Layer& current() { return layers[active]; }
    bool canUndo() const { return !undoStack.empty(); }
    bool canRedo() const { return !redoStack.empty(); }
    void reset(Picture p) {
        *this=Document();
        static_cast<Picture&>(*this)=std::move(p);
        cols=(w+tile-1)/tile;
        tileMap.resize(cols*((h+tile-1)/tile),-1);
        mask.resize(count()); merged.resize(count()); dirty=all();
    }
    Box composite(const vector<U>* preview=nullptr) {
        Box b=dirty;
        if (b.empty()) return {};
        dirty={};
        for (int y=b.t;y<b.b;y++) {
            U* dst=merged.data()+y*w;
            std::fill(dst+b.l,dst+b.r,white?0xffffffffu:0u);
            auto row=[&](int i){return (preview && i==active?preview->data():layers[i].pixels.data())+y*w;};
            int next=0;
            while(next<int(layers.size())) {
                int base=next++;
                while(next<int(layers.size()) && layers[next].clipped)++next;
                auto& layer=layers[base];
                if (!layer.visible || !layer.opacity) continue;
                const U* src=row(base);
                if(next==base+1 && layer.mode==Blend::Normal) {
                    if(layer.opacity==255) {
                        for(int x=b.l;x<b.r;x++)if(src[x])dst[x]=over(src[x],dst[x]);
                    } else {
                        for(int x=b.l;x<b.r;x++)if(src[x])dst[x]=over(scale(src[x],layer.opacity),dst[x]);
                    }
                    continue;
                }
                for(int x=b.l;x<b.r;x++) {
                    U group=src[x];
                    if(!group)continue;
                    for(int j=base+1;j<next;++j) {
                        auto& maskLayer=layers[j];
                        if(maskLayer.visible && maskLayer.opacity)
                            group=compositePixel(scale(row(j)[x],maskLayer.opacity),group,maskLayer.mode,true);
                    }
                    dst[x]=compositePixel(scale(group,layer.opacity),dst[x],layer.mode);
                }
            }
        }
        return b;
    }
    void applyPixels(const vector<U>& source,Box region) {
        if(source.size()!=count() || region.empty())return;
        begin();
        auto& pixels=current().pixels;
        for(int y=region.t;y<region.b;++y)for(int x=region.l;x<region.r;++x) {
            int i=y*w+x;
            if(pixels[i]!=source[i]) {
                capture(x/tile,y/tile);
                pixels[i]=source[i];
            }
        }
        dirty.add(region);commit();
    }
    void undo(bool back=true) {
        auto& a=back?undoStack:redoStack;
        auto& b=back?redoStack:undoStack;
        if (a.empty()) return;
        memory-=a.back().bytes();
        exchange(a.back(),back);
        memory+=a.back().bytes();
        b.push_back(std::move(a.back())); a.pop_back();
    }
    void addLayer(bool duplicate=false) {
        if (!room()) return;
        Layer layer=duplicate ? current() : Layer{vector<U>(count())};
        layer.id=nextId++; layer.visible=true;
        Edit e; e.type=Edit::Insert; e.index=active+1; e.other=active;
        layers.insert(layers.begin()+active+1,std::move(layer)); active++;
        push(std::move(e)); dirty=all();
    }
    void insertImage(vector<U>&& pixels) {
        if(!room() || pixels.size()!=count())return;
        Edit e;e.type=Edit::Insert;e.index=int(layers.size());e.other=active;
        layers.push_back(Layer{std::move(pixels),nextId++});active=e.index;
        push(std::move(e));dirty=all();
    }
    void removeLayer() {
        if (layers.size()<=1) return;
        Edit e; e.type=Edit::Remove; e.index=active; e.layer=std::move(current());
        layers.erase(layers.begin()+active);
        active=min(active,int(layers.size())-1); push(std::move(e)); dirty=all();
    }
    void reorder(int d) {
        int k=active+d;
        if (k<0 || k>=int(layers.size())) return;
        Edit e; e.type=Edit::Swap; e.index=active; e.other=k;
        std::swap(current(),layers[k]); active=k; push(std::move(e)); dirty=all();
    }
    void properties(int i,bool visible,int opacity,bool toggleLock=false,bool toggleClip=false,Blend mode=Blend::Count) {
        auto& l=layers[i];
        if(mode==Blend::Count)mode=l.mode;
        if(!toggleLock && !toggleClip && mode==l.mode && l.visible==visible && l.opacity==opacity)return;
        Edit e; e.type=Edit::Properties; e.index=i;
        e.layer.mode=l.mode;l.mode=mode;
        e.layer.clipped=l.clipped;
        if(toggleClip)l.clipped=!l.clipped;
        e.layer.alphaLock=l.alphaLock;
        if(toggleLock) l.alphaLock=!l.alphaLock;
        e.layer.visible=l.visible; e.layer.opacity=l.opacity;
        l.visible=visible; l.opacity=opacity;
        push(std::move(e)); dirty=all();
    }
    void paper() {
        Edit e; e.type=Edit::Paper; e.index=active; white=!white;
        push(std::move(e)); dirty=all();
    }
    void begin() {
        pending={}; pending.index=active;tracks={};
        std::fill(tileMap.begin(),tileMap.end(),-1);
        editing=true;
    }
    void previewReset() {
        if (!editing) return;
        for (auto& s:pending.patches) {
            auto b=s.box;
            for (int y=b.t;y<b.b;y++) {
                std::copy_n(s.original.data()+(y-b.t)*tile,b.r-b.l,current().pixels.data()+y*w+b.l);
                std::fill_n(mask.data()+y*w+b.l,b.r-b.l,uint16_t(0));
            }
            dirty.add(b);
        }
        begin();
    }
    void commit() {
        if (editing && !pending.patches.empty()) push(std::move(pending));
        editing=false;
    }
    void clear() {
        begin();
        for (int y=0;y<h;y++) for (int x=0;x<w;x++) {
            U& c=current().pixels[y*w+x];
            if (c) { capture(x/tile,y/tile); c=0; }
        }
        commit(); dirty=all();
    }
    bool canMerge() const {
        if(!active || !layers[active].visible || !layers[active-1].visible)return false;
        if(layers[active].clipped)return !layers[active-1].clipped;
        return layers[active].mode==Blend::Normal && layers[active-1].mode==Blend::Normal &&
               !layers[active-1].clipped && (active+1==int(layers.size()) || !layers[active+1].clipped);
    }
    void mergeDown() {
        if(!canMerge())return;
        --active; begin();
        auto& a=current(); auto& b=layers[active+1];
        // Baking both opacities also requires the lower opacity to be restored on undo.
        pending.type=Edit::Merge; pending.other=a.opacity;
        for (int y=0;y<h;y++) for (int x=0;x<w;x++) {
            int i=y*w+x;
            if (!a.pixels[i] && !b.pixels[i]) continue;
            capture(x/tile,y/tile);
            if(b.clipped)a.pixels[i]=compositePixel(scale(b.pixels[i],b.opacity),a.pixels[i],b.mode,true);
            else a.pixels[i]=over(scale(b.pixels[i],b.opacity),scale(a.pixels[i],a.opacity));
        }
        if(!b.clipped)a.opacity=255;
        pending.layer=std::move(b);
        layers.erase(layers.begin()+active+1);
        push(std::move(pending)); editing=false; dirty=all();
    }
    // Pull pigment along the stroke. Scan against the direction of travel so
    // every dab reads the previous pixels without copying the entire footprint.
    void smudge(Point a,Point b,Style s,int lane=0) {
        if(!editing)return;
        auto& layer=current();
        if(media::pixel(s.brush)) {
            // Carry one sampled swatch instead of softening neighbouring cells.
            Track& track=tracks[lane];
            if(!track.pickup && a.x>=0 && a.y>=0 && a.x<w && a.y<h)
                track.pickup=layer.pixels[int(a.y)*w+int(a.x)];
            U c=track.pickup,alpha=c>>24;
            if(!alpha || (a.x==b.x && a.y==b.y))return;
            auto channel=[&](int k){return ((((c>>k)&255)*255+alpha/2)/alpha)<<k;};
            s.color=channel(16)|channel(8)|channel(0);
            s.alpha=times(s.alpha,alpha);
            pixelStroke(a,b,s,track);return;
        }
        float dx=b.x-a.x,dy=b.y-a.y,d=std::hypot(dx,dy);
        if(d<.5f)return;
        float spacing=max(1.f,s.size*.085f*min(a.p,b.p));
        int steps=max(1,ir(d/spacing));
        int ox=ir(dx/steps),oy=ir(dy/steps);
        for(int k=1;k<=steps;k++) {
            Point p=a.mix(b,float(k)/steps);
            float r=max(1.f,s.size*p.p*.5f);
            Box q{max(0,int(p.x-r)),max(0,int(p.y-r)),min(w,int(p.x+r)+1),min(h,int(p.y+r)+1)};
            if(q.empty())continue;
            dirty.add(q);
            for(int j=q.t;j<q.b;j++) {
                int y=oy>0?q.b-1-(j-q.t):j;
                int sy=y-oy;
                if(sy<0 || sy>=h)continue;
                float v=y+.5f-p.y;
                for(int i=q.l;i<q.r;i++) {
                    int x=ox>0?q.r-1-(i-q.l):i,sx=x-ox;
                    if(sx<0 || sx>=w)continue;
                    U& dst=layer.pixels[y*w+x];
                    U src=layer.pixels[sy*w+sx];
                    if(src==dst || (layer.alphaLock && (!dst || !src)))continue;
                    float u=x+.5f-p.x,d2=u*u+v*v;
                    if(s.brush==Brush::Chisel)d2+=5.f*(u+v)*(u+v);
                    float f=1-d2/(r*r);
                    if(f<=0)continue;
                    float coverage=f*(2-f);
                    if(s.brush==Brush::Air)coverage=f*f;
                    else if(s.brush>=Brush::GPen) {
                        if(media::stamps(s.brush))coverage*=f;
                        else coverage*=media::sat(media::profile(s.brush,x,y,std::sqrt(1-f),u/r,v/r,r,p.p,d*k/steps).coverage);
                    }
                    else if(s.brush>=Brush::Charcoal)coverage*=pigment(s.brush,x,y,std::sqrt(d2),r);
                    else if(s.brush==Brush::Pencil || s.brush==Brush::Paint)coverage*=.3f+.7f*texture(x,y);
                    else if(s.brush==Brush::Marker)coverage=std::sqrt(f);
                    if(s.grain!=Grain::None)coverage*=tooth(x,y,s.grain);
                    int amount=ir(s.alpha*p.p*coverage);
                    if(!amount)continue;
                    if(layer.alphaLock) {
                        U sa=src>>24,da=dst>>24;
                        auto adjust=[&](int shift){return ((((src>>shift)&255)*da+sa/2)/sa)<<shift;};
                        src=(da<<24)|adjust(16)|adjust(8)|adjust(0);
                    }
                    U next=blend(dst,src,amount);
                    if(next!=dst) { capture(x/tile,y/tile);dst=next; }
                }
            }
        }
    }
    // One mask per stroke keeps translucent ink even through overlapping input samples.
    void segment(Point a, Point b, Style s,int lane=0) {
        if (!editing || (current().alphaLock && s.erase)) return;
        if(media::pixel(s.brush)) {pixelStroke(a,b,s,tracks[lane]);return;}
        if(s.brush>=Brush::GPen) {paintTip(a,b,s,tracks[lane]);return;}
        float r0=max(.5f,s.size*.5f*a.p), r1=max(.5f,s.size*.5f*b.p);
        float dx=b.x-a.x, dy=b.y-a.y, rr=max(r0,r1)+.8f;
        if (min(std::abs(dx),std::abs(dy))>max(48.f,rr*2)) {
            Point m=a.mix(b,.5f);
            segment(a,m,s); segment(m,b,s); return;
        }
        // A narrow nib angled 45 degrees uses an elliptical distance metric.
        bool chisel=s.brush==Brush::Chisel;
        float vx=dx,vy=dy;
        if(chisel) { vx+=5.f*(dx+dy);vy+=5.f*(dx+dy); }
        float inv=1.f/max(.00001f,dx*vx+dy*vy);
        Box q{max(0,int(min(a.x,b.x)-rr)),max(0,int(min(a.y,b.y)-rr)),
              min(w,int(max(a.x,b.x)+rr)+1),min(h,int(max(a.y,b.y)+rr)+1)};
        if (q.empty()) return;
        dirty.add(q);
        auto& px=current().pixels;
        for (int y=q.t;y<q.b;y++) {
            float by=y+.5f-a.y;
            for (int x=q.l;x<q.r;x++) {
                float bx=x+.5f-a.x;
                float t=clamp((bx*vx+by*vy)*inv,0.f,1.f);
                float u=bx-dx*t,v=by-dy*t, r=r0+(r1-r0)*t;
                float d2=u*u+v*v;
                if(chisel)d2+=5.f*(u+v)*(u+v);
                if (d2>(r+.5f)*(r+.5f)) continue;
                float d=std::sqrt(d2);
                float coverage=min(1.f,r+.5f-d);
                if (s.brush==Brush::Air) {
                    float f=max(0.f,1-d2/(r*r));
                    coverage*=f*f*.72f;
                } else if (s.brush==Brush::Pencil) {
                    coverage*=clamp(1.12f-d/r*.8f,0.f,1.f)*(.19f+.81f*texture(x,y));
                } else if (s.brush==Brush::Paint) {
                    coverage*=(.72f+.28f*texture(ir(d*1.6f),1))*(.87f+.13f*texture(x,y));
                } else if (s.brush==Brush::Marker) coverage*=.62f;
                else if (s.brush>=Brush::Charcoal) coverage*=pigment(s.brush,x,y,d,r);
                if(s.grain!=Grain::None)coverage*=tooth(x,y,s.grain);
                int alpha=ir(s.alpha*coverage);
                if (alpha<=0) continue;
                int k=(y/tile)*cols+x/tile, i=y*w+x;
                if (current().alphaLock && !px[i]) continue;
                if (tileMap[k]<0) capture(x/tile,y/tile);
                if (mask[i]>=alpha) continue;
                mask[i]=uint16_t(alpha);
                U base=pending.patches[tileMap[k]].original[(y%tile)*tile+x%tile];
                px[i]=current().alphaLock ? tint(base,s.color,alpha) :
                      s.erase ? scale(base,255-alpha) : over(scale(0xff000000u|s.color,alpha),base);
            }
        }
    }
    void shape(Point a, Point b, Style s, Shape kind,bool keepTip=false) {
        previewReset();
        if(!keepTip){s.brush=media::pixel(s.brush)?Brush::ThinPixel:Brush::Ink;s.grain=Grain::None;}
        a.p=b.p=1.f;
        if (kind==Shape::Line) { segment(a,b,s); return; }
        if (kind==Shape::Rect) {
            Point c{a.x,b.y}, d{b.x,a.y};
            segment(a,c,s); segment(c,b,s); segment(b,d,s); segment(d,a,s); return;
        }
        float cx=(a.x+b.x)*.5f,cy=(a.y+b.y)*.5f,rx=b.x-cx,ry=b.y-cy;
        int n=clamp(int(std::sqrt(max(std::abs(rx),std::abs(ry)))*6),24,512);
        Point prev{b.x,cy};
        for (int i=1;i<=n;i++) {
            float t=i*2*pi/n;
            Point p{cx+rx*std::cos(t),cy+ry*std::sin(t)};
            segment(prev,p,s); prev=p;
        }
    }
    // Match the visible picture so lines on other layers can contain the fill.
    void fill(int x, int y, Style s) {
        if (x<0 || y<0 || x>=w || y>=h) return;
        composite(); begin();
        U seed=merged[y*w+x], ink=scale(0xff000000|s.color,s.alpha);
        vector<uint8_t> seen(count(),0);
        vector<int> stack{y*w+x};
        auto accepts=[&](int i) {
            if (seen[i]) return false;
            U c=merged[i];
            if (c==seed) return true;
            for (int shift=0;shift<32;shift+=8)
                if (std::abs(int((seed>>shift)&255)-int((c>>shift)&255))>22) return false;
            return true;
        };
        while (!stack.empty()) {
            int i=stack.back(); stack.pop_back();
            if (!accepts(i)) continue;
            int row=(i/w)*w;
            while (i>row && accepts(i-1)) --i;
            bool up=false,down=false;
            while (i<row+w && accepts(i)) {
                seen[i]=1;
                U& c=current().pixels[i]; U next=current().alphaLock?tint(c,s.color,s.alpha):over(ink,c);
                if (c!=next) { capture((i-row)/tile,(row/w)/tile); c=next; }
                bool u=row>0 && accepts(i-w), d=row+w<w*h && accepts(i+w);
                if (u && !up) stack.push_back(i-w);
                if (d && !down) stack.push_back(i+w);
                up=u; down=d; ++i;
            }
        }
        commit(); dirty=all();
    }
};
} // namespace paint
