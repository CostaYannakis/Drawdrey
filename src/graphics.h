#pragma once
#include "files.h"
#include <d2d1.h>
#include <dwrite.h>
#include <map>
namespace ui {
using namespace paint;
using namespace D2D1;
using files::hr;
using P=D2D1_POINT_2F;
using R=D2D1_RECT_F;
inline R rect(float x,float y,float w,float h) { return {x,y,x+w,y+h}; }
inline float width(R r) { return r.right-r.left; }
inline float height(R r) { return r.bottom-r.top; }
inline float mx(R r) { return (r.left+r.right)*.5f; }
inline float my(R r) { return (r.top+r.bottom)*.5f; }
inline R inset(R r,float d) { return {r.left+d,r.top+d,r.right-d,r.bottom-d}; }
inline bool inside(R r,float x,float y) { return x>=r.left && x<r.right && y>=r.top && y<r.bottom; }
constexpr U ink=0xf0f1f3, secondary=0xb5b9bf, faint=0x93979f, highlight=0x7ed6c5, accent=0x99ead9,
            surface=0x242629, chrome=0x1a1b1e, soft=0x2b4644, border=0x414449, white=0xffffff,
            hoverBG=0x36383d, red=0xff8787;
inline U hsv(float h,float s,float v) {
    auto channel=[&](float offset) {
        float k=std::fmod(h*6.f+offset,6.f);
        return U(ir(255*v*(1-s*clamp(min(k,4-k),0.f,1.f))));
    };
    return channel(5)<<16|channel(3)<<8|channel(1);
}
enum class Icon {
    Pen, Smudge, Eraser, Fill, Pick, Shapes, Hand, Undo, Redo, Save, Export, NewFile, Open, Focus,
    Close, Back, Chevron, Layers, Plus, Minus, Fit, Eye, Hidden, Dots, Up, Down, Copy, Delete,
    Merge, Help, Info, Check, Line, Oval, Rect, Trash, Size, Opacity, Clear, Arrow, Select, Grid, Photo, Search, Empty
};
enum Align { Left, Center, Right };
struct Graphics {
    ComPtr<ID2D1Factory> factory;
    ComPtr<IDWriteFactory> fonts;
    ComPtr<ID2D1RenderTarget> rt;
    ComPtr<ID2D1SolidColorBrush> pen;
    ComPtr<ID2D1StrokeStyle> round;
    std::map<int,ComPtr<IDWriteTextFormat>> formats;
    void init() {
        hr(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()));
        hr(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),&fonts));
        auto st=StrokeStyleProperties(D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,D2D1_LINE_JOIN_ROUND);
        hr(factory->CreateStrokeStyle(st,nullptr,0,&round));
    }
    void attach(ID2D1RenderTarget* target) {
        pen.Reset(); rt=target;
        if (rt) {
            hr(rt->CreateSolidColorBrush(ColorF(0),&pen));
            rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        }
    }
    ID2D1SolidColorBrush* color(U c,float alpha=1) {
        pen->SetColor(ColorF(c,alpha)); return pen.Get();
    }
    void fill(R r,U c,float rad=0,float opacity=1) {
        if (rad>0) rt->FillRoundedRectangle(RoundedRect(r,rad,rad),color(c,opacity));
        else rt->FillRectangle(r,color(c,opacity));
    }
    void edge(R r,U c,float rad=0,float weight=1,float a=1) {
        rt->DrawRoundedRectangle(RoundedRect(r,rad,rad),color(c,a),weight,round.Get());
    }
    void dot(float x,float y,float radius,U c,float a=1) {
        rt->FillEllipse(Ellipse({x,y},radius,radius),color(c,a));
    }
    void ring(float x,float y,float radius,U c,float weight=1,float a=1) {
        rt->DrawEllipse(Ellipse({x,y},radius,radius),color(c,a),weight);
    }
    void line(float x,float y,float u,float v,U c,float weight=1,float a=1) {
        rt->DrawLine({x,y},{u,v},color(c,a),weight,round.Get());
    }
    void shadow(R r,float rad,float amount=1) {
        r.top+=4; r.bottom+=4;
        for (int i=11;i>=1;--i)
            fill(inset(r,-float(i)),0x000000,rad+i,.006f*(12-i)*amount);
    }
    void card(R r,float rad=19) {
        shadow(r,rad,.75f); fill(r,surface,rad); edge(r,border,rad);
    }
    void text(const wstring& str,R r,int size,U c=ink,int weight=500,Align align=Left,bool brand=false) {
        int key=(brand?1000000:0)+size*1000+weight;
        auto& f=formats[key];
        if (!f) {
            hr(fonts->CreateTextFormat(brand?L"Trebuchet MS":L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT(weight),
                DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,float(size),L"en-us",&f));
            f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            ComPtr<IDWriteInlineObject> ellipsis;
            fonts->CreateEllipsisTrimmingSign(f.Get(),&ellipsis);
            DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER,0,0};
            f->SetTrimming(&trim,ellipsis.Get());
        }
        f->SetTextAlignment(align==Left?DWRITE_TEXT_ALIGNMENT_LEADING:align==Right?DWRITE_TEXT_ALIGNMENT_TRAILING:DWRITE_TEXT_ALIGNMENT_CENTER);
        rt->DrawTextW(str.c_str(),U(str.size()),f.Get(),r,color(c),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
    void gradient(R r,U a,U b,bool vertical=false,float alpha=1) {
        D2D1_GRADIENT_STOP stops[]={{0,ColorF(a,alpha)},{1,ColorF(b)}};
        ComPtr<ID2D1GradientStopCollection> collection;
        hr(rt->CreateGradientStopCollection(stops,2,&collection));
        ComPtr<ID2D1LinearGradientBrush> brush;
        hr(rt->CreateLinearGradientBrush(LinearGradientBrushProperties({r.left,r.top},
            vertical?P{r.left,r.bottom}:P{r.right,r.top}),collection.Get(),&brush));
        rt->FillRectangle(r,brush.Get());
    }
    // Icon paths are defined in a 24-unit square.
    void icon(Icon id,float x,float y,float size=24,U c=ink,float sw=1.85f) {
        float k=size/24;
        D2D1_MATRIX_3X2_F old; rt->GetTransform(&old);
        rt->SetTransform(Matrix3x2F::Scale(k,k)*Matrix3x2F::Translation(x-size/2,y-size/2)*old);
        auto l=[&](float a,float b,float d,float e) { line(a,b,d,e,c,sw); };
        auto path=[&](std::initializer_list<P> list,bool closed=false,bool solid=false) {
            ComPtr<ID2D1PathGeometry> geom; hr(factory->CreatePathGeometry(&geom));
            ComPtr<ID2D1GeometrySink> sink; hr(geom->Open(&sink));
            auto p=list.begin();
            sink->BeginFigure(*p++,D2D1_FIGURE_BEGIN_FILLED);
            while (p<list.end()) {
                if (p->x==-99 && list.end()-p>=4) {
                    sink->AddBezier(BezierSegment(p[1],p[2],p[3])); p+=4;
                } else sink->AddLine(*p++);
            }
            sink->EndFigure(closed?D2D1_FIGURE_END_CLOSED:D2D1_FIGURE_END_OPEN);
            hr(sink->Close());
            if (solid) rt->FillGeometry(geom.Get(),color(c));
            else rt->DrawGeometry(geom.Get(),color(c),sw,round.Get());
        };
        const P C{-99,0};
        switch(id) {
        case Icon::Select:
            path({{3,2},{20,10},{13,12},{19,19},{16,22},{10,15},{7,21}},true);break;
        case Icon::Grid:
            edge(rect(3,3,18,18),c,2,sw);
            l(9,3,9,21);l(15,3,15,21);l(3,9,21,9);l(3,15,21,15);break;
        case Icon::Pen:
            path({{10,12},C,{13,8},{19,1},{21,3},C,{23,5},{16,11},{12,14}},true);
            path({{11.9f,14},C,{13,21},{5,21},{2,20},C,{6,18},{3,11},{10,12}},true,true); break;
        case Icon::Smudge:
            path({{4,16},{11,4},C,{13,1},{16,3},{15,5},{12,10},{14,9},{16,10},{18,11},{20,13},
                  C,{21,15},{16,21},{13,21},{8,21},C,{4,21},{2,19},{2,18},{2,14},C,{2,12},{5,12},{5,14}},true);
            l(14,10,12,13);l(17,11,15,14);break;
        case Icon::Eraser:
            path({{3,13},{13,3},C,{14,2},{15,2},{16,3},{21,8},C,{22,9},{22,10},{21,11},
                {12,20},{7,20},{3,16},C,{2,15},{2,14},{3,13}},true);
            l(8,8,16,16);l(11,20,22,20);break;
        case Icon::Fill:
            path({{2,12},{11,3},{20,12},{11,21},C,{10,22},{9,22},{8,21},{2,15},C,{1,14},{1,13},{2,12}},true);
            l(4,2,11,9);l(2,13,19,13);path({{21,15},C,{27,22},{15,22},{21,15}},true,true);break;
        case Icon::Pick:
            path({{11,8},{4,15},{3,21},{9,20},{16,13}}); l(9,6,18,15);
            path({{11,8},{16,3},C,{19,0},{24,5},{21,8},{16,13}},true,true);break;
        case Icon::Shapes:
            edge(rect(3,3,12,12),c,2,sw);dot(15.7f,15.7f,6.3f,chrome);ring(15.7f,15.7f,6.3f,c,sw);break;
        case Icon::Hand:
            path({{7,12},{7,6},C,{7,3},{10.5f,3},{10.5f,6},{10.5f,11},{10.5f,3.8f},C,{10.5f,1},{14,1},{14,4},
                {14,11},{14,5},C,{14,2},{17.5f,2},{17.5f,5},{17.5f,12},{17.5f,8},C,{17.5f,5.5f},{21,5.5f},{21,8},
                {21,14},C,{21,23},{11,24},{7,19},{2.5f,13},C,{.5f,10},{3.5f,9},{5,10.5f},{7,12.5f}},true);break;
        case Icon::Undo:case Icon::Redo:
            if(id==Icon::Redo)rt->SetTransform(Matrix3x2F::Scale(-k,k)*Matrix3x2F::Translation(x+size/2,y-size/2)*old);
            path({{9,4},{3,10},{9,16}});path({{3,10},{14,10},C,{19,10},{21,13},{21,19}});break;
        case Icon::Save:
            path({{3,5},C,{3,4},{4,3},{5,3},{16,3},{21,8},{21,19},C,{21,20},{20,21},{19,21},{5,21},
                C,{4,21},{3,20},{3,19}},true);path({{8,3},{8,9},{15,9},{15,3}});path({{7,21},{7,14},{17,14},{17,21}});break;
        case Icon::Export:l(12,3,12,15);path({{7,10},{12,15},{17,10}});path({{3,14},{3,20},{21,20},{21,14}});break;
        case Icon::NewFile:
            path({{5,2},{14,2},{19,7},{19,22},{5,22}},true);l(12,10,12,17);l(8.5f,13.5f,15.5f,13.5f);break;
        case Icon::Open:path({{2,19},{2,5},{9,5},{12,8},{20,8},{20,11}});path({{2,19},{5,11},{22,11},{19,19}},true);break;
        case Icon::Focus:
            path({{3,9},{3,3},{9,3}});path({{3,15},{3,21},{9,21}});path({{15,3},{21,3},{21,9}});path({{15,21},{21,21},{21,15}});break;
        case Icon::Close:l(5,5,19,19);l(19,5,5,19);break;
        case Icon::Back:path({{15,5},{8,12},{15,19}});break;
        case Icon::Chevron:case Icon::Down:path({{6,9},{12,15},{18,9}});break;
        case Icon::Up:path({{6,15},{12,9},{18,15}});break;
        case Icon::Layers:path({{2,7},{12,2},{22,7},{12,12}},true);path({{2,12},{12,17},{22,12}});path({{2,17},{12,22},{22,17}});break;
        case Icon::Plus:l(12,4,12,20);[[fallthrough]];
        case Icon::Minus:l(4,12,20,12);break;
        case Icon::Fit:edge(rect(2,4,20,16),c,2,sw);edge(rect(7,8,10,8),c,1,sw);break;
        case Icon::Eye:case Icon::Hidden:
            path({{1.5f,12},C,{7,2},{17,2},{22.5f,12},C,{17,22},{7,22},{1.5f,12}},true);
            ring(12,12,3,c,sw);if(id==Icon::Hidden) {line(3,2,22,21,surface,4);l(2,3,21,22);} break;
        case Icon::Dots:for(int i:{5,12,19}) dot(float(i),12,1.7f,c);break;
        case Icon::Copy:edge(rect(8,8,13,13),c,2,sw);path({{4,16},{3,16},{3,3},{16,3},{16,4}});break;
        case Icon::Delete:case Icon::Trash:path({{5,6},{6,21},{18,21},{19,6}});l(3,6,21,6);l(9,3,15,3);l(10,10,10,17);l(14,10,14,17);break;
        case Icon::Merge:l(12,2,12,13);path({{7,8},{12,13},{17,8}});edge(rect(3,17,18,4),c,1,sw);break;
        case Icon::Help:ring(12,12,9,c,sw);path({{9,9},C,{9,5},{16,5},{15,10},C,{15,12},{12,12},{12,14}});dot(12,17,1.2f,c);break;
        case Icon::Info:ring(12,12,9,c,sw);dot(12,7.7f,1.2f,c);l(12,11,12,17);break;
        case Icon::Photo:edge(rect(2,4,20,16),c,2,sw);dot(8,9,1.65f,c);
            path({{3,17},{8,13},{11,16},{16,10},{21,15}});break;
        case Icon::Search:ring(10,10,6.8f,c,sw);l(15,15,21,21);break;
        case Icon::Check:path({{4,12},{10,18},{20,6}});break;
        case Icon::Line:l(4,20,20,4);break;
        case Icon::Oval:ring(12,12,9,c,sw);break;
        case Icon::Rect:edge(rect(3,4,18,16),c,1,sw);break;
        case Icon::Opacity: path({{12,2},C,{7,9},{5,11},{5,15},C,{5,24},{19,24},{19,15},C,{19,11},{17,9},{12,2}},true);break;
        case Icon::Clear: ring(12,12,9,c,sw);l(6,18,18,6);break;
        case Icon::Arrow: path({{9,6},{15,12},{9,18}});break;
        default:break;
        }
        rt->SetTransform(old);
    }
    void logo(float x,float y,float r) {
        ComPtr<ID2D1PathGeometry> g;hr(factory->CreatePathGeometry(&g));
        ComPtr<ID2D1GeometrySink> sink;hr(g->Open(&sink));
        auto pt=[=](float a,float b) {return P{x+(a-b*.24f)*r,y+b*r};};
        sink->BeginFigure(pt(-.72f,-.84f),D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLine(pt(0,-.84f));
        sink->AddBezier(BezierSegment(pt(1.13f,-.84f),pt(1.13f,.84f),pt(0,.84f)));
        sink->AddLine(pt(-.72f,.84f));sink->AddLine(pt(-.72f,.49f));
        sink->AddLine(pt(0,.49f));
        sink->AddBezier(BezierSegment(pt(.65f,.49f),pt(.65f,-.49f),pt(0,-.49f)));
        sink->AddLine(pt(-.72f,-.49f));sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        hr(sink->Close());rt->FillGeometry(g.Get(),color(ink));
        g.Reset();sink.Reset();hr(factory->CreatePathGeometry(&g));hr(g->Open(&sink));
        sink->BeginFigure(pt(-.72f,.35f),D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLine(pt(-.72f,-.35f));sink->AddLine(pt(-.34f,-.35f));sink->AddLine(pt(-.34f,.06f));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);hr(sink->Close());rt->FillGeometry(g.Get(),color(highlight));
    }
};
} // namespace ui
