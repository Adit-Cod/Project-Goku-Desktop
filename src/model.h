#pragma once
#include "runner.h"
#include <math.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

// Orthographic, CPU-rendered cel shading. Both the desktop and the portable
// preview use this renderer. Memory is allocated once, independent of uptime.
namespace Model {
constexpr int MaxPoints=16000, MaxSide=640;
struct Key {int16_t x,y,z; int8_t nx,ny,nz; uint8_t pad;};
struct Material {uint8_t r,g,b,flat;};
struct Mesh {
    uint32_t frames,count,indices;
    const uint16_t* faces;
    const Material* colors;
    const Key* keys;
};
static_assert(sizeof(Key)==10 && sizeof(Material)==4);
struct Point {float x,y,z,r,g,b;};
struct RGB {float r,g,b;};
struct Pixel {uint8_t b,g,r,a;};
struct Sample {float z; Pixel color;};
static Mesh meshes[ClipCount];
static Point points[MaxPoints];
static Sample buffer[MaxSide*MaxSide];

inline bool load(const void* blob,size_t length){
    const auto* p=static_cast<const uint8_t*>(blob);
    if(!p || length<4 || memcmp(p,"GOK4",4))return false;
    p+=4;length-=4;
    for(Mesh& m:meshes){
        if(length<12)return false;
        uint32_t header[3];
        memcpy(header,p,12);
        p+=12;length-=12;
        m.frames=header[0];m.count=header[1];m.indices=header[2];
        if(m.frames<2 || m.frames>64 || !m.count || m.count>MaxPoints ||
           !m.indices || m.indices%3 || m.indices>MaxPoints*9)return false;
        size_t bytes=m.indices*2+m.count*(sizeof(Material)+sizeof(Key)*m.frames);
        if(bytes>length)return false;
        m.faces=reinterpret_cast<const uint16_t*>(p);
        for(unsigned i=0;i<m.indices;++i)if(m.faces[i]>=m.count)return false;
        m.colors=reinterpret_cast<const Material*>(m.faces+m.indices);
        m.keys=reinterpret_cast<const Key*>(m.colors+m.count);
        p+=bytes;length-=bytes;
    }
    return length==0;
}
inline float clamp(float x){return x<0?0:x>1?1:x;}
inline float min3(float a,float b,float c){float d=a<b?a:b;return d<c?d:c;}
inline float max3(float a,float b,float c){return -min3(-a,-b,-c);}
inline float lerp(float a,float b,float t){return a+(b-a)*t;}
inline uint8_t byte(float x){return uint8_t(x<0?0:x>255?255:x);}
constexpr RGB glow[]={{0,0,0},{255,174,13},{17,194,255},{179,153,255}};
inline RGB blend(RGB a,RGB b,float t){
    return {lerp(a.r,b.r,t),lerp(a.g,b.g,t),lerp(a.b,b.b,t)};
}
inline RGB shade(Material mat,int form,float x,float y,float z){
    RGB color={float(mat.r),float(mat.g),float(mat.b)};
    unsigned code=(mat.r<<16)|(mat.g<<8)|mat.b;
    bool hair=code==0xffba0d || code==0xffe842 || code==0xef7310;
    if(form>=2 && hair){
        bool low=code==0xef7310,light=code==0xffe842;
        if(form==2)color=low?RGB{9,68,176}:light?RGB{105,245,255}:RGB{0,176,252};
        else color=low?RGB{91,93,141}:light?RGB{242,248,255}:RGB{184,201,231};
    }
    if(mat.flat)return color;
    float d=(-.46f*x+.64f*y+.62f*z);
    float lit=clamp((d-.04f)*12)*.72f+.17f*d+.13f;
    RGB shadow={color.r*.58f+13,color.g*.43f+5,color.b*.54f+11};
    RGB out=blend(shadow,color,lit);
    float rim=clamp(1-fabsf(z)*2.75f);
    float light=rim*rim*.49f+(form?.16f:0)*clamp(-y);
    RGB tint=form?glow[form]:RGB{55,125,221};
    float top=clamp((d-.75f)*4)*26+(hair?27:0);
    return {out.r+light*tint.r+top,out.g+light*tint.g+top*.8f,out.b+light*tint.b+top*.58f};
}
inline void transform(const Mesh& m,Frame f,int side){
    bool loop=f.clip==Run || f.clip==Sprint || f.clip==Pushup;
    float at=clamp(f.phase)*(loop?m.frames:m.frames-1);
    unsigned i=unsigned(at)%m.frames, j=i+1<m.frames?i+1:loop?0:i;
    const Key *one=m.keys+m.count*i,*two=m.keys+m.count*j;
    float u=at-int(at),c=cosf(f.yaw),s=sinf(f.yaw);
    float scale=side/5.82f;
    for(unsigned n=0;n<m.count;n++){
        const Key &a=one[n],&b=two[n];
        float x=lerp(a.x,b.x,u)/5000,y=lerp(a.y,b.y,u)/5000,z=lerp(a.z,b.z,u)/5000;
        float nx=lerp(a.nx,b.nx,u)/127,ny=lerp(a.ny,b.ny,u)/127,nz=lerp(a.nz,b.nz,u)/127;
        RGB rgb=shade(m.colors[n],f.form,c*nx-s*ny,nz,-s*nx-c*ny);
        points[n]={side*(.5f+f.shake/160.f)+(c*x-s*y)*scale,side*.9375f-z*scale,
                   -s*x-c*y,rgb.r,rgb.g,rgb.b};
    }
}

// Double-sided triangles include the thin, torn fabric edges and face details.
inline void triangle(const Point& a,const Point& b,const Point& c,int side){
    int left=int(min3(a.x,b.x,c.x)),right=int(max3(a.x,b.x,c.x));
    int top=int(min3(a.y,b.y,c.y)),bottom=int(max3(a.y,b.y,c.y));
    if(left<0)left=0;
    if(top<0)top=0;
    if(right>=side)right=side-1;
    if(bottom>=side)bottom=side-1;
    float bx=b.x-a.x,by=b.y-a.y,cx=c.x-a.x,cy=c.y-a.y;
    float det=bx*cy-by*cx;
    if(fabsf(det)<.001f)return;
    float inv=1/det;
    for(int y=top;y<=bottom;y++){
        float dy=y+.5f-a.y;
        for(int x=left;x<=right;x++){
            float dx=x+.5f-a.x;
            float u=(dx*cy-dy*cx)*inv,v=(dy*bx-dx*by)*inv;
            if(u<-.00001f || v<-.00001f || u+v>1.00001f)continue;
            float w=1-u-v,z=w*a.z+u*b.z+v*c.z;
            Sample& p=buffer[y*side+x];
            if(z<=p.z)continue;
            p.z=z;
            p.color={byte(w*a.b+u*b.b+v*c.b),byte(w*a.g+u*b.g+v*c.g),byte(w*a.r+u*b.r+v*c.r),255};
        }
    }
}
// A separate transparent layer behind the model keeps the facial features crisp.
inline Pixel premul(RGB c,float alpha){
    alpha=clamp(alpha);
    if(alpha<.045f)return {};
    return {byte(c.b*alpha),byte(c.g*alpha),byte(c.r*alpha),byte(alpha*255)};
}
struct Flame {
    float radius,arc,wave;
    int spark;
};
static Flame flames[2][MaxSide];
inline void effects(Frame f,int side){
    float t=float(f.clock%60000)*.001f;
    for(int dir=0;dir<2;dir++){
        for(int y=0;y<side;y++){
            float h=.94f-float(y)/side;
            float wave=h*19-t*12.56637f+dir*3;
            float wave2=h*38-t*31.41593f+dir;
            float curve=(h-.39f)*1.88f;
            float r=.316f*sqrtf(clamp(1-curve*curve))-.093f*h;
            r+=.022f*sinf(wave)+.017f*sinf(wave2)+.014f*sinf(wave+wave2*.8f)+f.flash*.08f;
            float arc=.31f+.046f*sinf(wave*2)+.016f*sinf(wave*5)+.012f*sinf(wave*8.f);
            int spark=int((.263f+.085f*sinf(dir*19.f+floorf((h-t)*6)*2.094395f))*side);
            flames[dir][y]={r,arc,wave2,spark};
        }
    }
}
inline Pixel background(Frame f,int x,int y,int side){
    float h=.9375f-float(y)/side, u=fabsf(float(x)/side-.5f);
    float ground=clamp(1-u*u*13-h*h*1250);
    if(!f.form)return premul({17,10,31},ground*.38f);
    Flame row=flames[x>=side/2][y];
    float angle=row.wave*.2f-u*10.f;
    float saw=angle-floorf(angle);
    float edge=row.radius-u+.048f*(saw-.5f)*clamp((1-saw)*9)*clamp(saw*9);
    float fall=clamp(h*21)*clamp((.93f-h)*11);
    float alpha=fall*clamp((edge+.085f)*7.7f);
    float line=clamp(1-fabsf(edge)*90);
    float streak=clamp(1-fabsf(edge+.025f)*160);
    float core=clamp(1-u*3.1f);
    float bolt=clamp(1-fabsf(row.arc-u)*side*.39f)*clamp((.84f-h)*7);
    float k=(h-float(f.clock%1000)*.001f)*6;
    float part=clamp(2-fabsf(u*side-row.spark))*clamp(1-(k-floorf(k))*6);
    float shine=clamp(line+.52f*streak+.93f*bolt+part);
    float bright=clamp(.27f*core+.93f*shine+ground+f.flash);
    RGB rgb=blend(glow[f.form],{255,255,255},bright);
    return premul(rgb,clamp(alpha*.73f+ground*.74f+shine*fall+f.flash*fall*clamp(1-u*2)));
}
inline Pixel sample(Frame f,int x,int y,int side){
    const Sample *p=buffer+y*side+x;
    float nearZ=p->z;
    if(x && y && x+1<side && y+1<side){
        nearZ=max3(p[-1].z,p[1].z,max3(p[-side].z,p[side].z,nearZ));
    }
    if(nearZ-p->z>.24f)return {41,14,16,255};
    if(!p->color.a)return background(f,x,y,side);
    Pixel c=p->color;
    if(f.flash>0){
        float t=f.flash*.47f;
        c={byte(lerp(c.b,239,t)),byte(lerp(c.g,254,t)),byte(lerp(c.r,255,t)),255};
    }
    return c;
}

// Write premultiplied BGRA directly into a top-down Windows DIB.
inline void draw(Frame f,Pixel* output,int stride,int width,bool mirror){
    if(width<=0 || width>MaxSide)return;
    int aa=width<=MaxSide/2?2:1;
    int side=width*aa;
    for(int i=0;i<side*side;i++)buffer[i]={-10,{}};
    const Mesh& m=meshes[f.clip];
    transform(m,f,side);
    for(unsigned i=0;i<m.indices;i+=3){
        const uint16_t* idx=m.faces+i;
        triangle(points[idx[0]],points[idx[1]],points[idx[2]],side);
    }
    if(f.form)effects(f,side);
    for(int y=0;y<width;y++)for(int x=0;x<width;x++){
        Pixel &dest=output[y*stride+(mirror?width-1-x:x)];
        if(aa==1){dest=sample(f,x,y,side);continue;}
        Pixel a=sample(f,x*2,y*2,side),b=sample(f,x*2+1,y*2,side);
        Pixel c=sample(f,x*2,y*2+1,side),d=sample(f,x*2+1,y*2+1,side);
        dest={uint8_t((a.b+b.b+c.b+d.b)/4),uint8_t((a.g+b.g+c.g+d.g)/4),
              uint8_t((a.r+b.r+c.r+d.r)/4),uint8_t((a.a+b.a+c.a+d.a)/4)};
    }
}

// Reuse one loop at the current DPI and power level, including its animated
// light. One-shot gestures are rendered continuously. Mirroring needs no redraw.
constexpr int LoopSteps=20;
struct LoopCache {
    int width=0,form=-1;
    bool ready[LoopSteps]{};
    Pixel* pixels=nullptr;
    void release(){
        free(pixels);
        pixels=nullptr;
        width=0;
    }
    void render(Frame f,Pixel* dest,int stride,int side,bool flip){
        if(side<1 || side>MaxSide)return;
        if(f.clip!=Run && f.clip!=Sprint){
            draw(f,dest,stride,side,flip);
            return;
        }
        if(width!=side){
            release();
            pixels=static_cast<Pixel*>(malloc(sizeof(Pixel)*LoopSteps*side*side));
            if(!pixels){draw(f,dest,stride,side,flip);return;}
            width=side;
            form=-1;
        }
        if(form!=f.form){
            memset(ready,0,sizeof(ready));
            form=f.form;
        }
        int index=int(f.phase*LoopSteps+.5f)%LoopSteps;
        Pixel* frame=pixels+index*side*side;
        if(!ready[index]){
            f.phase=float(index)/LoopSteps;
            f.clock=index*1000/LoopSteps;
            draw(f,frame,side,side,false);
            ready[index]=true;
        }
        for(int y=0;y<side;++y){
            if(flip){
                for(int x=0;x<side;++x)dest[x]=frame[side-1-x];
            } else memcpy(dest,frame,side*sizeof(Pixel));
            dest+=stride;
            frame+=side;
        }
    }
};
} // namespace Model
