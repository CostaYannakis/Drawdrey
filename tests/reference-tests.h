#pragma once
inline void referenceTests(const wstring& out) {
    require(references::encode(L"café / & #?")==L"caf%C3%A9%20%2F%20%26%20%23%3F","encode a search term");
    std::string xml=R"(<api><query><pages>
        <page pageid="1" title="Other" index="4"><thumbnail source="https://upload.wikimedia.org/wikipedia/b.jpg"/></page>
        <page pageid="2" title="Missing" index="3"/>
        <page pageid="3" title="Invalid" index="2"><thumbnail source="https://upload.wikimedia.org.example.org/wikipedia/b.jpg"/></page>
        <page pageid="4" title="Pen &amp; ink" index="1"><thumbnail source="https://upload.wikimedia.org/wikipedia/a.png?a=1&amp;b=2"/></page>
        </pages></query></api>)";
    auto list=references::matches({xml.begin(),xml.end()});
    require(list.size()==2 && list[0].page==4 && list[0].title==L"Pen & ink" &&
            list[0].path==L"/wikipedia/a.png?a=1&b=2","rank, decode and restrict image URLs");
    App a;a.init();a.testing=true;a.replace(Picture::blank(900,500));
    auto render=[&](wstring name=L"") {a.renderTest(name.empty()?L"":out+L"\\"+name+L".png",990,550);};
    auto click=[&](Cmd id,int value=0) {
        for(auto h:a.hits)if(h.same(id,value)) {
            float x=mx(h.box),y=my(h.box);
            require(a.target(x,y).same(id,value),"reference control accessible");
            a.down(x,y,1);a.up(x,y);return;
        }
        throw std::runtime_error("missing reference control");
    };
    render();float original=width(a.work);
    a.down(250,178,1);a.move(410,219,.5f);a.up(410,219);
    a.doc.composite();
    auto art=a.doc.merged;
    auto state=a.doc.state;
    click(Cmd::File);render();click(Cmd::Reference);render(L"reference-start");
    require(a.ref.open && width(a.work)<original && a.paper.right<a.W-a.dockWidth(),"reference dock fits alongside art");
    vector<U> pixels(120*90,0xff2e636e);
    for(int j=0;j<60;j++)for(int i=0;i<48;i++)pixels[(j+16)*120+i+34]=0xfffac264;
    auto path=out+L"\\sample-reference.png";
    files::png(path,120,90,pixels.data());
    auto image=references::fromFile(path);
    require(image->pixels==pixels,"reference loader preserves colours");
    a.ref.term=a.ref.lastTerm=L"Test pictures";
    a.ref.results.assign(references::maxResults,image);
    render(L"reference-results");
    click(Cmd::RefPin,0);render(L"reference-pin");
    require(a.ref.photo && !a.ref.browsing,"pin search result");
    float x=mx(a.ref.frame),y=my(a.ref.frame);
    click(Cmd::RefZoom,1);render();
    a.down(x,y,1);a.move(x+28,y,1);a.up(x+28,y);
    require(a.ref.dx>0 && a.zoom==1 && !a.panX && !a.panY,"independent pen pan");
    click(Cmd::RefFit);render();
    a.touch(WM_POINTERDOWN,31,x-20,y);a.touch(WM_POINTERDOWN,32,x+20,y);
    a.touch(WM_POINTERUPDATE,32,x+70,y);
    a.touch(WM_POINTERUP,32,x+70,y);a.touch(WM_POINTERUP,31,x-20,y);
    require(a.ref.zoom>1 && a.zoom==1 && a.doc.state==state,"pinch on reference never pans or undoes canvas");
    float startWidth=a.dockWidth();
    a.down(a.W-startWidth+4,250,1);a.move(a.W-startWidth-54,250,1);a.up(a.W-startWidth-54,250);
    render();require(a.dockWidth()>startWidth,"resize reference");
    a.action({Cmd::Reference});render();
    require(width(a.work)==original && a.ref.photo==image,"hide and retain reference");
    a.action({Cmd::Reference});render();
    require(a.ref.photo->bitmap && a.doc.state==state && art==a.doc.merged,"device recreation keeps reference out of composite");
    auto project=out+L"\\reference-check.drawdrey";
    files::save(a.doc,project);
    auto saved=files::load(project);
    require(saved.layers.size()==1 && saved.layers[0].pixels==a.doc.current().pixels,"reference never becomes a project layer");
    auto png=out+L"\\reference-check.png";
    files::png(png,a.doc.w,a.doc.h,a.doc.merged.data());
    require(files::importImage(png).layers[0].pixels==art,"reference excluded from PNG");
    a.doc.undo();require(!a.modified() && a.ref.photo==image,"undo affects drawing only");
    click(Cmd::RefClear);render();
    require(!a.ref.photo && a.ref.results.empty() && a.ref.term.empty(),"remove reference and clear search");
    a.loadReference(path);render();
    require(a.ref.photo && a.ref.photo->pixels==pixels && !a.modified(),"local file as a reference");
    a.loadReference(out+L"\\missing-reference.png");
    require(a.ref.photo && a.ref.photo->pixels==pixels && !a.modified(),"bad reference leaves previous one intact");
    a.zoom=3;render();
    float edge=a.W-a.dockWidth();
    auto under=a.local(edge+48,240);
    a.down(edge-30,240,1);a.move(edge-15,240,1);a.move(edge+48,240,1);a.up(edge+80,240);
    require(a.modified() && !a.doc.current().pixels[ir(under.y)*a.doc.w+ir(under.x)],
            "moving the pen onto the panel ends ink at the last visible point");
}
