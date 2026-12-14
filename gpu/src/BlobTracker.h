#pragma once
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <chrono>

// Connected components in native depth pixels, then gated one-to-one association.
struct BlobTrack {
 uint64_t id=0;float x=0,y=0,rawX=0,rawY=0,lastSeen=0;int pixels=0;bool visible=false;
};
class BlobTracker {
 std::vector<unsigned char> foreground;
 std::vector<int> queue;
 static uint64_t newId(){static uint64_t id=uint64_t(std::chrono::system_clock::now().time_since_epoch()/std::chrono::milliseconds(1));return ++id;}
public:
 std::vector<BlobTrack> tracks;
 std::vector<unsigned char> acceptedPixels;
 void clear(){tracks.clear();acceptedPixels.clear();}
 void update(const std::vector<float>& depth,int width,int height,const std::vector<int>& mask,float nearMm,float farMm,int minimum,float left,float top,float spanX,float spanY,float now){
  if(depth.size()!=size_t(width*height)||spanX<=0||spanY<=0){clear();return;}
  foreground.assign(depth.size(),0);acceptedPixels.assign(depth.size(),0);
  for(int i:mask){float d=depth[i];if(std::isfinite(d)&&d>0&&d>=nearMm&&d<=farMm)foreground[i]=1;}
  struct Component{float x,y;int size;};std::vector<Component> components;
  for(int seed:mask){if(!foreground[seed])continue;queue.clear();queue.push_back(seed);foreground[seed]=0;double sx=0,sy=0;
   for(size_t k=0;k<queue.size();++k){int p=queue[k],x=p%width,y=p/width;sx+=x;sy+=y;
    for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){int xx=x+dx,yy=y+dy;if(xx<0||xx>=width||yy<0||yy>=height)continue;int n=yy*width+xx;if(foreground[n]){foreground[n]=0;queue.push_back(n);}}
   }
   if(queue.size()>=size_t(minimum)){for(int i:queue)acceptedPixels[i]=1;components.push_back({std::clamp(float((sx/queue.size()/width-left)/spanX),0.f,1.f),std::clamp(float((sy/queue.size()/height-top)/spanY),0.f,1.f),int(queue.size())});}
  }
  tracks.erase(std::remove_if(tracks.begin(),tracks.end(),[&](const auto& t){return now-t.lastSeen>.25f;}),tracks.end());
  for(auto& t:tracks)t.visible=false;
  struct Pair{float distance;size_t track,component;};std::vector<Pair> pairs;
  for(size_t t=0;t<tracks.size();++t)for(size_t c=0;c<components.size();++c){float dx=tracks[t].rawX-components[c].x,dy=tracks[t].rawY-components[c].y,d=dx*dx+dy*dy;if(d<=.04f)pairs.push_back({d,t,c});}
  std::sort(pairs.begin(),pairs.end(),[](const auto& a,const auto& b){return a.distance<b.distance;});std::vector<bool> used(components.size(),false);
  for(const auto& pair:pairs){auto& t=tracks[pair.track];if(t.visible||used[pair.component])continue;auto c=components[pair.component];t.x=.9f*t.x+.1f*c.x;t.y=.9f*t.y+.1f*c.y;t.rawX=c.x;t.rawY=c.y;t.pixels=c.size;t.lastSeen=now;t.visible=true;used[pair.component]=true;}
  for(size_t c=0;c<components.size();++c)if(!used[c]){const auto& p=components[c];tracks.push_back({newId(),p.x,p.y,p.x,p.y,now,p.size,true});}
 }
};
