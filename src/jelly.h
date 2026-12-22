#pragma once
// Included inside paint::media. All distances are fractions of the tip radius.
inline float bell(float t,float width) {return sq(sat(1-sq(t/width)));}
inline float spot(float x,float y,float rx,float ry) {
    return sq(sat(1-sq(x/rx)-sq(y/ry)));
}

// A translucent dome has a broad reflection, a sharp catchlight and a band
// of light refracted onto the opposite edge. Keep the same light direction
// through turns and at the round caps, including single pen taps.
inline Mark glaze(Brush b,float f,float u,float v,float p) {
    float key=-.56f*u-.83f*v;
    float z=std::sqrt(sat(1-f*f));
    float sheen=sq(sq(sat(.83f*z+.55f*key)));
    float flash=bell(f-.56f,.115f)*sat(2.7f*key-.22f);
    float counter=bell(f-.77f,.23f)*sat(.36f-1.2f*key);
    float edge=sat((f-.86f)*7.15f);
    if(b==Brush::ClearGel) {
        float rim=bell(f-.90f,.081f);
        return {.11f+.18f*f+.43f*rim+.68f*flash+.38f*counter,
                .09f+.23f*sheen+.81f*flash+.62f*counter+.42f*rim-.36f*edge,0xf2fcff};
    }
    if(b==Brush::Syrup) {
        float band=bell(f-.69f,.065f)*sat(3*key);
        return {.83f+.14f*p,.08f*sheen+.85f*band+.44f*counter-.25f*f*f-.18f*edge,0xffedc6};
    }
    if(b==Brush::Pearl) {
        float lustre=bell(f-.32f,.43f);
        return {.91f+.09f*p,.51f*sheen+.27f*lustre+.17f*counter+.20f*bell(f-.86f,.1f)
                -.14f*f*f,blend(0xe9e1ff,0xfff5ef,ir(255*sat(.5f+key)))};
    }
    return {.52f+.20f*p+.19f*f+.34f*flash+.14f*counter,
            .26f*sheen+.78f*flash+.60f*counter-.29f*edge-.09f*f*f};
}

inline Mark jellyProfile(Brush b,int x,int y,float f,float u,float v,float r,float p,float travel) {
    float body=sat(1-f*f);
    switch(b) {
    case Brush::Jelly:case Brush::Syrup:case Brush::ClearGel:case Brush::Pearl:
        return glaze(b,f,u,v,p);
    case Brush::JellyLiner:
        return {(.8f+.2f*p)*sat(body*5.f),.21f*bell(f-.42f,.28f)*sat(-2*v-u)-.08f*f};
    case Brush::SoftSketch:
        return {sat((1.05f-f)*2.5f)*(.28f+.65f*p)*(.45f+.55f*noise(x,y))};
    case Brush::SugarPencil:{
        float grit=.48f*noise(x/2,y/2)+.52f*noise(x,y);
        return {sat(2.8f*(grit-.52f*f)+p*.58f-.54f),.17f*grit};}
    case Brush::Lash:
        return {sat(6*body)*(.65f+.35f*p),.24f*bell(f-.54f,.13f)-.19f*f};
    case Brush::Detail:
        return {sat((1-f)*r+.5f)*(.52f+.48f*p)};
    case Brush::Solid:return {};
    case Brush::DewPaint:
        return {(.22f+.57f*p)*sat(body*1.65f),.08f*body+.24f*bell(f-.62f,.28f)*sat(-u-v)};
    case Brush::Cream:
        return {(.66f+.33f*p)*sat(6*body+.23f*noise(x,y)-.28f),.12f*body+.06f*clouds(x,y,6)};
    case Brush::TintWash:{
        float pool=bell(f-.86f,.23f);
        return {(.22f+.27f*p)*(.5f+.54f*pool+.32f*clouds(x,y,13)),.14f*body-.09f*pool};}
    case Brush::Puddle:{
        float grain=clouds(x,y,5);
        float rim=bell(f-.86f+.12f*(grain-.5f),.16f);
        return {sat((1-f)*9+grain-.83f)*(.32f+.26f*p+.24f*rim+.12f*grain),.17f*body-.16f*rim};}
    case Brush::AirBlush:return {body*body*body*(.10f+.34f*p),.12f*body};
    case Brush::Velvet:
        return {body*(.36f+.48f*p)*(.51f+.49f*noise(x,y)),-.10f*body};
    case Brush::Melt:return {body*body*(.48f+.5f*p)};
    case Brush::Veil:return {sat(body*1.48f)*(.14f+.35f*p),.47f+.24f*body,0xfff7f1};
    case Brush::Rim:{
        float ridge=bell(f-.71f,.21f);
        return {(.15f*body+.8f*ridge)*sat(.64f-1.35f*v-.75f*u),.22f+.68f*ridge};}
    case Brush::WetShine:
        return {sat(.32f*body*body+1.3f*bell(f,.47f)),.23f+.77f*bell(f,.27f)};
    case Brush::LipGlints:{
        // Short dashes with irregular gaps, at positions along the stroke.
        float t=travel/18.f;
        int k=int(t);
        float shine=spot(t-k-.5f,f,.13f+.35f*noise(k,53),.14f+.50f*noise(k,22));
        return {.12f*body*body+.87f*sat(shine*3.5f),.35f+.65f*sat(shine*2)};}
    case Brush::GlossComb:{
        float strand=f*6;
        int n=ir(strand);
        float shine=bell(strand-n,.24f+.24f*noise(n,72));
        return {(.15f*body+shine*.85f)*sat(body*2),.12f+.78f*shine*body};}
    case Brush::Satin:{
        float ribbon=bell(f-.43f-.14f*std::sin(.05f*travel),.31f);
        return {body*(.35f+.65f*ribbon),.14f+.65f*ribbon,0xffebfc};}
    default:return {};
    }
}

// Signed coordinates keep asymmetric shapes upright when the stroke reverses.
// The edge transition is one canvas pixel regardless of pen size.
inline Mark jellyStamp(Brush b,float u,float v,float f,float r) {
    float aa=sat((1-f)*r+.5f);
    switch(b) {
    case Brush::DewDrop:case Brush::Bubbles:{
        float glint=sat(4*spot(u+.34f,v+.44f,.26f,.15f)+6*spot(u+.61f,v+.18f,.09f,.09f));
        float bounce=bell(f-.74f,.22f)*sat(v+.45f*u);
        if(b==Brush::Bubbles) {
            float rim=bell(f-.89f,.11f);
            return {aa*sat(.07f+.55f*rim+.91f*glint+.55f*bounce),
                    .2f+.72f*glint+.48f*rim+.55f*bounce,v<0?0xfff2ffu:0xb6f9ffu};
        }
        return {aa*sat(.56f+.43f*f+.54f*glint),.06f+.93f*glint+.76f*bounce-.35f*f*f*f};}
    case Brush::EyeLight:{
        float main=std::sqrt(sq((u+.20f+.32f*v)/.44f)+sq((v+.14f)/.60f));
        float dot=std::sqrt(sq(u-.57f)+sq(v-.4f));
        return {max(sat((1-main)*r*.45f+.5f),sat((.18f-dot)*r+.5f)),.89f-.27f*f};}
    case Brush::Hearts:{
        float a=std::abs(u);
        float d=std::sqrt(sq(a-.40f)+sq(v+.28f))-.49f;
        if(v>=a-.68f && v>-.28f) d=min(d,(a+v-.813f)*.7071f);
        float glint=sat(3*spot(u+.47f,v+.53f,.19f,.10f)+3*spot(u+.66f,v+.39f,.065f,.065f));
        float sheen=spot(a-.36f,v+.35f,.50f,.34f);
        float bounce=bell(a+v-.53f,.29f)*sat(v*2+.45f);
        return {sat(.5f-d*r),.81f*glint+.29f*sheen+.42f*bounce-.24f*sat(1+12*d)};}
    case Brush::Gems:{
        float a=std::abs(u)*1.35f,bottom=std::abs(v);
        float edge=1-a-bottom;
        float facet=a<bottom?(v<0?.8f:-.22f):(u<0?.38f:.07f);
        return {sat(.5f+edge*r*.6f),facet+.24f*bell(edge-.41f,.11f)};}
    case Brush::Crumbs:
        return {sat((.86f-std::abs(u+.22f*v)-.44f*std::abs(v))*r+.5f)*aa,.23f*(-v-u)};
    default:return {aa,.32f*(1-f)};
    }
}
