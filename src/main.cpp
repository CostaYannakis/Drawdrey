#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include "graphics.h"
#include "update.h"
#include <windowsx.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <memory>
#include <cstdio>

namespace ui {
using std::to_wstring;
enum class Tool { Brush, Erase, Fill, Pick, Shapes, Hand };
enum class Panel { None, File, New, Brushes, Color, Shapes, Layer, Help, Layers, Zoom, Settings };
enum class Cmd {
    None, Block, File, New, Open, Save, SaveAs, Export, Undo, Redo, Focus, Help, Tool,
    Brushes, Brush, Size, Opacity, Color, Swatch, SV, Hue, Shape, Shapes, Pressure,
    Add, Layer, More, Visibility, Paper, Scroll, LayerOpacity, Duplicate, Up, Down, Merge, Delete, Clear,
    ZoomOut, ZoomIn, Fit, Actual, NewSize, Close, Smooth, Mirror, Touch, Layers, Zoom, Settings,
    BrushGroup, Texture, Update
};
struct Hit {
    Cmd id=Cmd::None;
    int value=0;
    R box{};
    bool same(Cmd i,int v=0) const { return id==i && value==v; }
};
constexpr U palette[]={0x202124,0xffffff,0xe65959,0xe68c48,0xf2c557,0x79b365,0x38aa99,0x53acdd,0x466ace,0x9266cf,0xce6f9f,0x955b44};
constexpr float toolbarHeight=50;
constexpr const wchar_t* brushName[]={L"Studio pen",L"Pencil",L"Marker",L"Airbrush",L"Paintbrush",
    L"Charcoal",L"Chalk",L"Crayon",L"Oil pastel",L"Dry brush",
    L"Watercolour",L"Spray",L"Halftone",L"Crosshatch",L"Chisel pen"};
static_assert(_countof(brushName)==brushCount);
constexpr const wchar_t* shapeName[]={L"Line",L"Ellipse",L"Rectangle"};
constexpr const wchar_t* toolName[]={L"Brush",L"Eraser",L"Fill",L"Picker",L"Shapes",L"Pan"};
constexpr const wchar_t* sizes[]={L"Fit window",L"Landscape",L"Portrait",L"Square",L"Full HD",L"4K UHD"};
constexpr int dimensions[][2]={{0,0},{1600,1200},{1200,1600},{2400,2400},{1920,1080},{3840,2160}};
constexpr Icon tools[]={Icon::Pen,Icon::Eraser,Icon::Fill,Icon::Pick,Icon::Shapes,Icon::Hand};
struct App : Graphics {
    HWND hwnd=nullptr;
    ComPtr<ID2D1HwndRenderTarget> window;
    ComPtr<ID2D1Bitmap> bitmap, checker;
    std::array<ComPtr<ID2D1Bitmap>,brushCount> samples;
    std::array<U,brushCount> sampleColor{};
    std::array<ComPtr<ID2D1Bitmap>,maxLayers> thumbs;
    uint64_t thumbState=0;
    Document doc;
    files::Recovery recovery;
    updates::Client updater;
    HANDLE singleton=nullptr;
    uint64_t saved=1;
    wstring path,name=L"Untitled",notice;
    ULONGLONG noticeUntil=0,lastEdit=0;
    float dpi=1,W=1280,H=820,fit=1,zoom=1,panX=0,panY=0;
    R work{},paper{},layerCard{},menu{},svBox{},hueBox{};
    float magnification() const { return fit*zoom; }
    int first=0,rows=1;
    float toolX=0;
    ULONGLONG hoverSince=0;
    bool tooltip=false;
    bool focus=false,mirror=false,pressure=true,smooth=true,touchDraw=false;
    bool dialog=false,tracking=false,testing=false;
    Tool tool=Tool::Brush,previous=Tool::Brush;
    int brush=0,shape=0,opacity=100,eraserOpacity=100;
    float brushSize[brushCount]={12,7,36,96,30,42,38,32,54,42,96,116,74,60,38};
    float eraserSize=48;
    int groupIndex=0;
    Grain grain=Grain::None;
    U chosen=palette[0];
    float hue=.69f,saturation=.34f,value=.26f;
    Panel panel=Panel::None;
    vector<Hit> hits;
    Hit hot,drag;
    float pointerX=-1,pointerY=-1;
    enum Mode { Idle, Stroke, Shaping, Panning, Slider, Click, Picking } mode=Idle;
    bool space=false,penNear=false,penDown=false,hoverCanvas=false;
    bool reverse=false;
    int pointer=-1,mouseButton=0,layerStart=0;
    std::map<U,P> contacts;
    Point start,last,raw;
    Style activeStyle;
    float originX=0,originY=0;
    ULONGLONG penTime=0,lastFrame=0;
    bool modified() const { return saved!=doc.state; }
    float& diameter() { return tool==Tool::Erase?eraserSize:brushSize[brush]; }
    int& strength() { return tool==Tool::Erase?eraserOpacity:opacity; }
    void repaint() { if(hwnd) InvalidateRect(hwnd,nullptr,FALSE); }
    void toast(wstring message) {
        notice=std::move(message); noticeUntil=GetTickCount64()+2300; repaint();
    }
    void title() {
        if (!hwnd) return;
        wstring titleText=(modified()?L"•  ":L"")+name+L"  —  Drawdrey";
        SetWindowTextW(hwnd,titleText.c_str());
    }
    void changed() {
        lastEdit=GetTickCount64(); title(); repaint();
    }
    void setColor(U c) {
        chosen=c;
        float r=((c>>16)&255)/255.f,g=((c>>8)&255)/255.f,b=(c&255)/255.f;
        float high=max({r,g,b}),diff=high-min({r,g,b});
        if (diff>0) {
            float h=high==r?(g-b)/diff:high==g?2+(b-r)/diff:4+(r-g)/diff;
            hue=(h<0?h+6:h)/6;
        }
        saturation=high==0?0:diff/high; value=high;
    }
    void setTool(Tool t) {
        if (t==Tool::Pick && tool!=Tool::Pick)
            previous=(tool==Tool::Fill || tool==Tool::Shapes)?tool:Tool::Brush;
        tool=t;
    }
    void colorMode() {
        if (tool==Tool::Erase || tool==Tool::Hand || tool==Tool::Pick) setTool(Tool::Brush);
    }
    void discardGraphics() {
        attach(nullptr); window.Reset(); bitmap.Reset();checker.Reset();
        for (auto& s:samples) s.Reset();
        for (auto& t:thumbs) t.Reset();
        thumbState=0;
    }
    R viewport(bool full) const {
        return full ? rect(0,0,W,H) : R{12,toolbarHeight+12,W-12,H-12};
    }
    std::pair<int,int> pageSize(int i) const {
        if(i>0)return {dimensions[i][0],dimensions[i][1]};
        R area=viewport(false);
        float ratio=2560.f/max(width(area),height(area));
        return {max(1,ir(width(area)*ratio)),max(1,ir(height(area)*ratio))};
    }
    void newPage(int index=0) {
        auto [w,h]=pageSize(index);
        replace(Picture::blank(w,h));
    }
    void layout() {
        toolX=std::floor(W*.5f)-206;
        rows=clamp(int((H-216)/56),1,maxLayers);
        int show=min(rows,int(doc.layers.size()));
        first=clamp(first,0,max(0,int(doc.layers.size())-rows));
        layerCard=rect(W-244,58,234,106.f+56*show+(int(doc.layers.size())>rows?34:0));
        work=viewport(focus);
        fit=min(width(work)/doc.w,height(work)/doc.h);
        float w=doc.w*magnification(),h=doc.h*magnification();
        panX=clamp(panX,-(w+width(work))*.5f+min(60.f,w*.5f), (w+width(work))*.5f-min(60.f,w*.5f));
        panY=clamp(panY,-(h+height(work))*.5f+min(60.f,h*.5f), (h+height(work))*.5f-min(60.f,h*.5f));
        paper=rect(mx(work)-w*.5f+panX,my(work)-h*.5f+panY,w,h);
    }
    void view(float z,float x,float y) {
        float old=zoom;
        zoom=clamp(z,.18f,max(16.f,8.f/fit));
        panX=x-mx(work)-(x-mx(work)-panX)*(zoom/old);
        panY=y-my(work)-(y-my(work)-panY)*(zoom/old);
        layout(); repaint();
    }
    void center() { zoom=1; panX=panY=0; layout(); repaint(); }
    Point local(float x,float y,float p=1) const {
        return {(x-paper.left)/magnification(),(y-paper.top)/magnification(),p};
    }
    void reveal() {
        int i=int(doc.layers.size())-1-doc.active;
        first=clamp(first,max(0,i-rows+1),i);
    }
    void replace(Picture p,wstring file=L"",wstring label=L"Untitled",bool unsaved=false) {
        Document next;
        next.reset(std::move(p)); doc=std::move(next);
        path=std::move(file); name=std::move(label); saved=unsaved?0:doc.state;
        thumbState=0; bitmap.Reset(); panel=Panel::None;
        focus=false; first=0; mirror=false; setTool(Tool::Brush);
        center(); reveal(); changed();
    }
    void hit(Cmd id,R r,int v=0) { hits.push_back({id,v,r}); }
    Hit target(float x,float y) const {
        for (auto i=hits.rbegin();i!=hits.rend();++i) if (inside(i->box,x,y)) return *i;
        return {};
    }
    void button(Cmd id,R r,Icon glyph,int index=0,bool enabled=true,U c=ink,float sz=22) {
        if (enabled) {
            hit(id,r,index);
            if (hot.same(id,index)) fill(inset(r,2),hoverBG,6);
        }
        icon(glyph,mx(r),my(r),sz,enabled?c:0x64666b,1.65f);
    }
    void pane(R r,float rad=9) { card(r,rad); hit(Cmd::Block,r); }
    void drawPicture();
    void header();
    void hint();
    void layers();
    void popup();
    void scene();
    void drawWindow();
    void sample(R r,int type,U tint);
    void thumbnail(R r,int index);
    void slider(float x,float y,float w,Cmd id,const wstring& label,const wstring& number,float t);
    void action(Hit h);
    void adjust(float x,float y);
    void down(float x,float y,float pressureValue,bool eraser=false,int button=1);
    void move(float x,float y,float pressureValue);
    void up(float x,float y,bool cancel=false);
    void segment(Point p,Point q);
    void pick(float x,float y);
    void touch(UINT msg,U id,float x,float y);
    void key(WPARAM code);
    void tick();
    void checkUpdate();
    void pollUpdates();
    bool save(bool saveAs=false,bool exporting=false);
    bool confirm();
    void open(wstring chosenPath=L"");
    LRESULT message(UINT msg,WPARAM w,LPARAM l);
    void renderTest(const wstring&,int,int);
    void runTests(const wstring&);
};
#include "studio.h"
#include "input.h"
#include "window.h"
#include "../tests/smoke.h"
} // namespace ui

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR,int show) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED))) return 1;
    int result=0;
    int argc=0;
    auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    bool checkRelease=argc>1 && !wcscmp(argv[1],L"--verify-release");
    bool testing=checkRelease || (argc>1 && !wcscmp(argv[1],L"--self-test"));
    try {
        files::setup();
        ui::App app; app.init(); app.testing=testing;
        app.setColor(ui::palette[0]);
        if(checkRelease) {
            if(argc==4) {
                auto metadata=updates::verify(updates::read(argv[2],104));
                updates::verifyExe(updates::read(argv[3],updates::limit),metadata);
            } else if(argc==2) {
                auto metadata=updates::verify(updates::fetch(0,app.updater.stop));
                updates::verifyExe(updates::fetch(metadata.build,app.updater.stop),metadata);
            } else result=1;
        } else if (testing) app.runTests(argc>2?argv[2]:L"tests\\output");
        else result=ui::run(app,instance,show,argc>1?argv[1]:L"");
    } catch (const std::exception& err) {
        if (testing) { FILE* f=nullptr; _wfopen_s(&f,L".build\\test-error.txt",L"w"); if (f) { fprintf(f,"%s\n",err.what()); fclose(f); } }
        else MessageBoxA(nullptr,err.what(),"Drawdrey",MB_ICONERROR);
        result=2;
    }
    files::codec.Reset(); LocalFree(argv); CoUninitialize(); return result;
}
