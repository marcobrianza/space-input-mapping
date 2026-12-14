#include "../gpu/src/Area.h"
#include <cassert>
#include <limits>
void patch(std::vector<float>& data,int x,int y,float depth){for(int yy=y-12;yy<=y+12;yy++)for(int xx=x-12;xx<=x+12;xx++)data[yy*512+xx]=depth;}
int main(){DetectionArea a;a.type=3;a.a={.2f,.5f};a.b={.8f,.5f};a.radius=.1f;a.requiredCoverage=.01f;
 assert(a.contains({.5f,.4f}));assert(a.contains({.5f,.6f}));assert(!a.contains({.1f,.5f}));assert(!a.contains({.9f,.5f}));assert(!a.contains({.5f,.8f}));
 std::vector<float> data(512*424,0);patch(data,256,212,1000);a.evaluate(data,0);a.evaluate(data,.13f);assert(a.active);assert(std::abs(a.value-.5f)<.02f);
 std::fill(data.begin(),data.end(),0);patch(data,256,240,1000);a.evaluate(data,.2f);assert(a.active);assert(std::abs(a.value-.5f)<.02f);
 std::fill(data.begin(),data.end(),0);patch(data,180,212,1000);const float before=a.value;const float target=(180-512*.2f)/(512*.6f);a.evaluate(data,.3f);assert(std::abs(a.value-(.9f*before+.1f*target))<.001f);for(int i=0;i<40;++i)a.evaluate(data,.301f+i*.001f);assert(a.value<.3f);
 for(auto& d:data)if(d>0)d=2500;a.evaluate(data,.4f);assert(a.active);a.evaluate(data,.61f);assert(!a.active);
 DetectionArea box;box.a={.25f,.25f};box.b={.3f,.3f};box.requiredCoverage=1;box.rebuildMask();
 std::fill(data.begin(),data.end(),0);for(int i:box.mask)data[i]=1000;
 box.evaluate(data,1);box.evaluate(data,1.13f);assert(box.active&&box.coverage==1);
 data[box.mask.front()]=0;box.evaluate(data,1.2f);box.evaluate(data,1.41f);assert(!box.active&&box.coverage<1);
 box.requiredCoverage=.5f;for(size_t i=0;i<box.mask.size();++i)data[box.mask[i]]=i<box.mask.size()/2?1000:0;
 box.evaluate(data,2);box.evaluate(data,2.13f);assert(box.active==(box.coverage>=.5f));
 std::fill(data.begin(),data.end(),std::numeric_limits<float>::quiet_NaN());a.evaluate(data,.7f);assert(!a.active&&a.hits==0);
 DetectionArea xy;xy.type=4;xy.a={.8f,.8f};xy.b={.2f,.2f};xy.requiredCoverage=.001f;
 assert(xy.contains({.3f,.4f})&&!xy.contains({.1f,.4f}));
 std::fill(data.begin(),data.end(),0);patch(data,180,180,1000);xy.evaluate(data,0);xy.evaluate(data,.13f);
 const float expectedX=(180/512.f-.2f)/.6f,expectedY=(180/424.f-.2f)/.6f;
 assert(xy.active&&std::abs(xy.value-expectedX)<.001f&&std::abs(xy.valueY-expectedY)<.001f);
 std::fill(data.begin(),data.end(),0);patch(data,256,240,1000);xy.evaluate(data,.2f);
 assert(std::abs(xy.value-(.9f*expectedX+.1f*(.5f-.2f)/.6f))<.001f);
 assert(std::abs(xy.valueY-(.9f*expectedY+.1f*(240/424.f-.2f)/.6f))<.001f);
 const float held=xy.value;std::fill(data.begin(),data.end(),0);xy.evaluate(data,.5f);xy.evaluate(data,.8f);assert(!xy.active&&xy.value==held);
 DetectionArea firstGen;firstGen.type=4;firstGen.setResolution(640,480);firstGen.a={.1f,.1f};firstGen.b={.9f,.9f};firstGen.requiredCoverage=.001f;
 std::vector<float> k1(640*480,0);for(int y=230;y<=250;++y)for(int x=310;x<=330;++x)k1[y*640+x]=1000;
 firstGen.evaluate(k1,0);firstGen.evaluate(k1,.13f);assert(firstGen.active);assert(std::abs(firstGen.value-.5f)<.005f&&std::abs(firstGen.valueY-.5f)<.005f);
 assert(firstGen.mask.back()<640*480);firstGen.setResolution(512,424);firstGen.rebuildMask();assert(firstGen.mask.back()<512*424);
}

