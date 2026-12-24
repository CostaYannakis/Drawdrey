#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include "graphics.h"
#include "selection.h"
#include "update.h"
#include "installation.h"
#include "image-search.h"
#include <windowsx.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <memory>
#include <cstdio>

namespace ui {
using std::to_wstring;
#include "stabiliser.h"
enum class Tool { Brush, Erase, Fill, Pick, Shapes, Hand, Smudge };
enum class Panel { None, File, New, Brushes, Color, Shapes, Layer, Help, About, Layers, Zoom, Settings, BlendList, Guides };
enum class Cmd {
    None, Block, File, New, Open, Save, SaveAs, Export, Undo, Redo, Focus, Help, Tool,
    Brushes, Brush, Size, Opacity, Color, Swatch, SV, Hue, Shape, Shapes, Pressure,
    Add, Layer, More, Visibility, Paper, Scroll, LayerOpacity, Duplicate, Up, Down, Merge, Delete, Clear,
    ZoomOut, ZoomIn, Fit, Actual, NewSize, Close, Stabilise, Mirror, Touch, Layers, Zoom, Settings,
    Collection, BrushGroup, Texture, Update, Recent, AlphaLock, SwapSide, Hold, SideSize, SideOpacity,
    Insert, Select, SelectKind, Reselect, Apply, Cancel, FlipX, FlipY, Turn, CopyArea, RemoveArea,
    BlendList, BlendMode, Clip, Guides, Grid, PixelGrid, Response, About, Project, GetInstaller,
    Reference, RefEdit, RefSearch, RefWeb, RefFile, RefPaste, RefPin, RefBrowse, RefClear,
    RefFit, RefZoom, RefPan, RefResize, RefSource, RefWiki, RefBack
};
struct Hit {
    Cmd id=Cmd::None;
    int value=0;
    R box{};
    bool same(Cmd i,int v=0) const { return id==i && value==v; }
};
constexpr U palette[]={0x202124,0xffffff,0xe65959,0xe68c48,0xf2c557,0x79b365,0x38aa99,0x53acdd,0x466ace,0x9266cf,0xce6f9f,0x955b44};
constexpr float toolbarHeight=50;
constexpr const wchar_t* blendNames[]={L"Normal",L"Multiply",L"Screen",L"Overlay",L"Darken",L"Lighten",L"Add",L"Difference"};
static_assert(_countof(blendNames)==int(Blend::Count));
constexpr const wchar_t* guideNames[]={L"Off",L"Vertical",L"Horizontal",L"Quadrant",L"Radial"};
constexpr const wchar_t* shapeName[]={L"Line",L"Ellipse",L"Rectangle"};
constexpr const wchar_t* toolName[]={L"Brush",L"Eraser",L"Fill",L"Picker",L"Shapes",L"Pan",L"Smudge"};
constexpr const wchar_t* sizes[]={L"Fit window",L"Landscape",L"Portrait",L"Square",L"Full HD",L"4K UHD"};
constexpr int dimensions[][2]={{0,0},{1600,1200},{1200,1600},{2400,2400},{1920,1080},{3840,2160},
    {32,32},{64,64},{128,128},{256,256},{300,300}};
constexpr Icon tools[]={Icon::Pen,Icon::Eraser,Icon::Fill,Icon::Pick,Icon::Shapes,Icon::Hand,Icon::Smudge};
struct App : Graphics {
    HWND hwnd=nullptr;
    ComPtr<ID2D1HwndRenderTarget> window;
    ComPtr<ID2D1Bitmap> bitmap, checker, wheel, disc;
    float discHue=-1;
    std::array<ComPtr<ID2D1Bitmap>,brushCount> samples;
    std::array<U,brushCount> sampleColor{};
    std::array<ComPtr<ID2D1Bitmap>,maxLayers> thumbs;
    uint64_t thumbState=0;
    Document doc;
    ReferencePane ref;
    std::shared_ptr<references::GoogleImages> web;
    Selection area;
    files::Recovery recovery;
    updates::Client updater;
    HANDLE singleton=nullptr;
    uint64_t saved=1;
    wstring path,name=L"Untitled",notice;
    ULONGLONG noticeUntil=0,lastEdit=0;
    float dpi=1,W=1280,H=820,fit=1,zoom=1,panX=0,panY=0,rotation=0;
    R work{},paper{},layerCard{},menu{},svBox{},hueBox{};
    float magnification() const { return fit*zoom; }
    int first=0,rows=1;
    float toolX=0;
    ULONGLONG hoverSince=0;
    bool tooltip=false;
    bool rightSide=false,holdGestures=true;
    int mirror=0;
    bool grid=false,pixelGrid=false;
    bool focus=false,pressure=true,touchDraw=false;
    int stabilisation=45,oldStabilisation=45;
    Stabiliser stabiliser;
    bool dialog=false,tracking=false,testing=false,installedCopy=false;
    Tool tool=Tool::Brush,previous=Tool::Brush;
    int response=2;
    float force(float p) const {
        if(!pressure)return 1.f;
        p=media::sat(p);
        return response==1?std::sqrt(p):response==3?p*p:p;
    }
    int brush=0,shape=0,opacity=100,eraserOpacity=100;
    std::array<float,brushCount> brushSize=[](){
        std::array<float,brushCount> result{};
        for(int i=0;i<brushCount;++i)result[i]=brushInfo[i].diameter;
        return result;
    }();
    float eraserSize=48,smudgeSize=84;
    int pixelEraser=pixelStart;
    float pixelEraseSize=1;
    int smudgeOpacity=74,eraserTip=0,smudgeTip=int(Brush::Air);
    Grain eraserGrain=Grain::None,smudgeGrain=Grain::None;
    vector<U> recent;
    U pickStart=0;
    int groupIndex=0;
    Grain grain=Grain::None;
    U chosen=palette[0];
    float hue=.69f,saturation=.34f,value=.26f;
    Panel panel=Panel::None;
    vector<Hit> hits;
    size_t baseHits=0;
    Hit hot,drag;
    float pointerX=-1,pointerY=-1;
    enum Mode { Idle, Stroke, Shaping, Panning, Slider, Click, Picking, Dropping, Filling, Snapped, Selecting, Moving,
                PanReference, SizeReference } mode=Idle;
    bool space=false,penNear=false,penDown=false,hoverCanvas=false;
    bool reverse=false;
    int pointer=-1,mouseButton=0,layerStart=0;
    std::map<U,P> contacts;
    ULONGLONG touchStart=0,stillSince=0;
    int fingers=0;
    bool canTap=false;
    float initialZoom=1,initialX=0,initialY=0,initialRotation=0,twist=0;
    std::map<U,P> touchOrigins;
    Point start,last,raw,anchor,snapA,snapB,snapEnd;
    vector<Point> strokePath,taperPath;
    bool tapering=false;
    void finishTaper();
    void inkTo(Point p,bool finish);
    Shape snapped=Shape::Line;
    Style activeStyle;
    float originX=0,originY=0;
    ULONGLONG penTime=0,lastFrame=0;
    bool modified() const { return saved!=doc.state; }
    bool pixelArt() const {return brush>=pixelStart;}
    float& eraseSize() {return pixelArt()?pixelEraseSize:eraserSize;}
    int& eraseTip() {return pixelArt()?pixelEraser:eraserTip;}
    float& diameter() { return tool==Tool::Erase?eraseSize():tool==Tool::Smudge?smudgeSize:brushSize[brush]; }
    int& strength() { return tool==Tool::Erase?eraserOpacity:tool==Tool::Smudge?smudgeOpacity:opacity; }
    int& tip() { return tool==Tool::Erase?eraseTip():tool==Tool::Smudge?smudgeTip:brush; }
    Grain& texture() { return tool==Tool::Erase?eraserGrain:tool==Tool::Smudge?smudgeGrain:grain; }
    bool usesTip() const { return tool==Tool::Brush || tool==Tool::Erase || tool==Tool::Smudge; }
    void remember(U c) {
        recent.erase(std::remove(recent.begin(),recent.end(),c),recent.end());
        recent.insert(recent.begin(),c);
        if(recent.size()>6)recent.pop_back();
    }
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
        if (tool==Tool::Erase || tool==Tool::Smudge || tool==Tool::Hand || tool==Tool::Pick) setTool(Tool::Brush);
    }
    void discardGraphics() {
        ref.discard();
        attach(nullptr); window.Reset(); bitmap.Reset();checker.Reset();wheel.Reset();disc.Reset();
        for (auto& s:samples) s.Reset();
        for (auto& t:thumbs) t.Reset();
        thumbState=0;
    }
    float dockWidth() const {return ref.open && !focus?clamp(W*ref.fraction,278.f,W*.46f):0.f;}
    bool inDock(float x,float y) const {return dockWidth()>0 && x>=W-dockWidth() && y>=toolbarHeight;}
    R viewport(bool full) const {return full?rect(0,0,W,H):R{12,toolbarHeight+12,W-12-dockWidth(),H-12};}
    std::pair<int,int> pageSize(int i) const {
        if(i>0)return {dimensions[i][0],dimensions[i][1]};
        R bounds={12,toolbarHeight+12,W-12,H-12};
        float ratio=2560.f/max(width(bounds),height(bounds));
        return {max(1,ir(width(bounds)*ratio)),max(1,ir(height(bounds)*ratio))};
    }
    void newPage(int index=0) {
        auto [w,h]=pageSize(index);
        replace(Picture::blank(w,h));
    }
    void layout() {
        toolX=W-236;
        rows=clamp(int((H-216)/56),1,maxLayers);
        int show=min(rows,int(doc.layers.size()));
        first=clamp(first,0,max(0,int(doc.layers.size())-rows));
        layerCard=rect(W-244,58,234,106.f+56*show+(int(doc.layers.size())>rows?34:0));
        work=viewport(focus);
        fit=min(width(work)/doc.w,height(work)/doc.h);
        float w=doc.w*magnification(),h=doc.h*magnification();
        float c=std::abs(std::cos(rotation)),s=std::abs(std::sin(rotation));
        float limitX=(w*c+h*s+width(work))*.5f-min(60.f,w*.5f);
        float limitY=(h*c+w*s+height(work))*.5f-min(60.f,h*.5f);
        panX=clamp(panX,-limitX,limitX);
        panY=clamp(panY,-limitY,limitY);
        paper=rect(mx(work)-w*.5f+panX,my(work)-h*.5f+panY,w,h);
    }
    void view(float z,float x,float y,float turn=0) {
        float old=zoom;
        zoom=clamp(z,min(.18f,1.f/(dpi*fit)),max(16.f,(pixelArt()?64.f:8.f)/fit));
        float dx=x-mx(work)-panX,dy=y-my(work)-panY;
        float c=std::cos(turn),s=std::sin(turn);
        rotation=std::remainder(rotation+turn,2*pi);
        panX=x-mx(work)-(c*dx-s*dy)*(zoom/old);
        panY=y-my(work)-(s*dx+c*dy)*(zoom/old);
        layout(); repaint();
    }
    void center() { zoom=1; rotation=panX=panY=0; layout(); repaint(); }
    Point local(float x,float y,float p=1) const {
        if(!rotation)return {(x-paper.left)/magnification(),(y-paper.top)/magnification(),p};
        float dx=x-mx(paper),dy=y-my(paper),c=std::cos(rotation),s=std::sin(rotation);
        return {doc.w*.5f+(c*dx+s*dy)/magnification(),doc.h*.5f+(c*dy-s*dx)/magnification(),p};
    }
    bool onPaper(float x,float y) const {
        if(inDock(x,y))return false;
        auto q=local(x,y);
        return q.x>=0 && q.y>=0 && q.x<doc.w && q.y<doc.h;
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
        focus=false; first=0; mirror=0;grid=false;area=Selection{}; setTool(Tool::Brush);
        pixelGrid=max(doc.w,doc.h)<=300;
        if(pixelGrid) {
            brush=pixelStart;brushSize[brush]=1;opacity=100;
            pixelEraser=pixelStart;pixelEraseSize=1;
        } else if(pixelArt())brush=0;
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
    void drawReference();
    void drawImageSearch();
    void exitImageSearch();
    void editReference();
    void positionEdit();
    void refAction(Cmd id,int i);
    void toggleReference(bool show);
    void loadReference(wstring file=L"",bool paste=false);
    void header();
    void sidebar();
    void guides();
    void selectionBar();
    void selectionOutline();
    void selectAction(Cmd id,int index);
    void insertImage(wstring file=L"");
    void selectDown(Point p);
    void selectMove(Point p);
    void selectUp(Point p,bool cancel);
    void colourWheel();
    void feedback();
    void holdStroke();
    void drawSnap(Point end);
    void drop(float x,float y);
    void hint();
    void layers();
    void popup();
    void scene();
    void drawWindow();
    void sample(R r,int type,U tint);
    void thumbnail(R r,int index);
    void slider(float x,float y,float w,Cmd id,const wstring& label,const wstring& number,float t);
    void preferences(bool write,const wstring& file);
    void action(Hit h);
    void adjust(float x,float y);
    void down(float x,float y,float pressureValue,bool eraser=false,int button=1,P tilt={});
    void move(float x,float y,float pressureValue,P tilt={});
    void up(float x,float y,bool cancel=false);
    void segment(Point p,Point q);
    void pick(float x,float y);
    void touch(UINT msg,U id,float x,float y);
    void key(WPARAM code);
    void tick();
    void checkUpdate();
    void pollUpdates();
    bool save(bool saveAs=false,bool exporting=false,int exportScale=1);
    bool confirm();
    void open(wstring chosenPath=L"");
    LRESULT message(UINT msg,WPARAM w,LPARAM l);
    void renderTest(const wstring&,int,int);
    void runTests(const wstring&);
};
#include "controls.h"
#include "reference-panel.h"
#include "transform.h"
#include "studio.h"
#include "gestures.h"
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
        bool installed=!testing && installation::synchronize(updates::executable());
        if(argc>1 && !wcscmp(argv[1],L"--version")) {
            int code=installation::printVersion(installed);
            LocalFree(argv); CoUninitialize(); return code;
        }
        files::setup();
        ui::App app; app.init(); app.testing=testing;
        app.installedCopy=installed;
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
