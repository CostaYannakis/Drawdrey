#pragma once
inline void penPixelTests(const wstring& out) {
    Document d;d.reset(Picture::blank(180,64));
    auto& marks=d.current().pixels;
    vector<U> hashes;
    for(int i=pixelStart;i<brushCount;++i) {
        Style tip{Brush(i),0x57c69f,brushInfo[i].diameter,255,false,Grain::Paper};
        d.begin();d.segment({15.5f,31.5f,.05f},{164.5f,31.5f,.25f},tip);d.commit();
        require(std::all_of(marks.begin(),marks.end(),[](U c){return !c || c==0xff57c69f;}),
                "pixel palette and alpha remain exact");
        auto expected=marks;
        auto hash=files::checksum(d.current());
        require(std::find(hashes.begin(),hashes.end(),hash)==hashes.end(),"distinct pixel tips");
        hashes.push_back(hash);
        require(std::count_if(marks.begin(),marks.end(),[](U c){return c!=0;})>10,"visible pixel stroke");
        d.undo();d.begin();tip.grain=Grain::None;
        for(int x=15;x<164;x++)d.segment({x+.5f,31.5f,1},{x+1.5f,31.5f,1},tip);
        d.commit();
        if(expected!=marks)throw std::runtime_error("inconsistent pixel spacing on tip "+std::to_string(i));
        d.undo();d.undo(false);require(expected==marks,"pixel redo");
        d.undo();
    }
    Style pen{Brush::ThinPixel,0x884433,1,255};
    d.begin();d.segment({0,0},{179,63},pen);d.commit();
    require(std::count(marks.begin(),marks.end(),0xff884433u)==180 && marks.front() && marks.back(),
            "one cell per column on a fast diagonal");
    auto forward=marks;
    d.undo();d.begin();d.segment({179,63},{0,0},pen);d.commit();
    require(marks==forward,"line direction does not change cells");
    d.undo();d.begin();d.segment({-12,-12},{0,0},{Brush::BigPixel,0xabcdef,5,128});d.commit();
    require(std::count_if(marks.begin(),marks.end(),[](U c){return (c>>24)==128;})==9,"edge clipping and one opacity per stroke");
    d.undo();
    d.begin();d.segment({6,6},{6,6},pen);d.commit();
    d.begin();d.smudge({6,6},{32,6},pen);d.commit();
    require(std::count(marks.begin(),marks.end(),0xff884433u)==27,"pixel smudge carries an exact colour");
    d.undo();d.undo();
    for(Shape shape:{Shape::Line,Shape::Rect,Shape::Oval}) {
        d.begin();d.shape({11,7},{80,50},pen,shape);d.commit();
        require(std::all_of(marks.begin(),marks.end(),[](U c){return !c || c==0xff884433;}),"sharp pixel shapes");
        d.undo();
    }

    App a;a.init();a.testing=true;
    for(int i=int(_countof(sizes));i<int(_countof(dimensions));++i) {
        a.action({Cmd::NewSize,i});
        require(a.pixelArt() && a.pixelGrid && a.diameter()==1 && a.doc.w==dimensions[i][0] &&
                a.doc.w==a.doc.h,"pixel canvas preset defaults");
    }
    a.newPage(7);a.renderTest(L"",1000,650);
    a.stabilisation=100;a.setColor(0xd4426b);
    auto targetX=a.paper.left+25.3f*a.magnification(),targetY=a.paper.top+30.6f*a.magnification();
    a.down(targetX,targetY,.08f);a.holdStroke();a.up(targetX,targetY);
    auto& dots=a.doc.current().pixels;
    require(std::count(dots.begin(),dots.end(),0u)==4095 && dots[30*64+25]==0xffd4426b,"single-cell pen tap");
    a.down(targetX,targetY,1,true);a.up(targetX,targetY);
    require(!dots[30*64+25],"automatic pixel eraser");
    a.doc.undo();a.doc.paper();
    a.renderTest(out+L"\\pixel-grid.png",1000,650);
    auto state=a.doc.state;
    a.action({Cmd::PixelGrid});
    require(!a.pixelGrid && state==a.doc.state,"grid never edits artwork");
    a.doc.composite();
    for(int factor:{1,8}) {
        auto path=out+L"\\pixels-"+to_wstring(factor)+L".png";
        files::png(path,64,64,a.doc.merged.data(),factor);
        auto saved=files::importImage(path);
        require(saved.w==64*factor && saved.h==64*factor,"pixel export size");
        for(int y=0;y<saved.h;++y)for(int x=0;x<saved.w;++x)
            require(saved.layers[0].pixels[y*saved.w+x]==dots[(y/factor)*64+x/factor],"exact PNG pixels, no guides");
    }
    auto path=out+L"\\pixel.drawdrey";files::save(a.doc,path);
    auto saved=files::load(path);require(saved.layers[0].pixels==dots,"small project round trip");
    a.newPage();require(!a.pixelArt(),"normal brushes on full canvas");
    a.replace(Picture::blank(976,576));a.renderTest(L"",1000,650);
    a.brush=int(Brush::Ink);a.diameter()=4;a.stabilisation=90;
    a.down(118,160,1);a.move(240,180,.9f);a.move(329,153,.9f);a.up(344,150);
    require(a.doc.current().pixels[(150-62)*976+344-12]!=0,"stabilised ink reaches the release cell");
    a.doc.undo();require(!a.modified(),"one undo removes the stabilised line");
    a.down(118,160,1);a.move(240,180,.9f);a.up(245,180,true);
    require(!a.modified(),"cancel stabilised line");

    // Compare the same noisy path at three settings, preserving the exact end.
    auto jitter=[](int amount) {
        Stabiliser filter;filter.reset({0,0},1,amount);
        float motion=0;Point lastPoint{};
        for(int j=1;j<=120;++j) {
            Point sample{float(j)*2,j==120?0.f:4.f*std::sin(j*1.18f),.75f,.5f,0};
            filter.push(sample,j==120,[&](Point p){
                motion+=std::abs(p.y-lastPoint.y);
                if(!amount)require(p.x==sample.x && p.y==sample.y,"off means unfiltered");
                lastPoint=p;
            });
        }
        require(lastPoint.x==240 && lastPoint.y==0 && lastPoint.p==.75f && lastPoint.tx==.5f,"pen lift position and tilt");
        return motion;
    };
    auto off=jitter(0),middle=jitter(45),strong=jitter(90);
    require(middle<off*.7f && strong<middle*.7f,"higher stabilisation removes more jitter");
    a.panel=Panel::Settings;a.renderTest(L"",990,550);
    auto slider=std::find_if(a.hits.begin(),a.hits.end(),[](Hit h){return h.id==Cmd::Stabilise;});
    require(slider!=a.hits.end() && a.menu.bottom<a.H,"stabiliser fits laptop screen");
    R box=slider->box;
    a.down(mx(box),my(box),1);a.move(box.right-10,my(box),1);a.up(box.right-10,my(box));
    require(a.stabilisation==100,"full stabilisation with slider");
    auto prefs=out+L"\\stabiliser.bin";
    a.preferences(true,prefs);a.stabilisation=0;a.preferences(false,prefs);
    require(a.stabilisation==100,"remember stabilisation level");
    files::replace(prefs,[](files::File& f){f.put(1);f.put(8);});
    a.preferences(false,prefs);
    require(a.stabilisation==0 && a.pressure,"preserve old smoothing-off preference");
}
