#pragma once
// Included inside ui. Keep a running average in screen units so a zoomed
// drawing and a fit-to-window drawing have the same feel at the pen.
struct Stabiliser {
    Point input{},lead{},average{},cursor{};
    float scale=1,radius=0;

    void reset(Point start,float magnification,int amount) {
        input=lead=average=cursor=start;
        scale=magnification;
        float t=clamp(amount,0,100)*.01f;
        radius=2*t+16*t*t;
    }
    template<class Draw>
    void push(Point p,bool finish,Draw draw) {
        if(radius==0) {draw(p);return;}
        // Let long, fast moves through promptly. Small movements contribute
        // less to the average. Filter position, pressure and tilt together.
        float distance=std::hypot(p.x-input.x,p.y-input.y)*scale;
        float weight=(distance+1.f)/(distance+1.f+radius);
        // Two short averages suppress alternating wobble more effectively
        // than one long average with comparable lag.
        lead=lead.mix(p,weight);
        Point next=average.mix(lead,weight);
        // A quadratic between successive midpoints has a continuous tangent.
        // The last curve lands exactly at lift-off instead of leaving a gap.
        Point end=finish?p:average.mix(next,.5f);
        Point mid=cursor.mix(end,.5f);
        float bend=std::hypot(average.x-mid.x,average.y-mid.y)*scale;
        int steps=clamp(ir(std::sqrt(bend*1.5f)),1,10);
        for(int i=1;i<steps;i++) {
            float t=float(i)/steps;
            draw(cursor.mix(average,t).mix(average.mix(end,t),t));
        }
        draw(end);cursor=end;average=next;input=p;
    }
};
