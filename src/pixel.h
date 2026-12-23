#pragma once
// Integer brush rasteriser, included inside Document. Re-use the same
// stroke mask as the paint tools so retracing a cell never stacks opacity.
void pixelBox(int x,int y,int w0,int h0,const Style& s) {
    Box q{max(0,x),max(0,y),min(w,x+w0),min(h,y+h0)};
    if(q.empty())return;
    dirty.add(q);
    for(int j=q.t;j<q.b;++j)for(int i=q.l;i<q.r;++i)
        deposit(i,j,s,s.alpha,s.alpha,s.color);
}

void pixelMotif(int x,int y,int size,const Style& s,int index) {
    // Seven cells per row, scaled by nearest neighbour. Petals surround
    // a hollow centre so the painter can fill it with a second colour.
    static constexpr unsigned char leaf[]={0x00,0x0f,0x1f,0x3b,0x36,0x3c,0x40};
    static constexpr unsigned char flower[]={0x08,0x1c,0x77,0x63,0x77,0x1c,0x08};
    static constexpr unsigned char star[]={0x08,0x08,0x1c,0x7f,0x1c,0x08,0x08};
    auto rows=s.brush==Brush::Flower?flower:s.brush==Brush::Sparkle?star:leaf;
    bool flip=rows==leaf && index%2;
    if(size<=2){pixelBox(x-size/2,y-size/2,size,size,s);return;}
    for(int j=0;j<size;++j) {
        int bits=rows[(2*j+1)*7/(2*size)];
        for(int i=0;i<size;++i) {
            int col=(2*i+1)*7/(2*size);
            if(bits&(1<<(flip?col:6-col)))pixelBox(x-size/2+i,y-size/2+j,1,1,s);
        }
    }
}

void pixelStamp(int x,int y,int n,const Style& s,int index) {
    auto b=s.brush;
    if(b==Brush::Flower || b==Brush::Leaf || b==Brush::Sparkle) {
        pixelMotif(x,y,n,s,index);
        return;
    }
    // A tap is centred on the target cell. Other specks are distributed
    // around it with a repeatable seed for each stamp along the stroke.
    int count=b==Brush::DenseScatter?max(4,2*n):b==Brush::Foliage?6:max(2,n/2);
    int side=b==Brush::BigScatter?max(1,n/7):b==Brush::Foliage?max(3,n/2):1;
    for(int j=0;j<count;++j) {
        int k=index*413+j;
        float a=j?texture(k,31)-.5f:0,bias=j?texture(k,17)-.5f:0;
        if(b==Brush::RoundScatter && a*a+bias*bias>.25f)continue;
        int u=x+ir(a*(n-side)),v=y+ir(bias*(n-side));
        if(b==Brush::Foliage)pixelMotif(u,v,min(n,side),s,k);
        else pixelBox(u-side/2,v-side/2,side,side,s);
    }
}

void pixelStroke(Point a,Point b,const Style& s,Track& track) {
    int n=clamp(ir(s.size),1,200);
    if(s.brush<=Brush::BigPixel) {
        // Sample every cell of the major axis. After the initial square
        // only the exposed row and column need to be painted.
        int ax=int(std::floor(a.x)),ay=int(std::floor(a.y));
        int dx=int(std::floor(b.x))-ax,dy=int(std::floor(b.y))-ay;
        int steps=max(std::abs(dx),std::abs(dy));
        int left=ax-n/2,top=ay-n/2;
        pixelBox(left,top,n,n,s);
        for(int i=1;i<=steps;++i) {
            int x=ax+ir(float(dx)*i/steps)-n/2,y=ay+ir(float(dy)*i/steps)-n/2;
            if(x!=left)pixelBox(x>left?x+n-1:x,y,1,n,s);
            if(y!=top)pixelBox(x,y>top?y+n-1:y,n,1,s);
            left=x;top=y;
        }
        return;
    }
    double len=std::hypot(double(b.x)-a.x,double(b.y)-a.y);
    double end=track.length+len;
    double gap=s.brush==Brush::Leaf?.80:s.brush>=Brush::Flower?1.35:
               s.brush==Brush::RoundScatter?.52:s.brush==Brush::DenseScatter?.15:.30;
    // Compute spacing from the index, so tiny roundoff differences in a
    // subdivision cannot push a dab on a cell boundary to the other side.
    constexpr double epsilon=1.e-8;
    while(track.next<=end+epsilon) {
        double t=len?clamp((track.next-track.length)/len,0.,1.):0.;
        int x=int(std::floor(a.x+(b.x-a.x)*t+epsilon)),y=int(std::floor(a.y+(b.y-a.y)*t+epsilon));
        pixelStamp(x,y,n,s,track.stamp++);
        track.next=track.stamp*max(1.,n*gap);
    }
    track.length=end;
}
