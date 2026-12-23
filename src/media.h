#pragma once
// Brush definitions and continuous tip profiles, included inside namespace paint.
enum class Brush { Ink, Pencil, Marker, Air, Paint, Charcoal, Chalk, Crayon, Pastel, Dry,
                   Wash, Spray, Dots, Hatch, Chisel,
                   GPen, Liner, Cel, Hair, Blush,
                   Gloss, Shine, Lip, Glass, Silk,
                   Light, Glow, Star, Dust, Bokeh,
                   Gouache, Oil, Acrylic, Fan, Cloud,
                   HB, Graphite, Conte, Felt, Sumi,
                   Jelly, Syrup, ClearGel, Pearl, DewDrop,
                   JellyLiner, SoftSketch, SugarPencil, Lash, Detail,
                   Solid, DewPaint, Cream, TintWash, Puddle,
                   AirBlush, Velvet, Melt, Veil, Rim,
                   WetShine, LipGlints, EyeLight, GlossComb, Satin,
                   Sugar, Crumbs, Hearts, Bubbles, Gems,
                   ThinPixel, MediumPixel, BigPixel,
                   BigScatter, SmallScatter, DenseScatter, RoundScatter,
                   Leaf, Foliage, Flower, Sparkle, Count };
constexpr int brushCount=int(Brush::Count),groupSize=5;
constexpr int jellyStart=int(Brush::Jelly),jellyGroup=jellyStart/groupSize;
constexpr int pixelStart=int(Brush::ThinPixel),pixelGroup=pixelStart/groupSize;
constexpr int groupOf(int tip) {
    if(tip<pixelStart)return tip/groupSize;
    return pixelGroup+(tip>=int(Brush::BigScatter))+(tip>=int(Brush::Leaf));
}
constexpr int firstTip(int group) {
    if(group<=pixelGroup)return group*groupSize;
    return group==pixelGroup+1?int(Brush::BigScatter):group==pixelGroup+2?int(Brush::Leaf):brushCount;
}
constexpr int collection(int group) {return group<pixelGroup?(group<jellyGroup?0:1):2;}
constexpr int collectionStart[]={0,jellyGroup,pixelGroup,pixelGroup+3};
struct BrushInfo {
    const wchar_t* name;
    float diameter,preview;
};
constexpr BrushInfo brushInfo[]={
    {L"Studio pen",12,25},{L"Pencil",7,17},{L"Marker",36,37},{L"Airbrush",96,52},{L"Paintbrush",30,30},
    {L"Charcoal",42,36},{L"Chalk",38,41},{L"Crayon",32,32},{L"Oil pastel",54,36},{L"Dry brush",42,36},
    {L"Watercolour",96,48},{L"Spray",116,55},{L"Halftone",74,47},{L"Crosshatch",60,44},{L"Chisel pen",38,39},
    {L"G-pen",17,23},{L"Manga liner",6,12},{L"Cel shade",48,42},{L"Hair strands",30,42},{L"Soft blush",104,63},
    {L"Glossy ink",44,39},{L"Hair shine",46,46},{L"Lip gloss",32,37},{L"Glass",68,49},{L"Silk ribbon",48,43},
    {L"Light pen",32,47},{L"Soft glow",108,64},{L"Star glints",60,51},{L"Fairy dust",90,63},{L"Bokeh",82,47},
    {L"Gouache",46,40},{L"Oil bristle",48,46},{L"Wet acrylic",42,40},{L"Fan brush",66,48},{L"Cloud wash",120,59},
    {L"HB pencil",8,18},{L"6B graphite",21,31},{L"Conté",31,33},{L"Felt tip",20,27},{L"Sumi brush",34,41},
    {L"Jelly gloss",74,58},{L"Syrup",54,48},{L"Clear gel",80,57},{L"Pearl cream",62,53},{L"Dew drops",66,56},
    {L"Jelly liner",14,24},{L"Soft sketch",10,21},{L"Sugar pencil",18,32},{L"Lash flick",18,31},{L"Detail nib",5,11},
    {L"Solid fill",58,44},{L"Dewy paint",72,53},{L"Soft cream",46,46},{L"Tint wash",95,58},{L"Puddle wash",102,45},
    {L"Air blush",122,70},{L"Velvet shade",85,55},{L"Colour melt",78,56},{L"Milk veil",110,62},{L"Rim light",36,43},
    {L"Wet shine",17,32},{L"Lip glints",32,41},{L"Eye lights",42,46},{L"Gloss comb",42,44},{L"Satin glow",57,52},
    {L"Sugar dust",90,61},{L"Crumbs",80,57},{L"Jelly hearts",64,54},{L"Bubbles",74,54},{L"Gem drops",44,52},
    {L"Thin pixel",1,1},{L"Medium pixel",3,3},{L"Big pixel",5,5},
    {L"Big scatter",15,11},{L"Small scatter",5,5},{L"Dense scatter",9,7},{L"Round scatter",13,11},
    {L"Leaf",7,5},{L"Foliage",13,9},{L"Flower",7,7},{L"Sparkle",9,9}
};
constexpr const wchar_t* brushGroups[]={L"Essentials",L"Dry media",L"Effects",L"Anime",L"Gloss",L"Light",L"Paint",L"Sketch",
    L"Glaze",L"Linework",L"Colour",L"Shading",L"Highlights",L"Sprinkles",
    L"Lines",L"Scatter",L"Details"};
static_assert(jellyStart%groupSize==0);
static_assert(sizeof(brushInfo)/sizeof(BrushInfo)==brushCount);
static_assert(pixelStart%groupSize==0 && sizeof(brushGroups)/sizeof(*brushGroups)==collectionStart[3]);

namespace media {
inline bool pixel(Brush b) {return b>=Brush::ThinPixel && b<Brush::Count;}
inline float sat(float t) {return clamp(t,0.f,1.f);}
inline float sq(float t) {return t*t;}
inline float peak(float t,float span) {return sat(1-std::abs(t)/span);}
inline float noise(int x,int y) {
    U s=U(x)*1597334677u+U(y)*3812015801u;
    s=(s^(s>>16))*2246822519u;
    return float((s^(s>>13))&255)/255;
}
inline float clouds(int x,int y,int size) {
    int i=x/size,j=y/size;
    float u=float(x%size)/size,v=float(y%size)/size;
    u=u*u*(3-2*u);v=v*v*(3-2*v);
    return (1-v)*((1-u)*noise(i,j)+u*noise(i+1,j))+v*((1-u)*noise(i,j+1)+u*noise(i+1,j+1));
}
inline bool tapered(Brush b) {
    return b==Brush::GPen || b==Brush::Hair || b==Brush::Sumi || (b>=Brush::JellyLiner && b<=Brush::Lash)
        || b==Brush::DewPaint || b==Brush::AirBlush || b==Brush::WetShine || b==Brush::GlossComb;
}
inline bool pencil(Brush b) {
    return b==Brush::HB || b==Brush::Graphite || b==Brush::Conte || b==Brush::SoftSketch || b==Brush::SugarPencil;
}
inline bool stamps(Brush b) {
    return b==Brush::Star || b==Brush::Dust || b==Brush::Bokeh || b==Brush::DewDrop || b==Brush::EyeLight
        || (b>=Brush::Sugar && b<=Brush::Gems);
}
inline float width(Brush b,float p) {
    p=sat(p);
    switch(b) {
    case Brush::Lash:return .02f+.98f*p*p*std::sqrt(p);
    case Brush::Detail:return .52f+.48f*p;
    case Brush::Solid:return .57f+.43f*p;
    case Brush::Velvet:case Brush::Veil:case Brush::TintWash:return .46f+.54f*p;
    case Brush::Jelly:case Brush::Syrup:case Brush::Pearl:case Brush::ClearGel:return .12f+.88f*p;
    case Brush::GPen:return .022f+.978f*p*p;
    case Brush::Liner:return .69f+.31f*p;
    case Brush::Cel:return .38f+.62f*p;
    case Brush::Sumi:return .03f+.97f*p*std::sqrt(p);
    case Brush::Blush:case Brush::Glow:case Brush::Cloud:return .55f+.45f*p;
    case Brush::HB:case Brush::Graphite:case Brush::Conte:return .25f+.75f*p;
    default:return p;
    }
}
// A pressure-sensitive volume has separate pigment, surface lighting and
// coverage. The distance mask chooses the nearest part of the centreline
// even when the middle is translucent (glass) or broken up into strands.
struct Mark {
    float coverage=1,light=0;
    U reflection=0xffffff;
    U color(U rgb) const {
        if(!light)return rgb;
        return blend(rgb,light>0?reflection:0,ir(255*sat(std::abs(light))));
    }
};
#include "jelly.h"
inline Mark profile(Brush brush,int x,int y,float f,float nx,float ny,float r,float p,float travel) {
    if(brush>=Brush::Jelly)return jellyProfile(brush,x,y,f,nx,ny,r,p,travel);
    float body=sat(1-f*f);
    switch(brush) {
    case Brush::GPen:return {sat(.83f+.35f*p)};
    case Brush::Liner:return {(.78f+.22f*p)*(.94f+.06f*noise(x,y))};
    case Brush::Cel:return {sat((1-f)*r*1.45f+.35f)};
    case Brush::Hair:{
        // Fine strands spaced across the nib follow curves and pressure.
        float t=f*4.65f;
        int strand=ir(t);
        float radius=.22f+.21f*noise(strand,46);
        float width=max(.075f,2.15f/r);
        float fibre=sat(.5f+(radius-std::abs(t-strand))/width);
        return {sat((.87f*fibre+.17f*body)*(.75f+.25f*p)),.24f*noise(strand,39)-.13f};}
    case Brush::Blush:
        return {body*body*(.09f+.36f*p)*(.59f+.41f*noise(x,y))};
    case Brush::Gloss:case Brush::Lip:case Brush::Glass:{
        float z=std::sqrt(body);
        // Light comes from the upper left. A narrow reflection sits above
        // a diffused band, with a second bounce near the lower rim.
        float light=-.51f*nx-.86f*ny;
        float facing=sat(.89f*z+.456f*light);
        float shine=sq(sq(sq(facing)));
        float streak=peak(f-.45f,.12f)*sat(.57f+1.9f*light);
        float flash=max(streak,sq(sq(sq(shine))));
        float rim=peak(f-.83f,.13f);
        if(brush==Brush::Glass)
            return {.20f+.54f*f*f+.25f*flash,.17f+.67f*flash+.54f*rim-.35f*peak(f-.62f,.23f)};
        if(brush==Brush::Lip) {
            float sparkle=noise(x,y)>.956f?.47f:0;
            float spec=peak(f-.44f,.105f)*sat(light*4+.24f);
            return {.45f+.45f*body,.08f+.26f*shine+.61f*spec+.18f*rim+sparkle*body};}
        return {1.f,.24f*shine+.70f*flash+.22f*rim+.10f*light-.38f*f*f};}
    case Brush::Shine:{
        // Broken, pointed highlights like a ribbon of light crossing locks.
        float s=travel/13.f;
        int k=int(s);
        float length=.21f+.76f*noise(k,317);
        float spike=1-std::abs(2*(s-k)-1);
        float edge=length*(.35f+.65f*spike);
        float gap=noise(k,563)>.79f?.18f:1.f;
        return {(.14f*body*body+.86f*sat((edge-f)*r))*p*gap,.39f+.58f*peak(f,.19f)};}
    case Brush::Silk:{
        float wave=.07f*std::sin(travel*.042f);
        float band=peak(f-.55f-wave,.28f);
        return {.95f,.70f*band*band+.32f*peak(f,.32f)-.23f*f+.12f*peak(f-.91f,.08f)};}
    case Brush::Light:
        return {sat(body*body*.48f+peak(f,.29f)*1.14f),.98f*peak(f,.24f)};
    case Brush::Glow:
        return {body*body*body*(.23f+.54f*p),.74f*body*body*body};
    case Brush::Gouache:{
        float grain=noise(x,y);
        return {(.61f+.39f*p)*(.84f+.16f*grain)*sat((1-f)*8+grain-.57f),.12f*(noise(x/5,y/5)-.5f)};}
    case Brush::Oil:{
        float fibre=f*min(11.f,r*.56f),t=fibre-std::floor(fibre);
        float fleck=noise(int(fibre),63);
        return {(.68f+.32f*fleck)*sat((1-f)*5+fleck),.24f*peak(t-.26f,.24f)-.19f*peak(t-.76f,.25f)+.17f*(fleck-.5f)};}
    case Brush::Acrylic:{
        float ridge=peak(f-.81f,.115f);
        return {(.57f+.43f*p)*(.88f+.12f*noise(x,y)),.35f*ridge+.18f*peak(f-.23f,.18f)-.17f*f};}
    case Brush::Fan:{
        float fibre=f*7.7f;
        int i=ir(fibre);
        return {peak(fibre-i,.16f+.29f*noise(i,27))*(.29f+.71f*noise(i,int(travel/18))),.19f*noise(i,42)};}
    case Brush::Cloud:{
        float mist=.52f*clouds(x,y,17)+.34f*clouds(x,y,7)+.14f*noise(x,y);
        return {sat((mist-f*.61f+.09f)*1.32f)*(.32f+.46f*p),.26f*(mist-.3f)};}
    case Brush::HB:
        return {(.26f+.74f*p)*sat(1.09f-.49f*f)*(.36f+.64f*noise(x,y))};
    case Brush::Graphite:{
        float dust=.68f*noise(x,y)+.32f*noise(x/3,y/3);
        return {sat(dust*1.34f+p*.75f-f*.56f-.52f)};}
    case Brush::Conte:
        return {(.36f+.64f*p)*sat(1.34f-f+.57f*noise(x/3,y/3)-noise(x,y))};
    case Brush::Felt:
        return {(.60f+.37f*p)*(.82f+.16f*peak(f-.88f,.15f))*(.95f+.05f*noise(x,y))};
    case Brush::Sumi:
        return {(.54f+.46f*p)*sat(body*2.1f+.38f*noise(x,y)),-.21f*body};
    default:return {};
    }
}
} // namespace media
