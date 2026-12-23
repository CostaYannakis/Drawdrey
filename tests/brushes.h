#pragma once
inline void brushTests(const wstring& out) {
    App app;app.init();app.testing=true;
    app.replace(Picture::blank(976,576));
    auto render=[&](){app.renderTest(L"",1000,650);};
    auto click=[&](Cmd id,int value=0) {
        for(auto h:app.hits)if(h.same(id,value)) {
            float x=mx(h.box),y=my(h.box);
            require(app.target(x,y).same(id,value),"brush control reachable");
            app.down(x,y,1);app.up(x,y);return;
        }
        throw std::runtime_error("missing brush control");
    };
    render();
    click(Cmd::Tool,0);render();
    for(int group=3;group<int(_countof(brushGroups));group++) {
        if(group==jellyGroup) {
            click(Cmd::Collection,1);render();
            require(app.groupIndex==jellyGroup,"Jelly opens on Glaze");
        }
        if(group==pixelGroup) {
            click(Cmd::Collection,2);render();
            require(app.groupIndex==pixelGroup,"Pixel opens on Lines");
        }
        click(Cmd::BrushGroup,group);
        app.renderTest(out+L"\\brush-group-"+to_wstring(group)+L".png",990,550);
        require(app.menu.bottom<=app.H && app.menu.left>=0,"library fits small screens");
        for(int i=firstTip(group);i<firstTip(group+1);++i) {
            require(app.samples[i] && app.brushSize[i]>0 && app.brushSize[i]<=200,"valid brush preview and default");
            click(Cmd::Brush,i);
            require(app.brush==i && app.panel==Panel::None,"select a new tip");
            render();click(Cmd::Tool,0);render();
            require(app.groupIndex==group,"library reopens on active tip");
        }
    }
    click(Cmd::Collection,0);render();
    require(app.groupIndex==0,"switch back to Studio");
    click(Cmd::Collection,2);render();
    require(app.groupIndex==groupOf(app.brush),"return to active Pixel brush");
    click(Cmd::Collection,1);render();
    click(Cmd::Brush,jellyStart);render();
    click(Cmd::Tool,0);render();
    click(Cmd::Close);render();
    click(Cmd::Settings);render();
    click(Cmd::Response,3);float firm=app.force(.5f);
    click(Cmd::Response,2);float normal=app.force(.5f);
    click(Cmd::Response,1);float light=app.force(.5f);
    require(firm<normal && normal<light && app.force(1)==1,"three pressure curves");
    app.preferences(true,out+L"\\pressure.bin");
    click(Cmd::Response,0);require(app.force(.3f)==1,"pressure off");
    app.preferences(false,out+L"\\pressure.bin");
    require(app.pressure && app.response==1,"remember light pressure");
    click(Cmd::Response,2);click(Cmd::Close);render();
    auto& d=app.doc;
    for(auto b:{Brush::GPen,Brush::Hair,Brush::Sumi,Brush::JellyLiner,Brush::SoftSketch,
                Brush::SugarPencil,Brush::Lash,Brush::DewPaint,Brush::AirBlush,Brush::WetShine,Brush::GlossComb}) {
        app.brush=int(b);app.diameter()=32;
        app.down(100,262,1);app.move(400,262,1);app.up(400,262);
        auto column=[&](int x){
            int total=0;
            for(int y=160;y<240;++y)total+=d.current().pixels[y*d.w+x-12]>>24;
            return total;
        };
        require(column(250)>column(101)*2 && column(250)>column(399)*2,"tapered ink at both ends");
        d.undo();require(!app.modified(),"tapered stroke is one edit");
    }
    app.brush=int(Brush::Gloss);app.diameter()=64;app.setColor(0x472998);
    app.down(110,262,1);app.move(405,262,1);app.holdStroke();app.up(405,262);
    auto at=[&](int y){return d.current().pixels[y*d.w+220];};
    require((at(184)>>24)==255 && ((at(184)>>8)&255)>((at(220)>>8)&255)+64,"snapped glossy stroke keeps directional shine");
    d.undo();
    for(auto b:{Brush::Star,Brush::Dust,Brush::Bokeh,Brush::DewDrop,Brush::EyeLight,
                Brush::Sugar,Brush::Crumbs,Brush::Hearts,Brush::Bubbles,Brush::Gems}) {
        auto spray=[&](int steps) {
            d.begin();
            Style style{b,0xfcac5a,48,255};
            for(int j=0;j<steps;++j)d.segment({60+384.f*j/steps,180},{60+384.f*(j+1)/steps,180},style);
            d.commit();
        };
        spray(1);auto first=d.current().pixels;d.undo();spray(384);
        require(d.current().pixels==first,"distance-based spacing independent of input rate");
        d.undo();
    }
    {
        Document jelly;jelly.reset(Picture::blank(180,120));
        auto& pixels=jelly.current().pixels;
        auto tap=[&](Brush b) {
            jelly.begin();
            jelly.segment({60.5f,60.5f},{60.5f,60.5f},{b,0xd93964,80,255});
            jelly.commit();
        };
        auto pixel=[&](int x,int y) {return pixels[y*180+x];};
        tap(Brush::Jelly);
        require((pixel(48,41)&255)>(pixel(60,60)&255)+90,"jelly tap has directional glint");
        jelly.undo();tap(Brush::ClearGel);
        require((pixel(60,60)>>24)<50 && (pixel(96,60)>>24)>140,"gel has a clear centre and a solid rim");
        jelly.undo();tap(Brush::Hearts);
        require(!pixel(60,34) && pixel(44,34) && pixel(76,34) && pixel(60,81),"heart tap has two lobes and a point");
        jelly.undo();tap(Brush::Puddle);
        bool splatter=false;
        for(int y=0;y<120;++y)for(int x=0;x<180;++x)
            if(pixel(x,y) && (x-60)*(x-60)+(y-60)*(y-60)>41*41)splatter=true;
        require(splatter,"puddle leaves flecks outside the wash");
        jelly.undo();
        auto melt=[&](){
            jelly.begin();jelly.segment({40,60},{147,60},{Brush::Melt,0xff0000,44,255});jelly.commit();
            U carried=pixel(110,60);
            jelly.undo();return carried;
        };
        require((melt()&255)==0,"transparent start keeps the selected colour");
        for(int y=0;y<120;++y)for(int x=0;x<65;++x)pixels[y*180+x]=0xff0000ff;
        U mix=melt();
        require((mix&255)>140 && ((mix>>16)&255)>50,"melt mixes the first pigment with the selected colour");
        auto original=pixels;
        for(int i=jellyStart;i<pixelStart;++i) {
            Style tool{Brush(i),0,46,255,true};
            jelly.begin();jelly.segment({25,60},{140,60},tool);jelly.commit();
            require(pixels!=original,"Jelly eraser removes pigment");
            jelly.undo();require(pixels==original,"undo Jelly eraser");
            tool.erase=false;
            jelly.begin();jelly.smudge({32,60},{128,60},tool);jelly.commit();
            require(pixels!=original,"Jelly smudge carries pigment");
            jelly.undo();require(pixels==original,"undo Jelly smudge");
        }
    }
    POINTER_PEN_INFO pen{};
    pen.tiltY=55;
    require(penTilt(pen,0).y==0,"ignore tilt without driver flag");
    pen.penMask=PEN_MASK_TILT_Y;
    auto tilt=penTilt(pen,0);
    require(penTilt(pen,pi/2).x>.9f,"pencil tilt follows view rotation");
    app.brush=int(Brush::HB);app.diameter()=20;
    auto shade=[&](P t) {
        app.down(110,262,1,false,1,t);app.move(460,262,1,t);app.up(460,262);
        int n=0;
        for(int y=0;y<d.h;++y)if(at(y))++n;
        d.undo();return n;
    };
    auto upright=shade({});auto side=shade(tilt);
    require(side>upright*2,"tilted pencil shades with the side of the lead");
    app.mirror=4;app.brush=int(Brush::Star);
    app.down(620,350,1);app.up(620,350);
    for(int i=0;i<8;++i) {
        int x=ir(488+120*std::cos(i*pi/4)),y=ir(288+120*std::sin(i*pi/4));
        require(d.current().pixels[y*d.w+x]!=0,"independent radial stamp tracks");
    }
    d.undo();app.mirror=0;
    d.begin();d.segment({140,200},{240,200},{Brush::Ink,0x284431,55,122});d.commit();
    auto base=d.current().pixels;
    d.properties(0,true,255,true);
    for(int i=int(Brush::GPen);i<brushCount;++i) {
        d.begin();d.segment({88,200},{285,200},{Brush(i),0xff0033,76,220});d.commit();
        for(int y=150;y<250;++y)for(int x=40;x<330;++x) {
            U c=d.current().pixels[y*d.w+x];
            require((c>>24)==(base[y*d.w+x]>>24) && max({c&255,(c>>8)&255,(c>>16)&255})<=(c>>24),
                    "special brushes preserve transparency and premultiplied pixels");
        }
        d.undo();
    }
}
