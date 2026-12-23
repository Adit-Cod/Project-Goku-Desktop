#pragma once
#include "model.h"

namespace Energy {
using namespace Model;

// The last vertex follows the midpoint between the animated palms.
// Read its projection immediately after rendering the character.
struct Origin { float x,y; };
inline Origin origin(Frame f,int side,bool flip){
    auto p=points[meshes[f.clip].count-1];
    float aa=side<=MaxSide/2?2.f:1.f;
    return {flip?side-p.x/aa:p.x/aa,p.y/aa};
}

inline void over(Pixel& dest,RGB color,float alpha){
    Pixel src=premul(color,alpha);
    unsigned t=255-src.a;
    dest={uint8_t(src.b+dest.b*t/255),uint8_t(src.g+dest.g*t/255),
          uint8_t(src.r+dest.r*t/255),uint8_t(src.a+dest.a*t/255)};
}
constexpr RGB blue={13,138,255}, white={248,255,255}, ice={87,239,255};

inline void particles(Pixel* pixels,int stride,int side,Frame f){
    float level=clamp(f.phase*5)*clamp((1-f.phase)*5);
    float t=f.phase*4.1f;
    for(int i=0;i<22;i++){
        float progress=t*.46f+i*.382f;
        progress-=floorf(progress);
        int cy=int(side*(.92f-progress*.74f));
        int cx=int(side*(.5f+(i%2?1:-1)*(.18f+.092f*sinf(i*24.f+t*1.73f))));
        int r=1+side/88;
        for(int j=-r;j<=r;++j)for(int k=-r;k<=r;++k){
            float glow=clamp(1-float(j*j+3*k*k)/(r*r))*level;
            if(cy+j>=0 && cy+j<side && cx+k>=0 && cx+k<side)
                over(pixels[(cy+j)*stride+cx+k],ice,glow);
        }
    }
    for(int y=side*9/10;y<side;++y)for(int x=0;x<side;++x){
        float dx=float(x)/side-.5f,dy=(float(y)/side-.941f)*6;
        float ring=sqrtf(dx*dx+dy*dy);
        float intensity=clamp(1-75*fabsf(ring-.207f-.034f*sinf(t*4)));
        over(pixels[y*stride+x],ice,level*(.64f*intensity+.17f*clamp(1-ring*4)));
    }
}

inline float beamLevel(Frame f){
    return f.clip==Fire?clamp((f.phase-.088f)*15)*clamp((1-f.phase)*7):0;
}
inline void ball(Pixel* pixels,int stride,int side,Frame f,bool flip){
    auto center=origin(f,side,flip);
    float t=float(f.clock%60000)*.001f;
    bool held=f.clip==Gather;
    float amount=held?clamp((f.phase-.16f)*1.21f):clamp((1-f.phase)*6);
    if(amount<=0)return;
    float radius=side*(.012f+.042f*amount+.035f*beamLevel(f)+.003f*sinf(31*t));
    int extent=int(radius*3.25f+1);
    for(int y=int(center.y)-extent;y<=center.y+extent;++y){
        if(y<0 || y>=side)continue;
        for(int x=int(center.x)-extent;x<=center.x+extent;++x){
            if(x<0 || x>=side)continue;
            float dx=x+.5f-center.x,dy=y+.5f-center.y;
            float d=sqrtf(dx*dx+dy*dy)/radius;
            if(d>3.25f)continue;
            float a=atan2f(dy,dx);
            float arc=clamp(1-9*fabsf(d-1.33f-.12f*sinf(5*a-8*t)-.082f*cosf(11*a+14*t)));
            float core=clamp((1-d)*4);
            float halo=clamp(1-d/3.25f);
            RGB color=blend(blue,ice,clamp(2-d+arc));
            float alpha=core+.6f*arc+halo*halo*1.58f;
            over(pixels[y*stride+x],blend(color,white,core),alpha*clamp(amount*6));
        }
    }
    if(held){
        // Grow a ring just outside the orb until the user can release.
        float r=side*.119f;
        for(int i=0;i<=int(180*f.phase);i++){
            float a=i*.034906585f;
            int x=int(center.x+r*sinf(a)),y=int(center.y-r*cosf(a));
            int thick=side/172;
            for(int j=-thick;j<=thick;++j)for(int k=-thick;k<=thick;++k)
                if(x+j>=0 && y+k>=0 && x+j<side && y+k<side)
                    over(pixels[(y+k)*stride+x+j],f.phase>=1?white:ice,.91f);
        }
    }
}

// Draw into an independent, click-through window. Width is the available
// distance from the hands to the edge of the current work area.
inline void beam(Pixel* dest,int width,int height,int side,Frame f,bool flip){
    float level=beamLevel(f);
    if(!level)return;
    float time=f.phase*1.78f;
    float front=width*clamp((f.phase-.088f)*7.f);
    for(int x=0;x<width && x<front;++x){
        float u=float(x)/side;
        float wave=8*u-time*28;
        float r=side*(.051f+.031f*clamp(u*.59f)+.006f*sinf(wave))*level;
        float plasma=r*1.48f*sinf(wave*.65f);
        float cycle=u*.92f-time*4.5f;
        float ring=clamp(1-16*fabsf(cycle-floorf(cycle)-.5f));
        float strength=clamp((front-x)/(side*.068f))*level;
        int bound=int(3*r)+1;
        for(int j=-bound;j<=bound;++j){
            int y=height/2+j;
            if(y<0 || y>=height)continue;
            float d=fabsf(float(j))/r;
            float spiral=clamp(1-fabsf(j-plasma)*.82f);
            float core=clamp((.96f-d)*4);
            float light=clamp(1-d*.34f);
            RGB c=blend(blue,ice,clamp(1.65f-d+spiral));
            float a=clamp(light*light*2+.84f*spiral+.47f*ring*light);
            dest[y*width+(flip?width-1-x:x)]=premul(blend(c,white,core),a*strength);
        }
    }
}
}
