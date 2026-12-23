#include "../src/energy.h"
#include <cassert>
#include <cstdio>
#include <vector>

int main(){
    using namespace Model;
    FILE* file=fopen("assets/adult.mesh","rb");
    assert(file);
    fseek(file,0,SEEK_END);
    std::vector<uint8_t> blob(ftell(file));
    rewind(file);
    assert(fread(blob.data(),1,blob.size(),file)==blob.size());
    fclose(file);
    assert(!load(nullptr,0) && !load(blob.data(),blob.size()-1));
    assert(load(blob.data(),blob.size()));
    LoopCache cache;
    int checked=0;
    for(int size:{122,164,208}){
        std::vector<Pixel> frame(size*size),reverse(frame);
        for(int c=0;c<ClipCount;c++){
            for(int i=0;i<16;i++){
                bool boost=c==Sprint || c==Burst || c==Release;
                Frame f={Clip(c),i/16.f,c==Pushup?1.37f:c==Run||c==Sprint?1.03f:.1f,
                         boost?1+i%3:0,Time(i*69),0,0};
                cache.render(f,frame.data(),size,size,false);
                cache.render(f,reverse.data(),size,size,true);
                int opaque=0;
                for(int y=0;y<size;y++)for(int x=0;x<size;x++){
                    Pixel a=frame[y*size+x],b=reverse[y*size+size-1-x];
                    assert(!memcmp(&a,&b,sizeof(Pixel)));
                    assert(a.r<=a.a && a.g<=a.a && a.b<=a.a);
                    if(a.a==255)opaque++;
                    if(!x || !y || x==size-1 || y==size-1)assert(a.a!=255);
                }
                assert(opaque>size*size/25 && opaque<size*size/2);
                if(c==Fire || c==Gather){
                    auto a=Energy::origin(f,size,false), b=Energy::origin(f,size,true);
                    assert(a.x>0 && a.x<size && a.y>0 && a.y<size);
                    assert(fabsf(a.x+b.x-size)<.001f && a.y==b.y);
                    Energy::ball(frame.data(),size,size,f,false);
                }
                if(c==Meditate) Energy::particles(frame.data(),size,size,f);
                for(Pixel a:frame) assert(a.r<=a.a && a.g<=a.a && a.b<=a.a);
                ++checked;
            }
        }
    }
    for(float phase:{0.f,.14f,.5f,1.f}){
        constexpr int w=743,h=99;
        Frame f={Fire,phase,1.09f,0,0,0,0};
        std::vector<Pixel> right(w*h),left(w*h);
        Energy::beam(right.data(),w,h,164,f,false);
        Energy::beam(left.data(),w,h,164,f,true);
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            Pixel a=right[y*w+x],b=left[y*w+w-1-x];
            assert(!memcmp(&a,&b,sizeof(Pixel)));
            assert(a.r<=a.a && a.g<=a.a && a.b<=a.a);
            if(y==0 || y==h-1 || phase==0 || phase==1)assert(!a.a);
        }
        assert((right[h/2*w+w*3/4].a==255)==(phase==.5f));
    }
    cache.release();
    printf("PASS: %d model frames and their mirrors at three sizes\n",checked);
}
