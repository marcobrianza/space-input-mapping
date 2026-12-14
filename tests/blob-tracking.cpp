#include "../gpu/src/BlobTracker.h"
#include <cassert>
#include <limits>
int main(){int w=100,h=100;std::vector<float>d(w*h);std::vector<int>mask;for(int y=10;y<90;y++)for(int x=10;x<90;x++)mask.push_back(y*w+x);BlobTracker b;
 auto patch=[&](int x,int y,int size,float z=1000){for(int yy=y;yy<y+size;yy++)for(int xx=x;xx<x+size;xx++)d[yy*w+xx]=z;};
 auto run=[&](float t){b.update(d,w,h,mask,500,1800,9,.1,.1,.8,.8,t);};
 patch(20,20,3);patch(70,70,4);patch(40,40,2);patch(50,50,3,2000);run(0);assert(b.tracks.size()==2);auto id=b.tracks[0].id;assert(b.tracks[0].pixels==9);float x=b.tracks[0].x;
 std::fill(d.begin(),d.end(),0);patch(22,20,3);patch(70,70,4);run(.033);assert(b.tracks[0].id==id);assert(std::abs(b.tracks[0].x-(.9f*x+.1f*(.23f-.1f)/.8f))<.0001f);
 std::fill(d.begin(),d.end(),0);run(.066);for(auto t:b.tracks)assert(!t.visible);patch(22,20,3);run(.1);assert(b.tracks[0].visible&&b.tracks[0].id==id);
 std::fill(d.begin(),d.end(),0);run(.4);assert(b.tracks.empty());patch(22,20,3);run(.433);assert(b.tracks.size()==1&&b.tracks[0].id!=id);
 d.assign(w*h,std::numeric_limits<float>::quiet_NaN());run(.8);assert(b.tracks.empty());
 // Diagonal neighbors form one 8-connected component; outside ROI never contributes.
 std::fill(d.begin(),d.end(),0);for(int i=0;i<9;i++)d[(30+i)*w+30+i]=1000;patch(0,0,5);run(.9);assert(b.tracks.size()==1&&b.tracks[0].pixels==9);
 b.clear();assert(b.tracks.empty());
}
