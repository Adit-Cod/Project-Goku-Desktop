// Sample the same renderer, model, clock and travel controller used on Windows.
#include "../src/model.h"
#include <cstdio>
#include <cstdlib>
#include <vector>

int main(int argc,char** argv){
    int size=argc>1?atoi(argv[1]):122;
    if(size<32 || size>Model::MaxSide)return 1;
    FILE* file=fopen("assets/adult.mesh","rb");
    if(!file)return 1;
    fseek(file,0,SEEK_END);
    std::vector<unsigned char> blob(ftell(file));
    rewind(file);
    if(fread(blob.data(),1,blob.size(),file)!=blob.size() || !Model::load(blob.data(),blob.size()))return 1;
    fclose(file);
    std::vector<Model::Pixel> pixels(size*size);
    Model::LoopCache cache;
    Runner runner;
    Travel route;
    route.center=112;
    for(int i=0;i<840;i++){
        Time t=i*1000/60;
        if(i==90 || i==240 || i==390)runner.energize(t);
        if(i==780)runner.workout();
        route.move(runner.tick(t,i?t-(i-1)*1000/60:0)*size/122.,1280,size/2,1);
        Frame f=runner.frame(t);
        if(argc>2 && i!=atoi(argv[2]))continue;
        cache.render(f,pixels.data(),size,size,route.direction<0);
        int center=int(route.center);
        fwrite(&center,sizeof(int),1,stdout);
        fwrite(pixels.data(),sizeof(Model::Pixel),pixels.size(),stdout);
    }
    cache.release();
}
