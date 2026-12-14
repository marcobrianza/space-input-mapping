#pragma once
#include "ofMain.h"
#include "BlobTracker.h"
struct DetectionArea {
 std::string name;
 std::string label()const{return name.empty()?"area"+std::to_string(id):name;}
 float valueY=0;
 int width=512,height=424;
 void setResolution(int w,int h){if(width!=w||height!=h){width=w;height=h;cachedType=-1;mask.clear();blobs.clear();positionInitialized=false;}}
 BlobTracker blobs;int minBlobPixels=100;
 int id=0,type=1;glm::vec2 a{.2f,.2f},b{.4f,.4f};
 float nearMm=500,farMm=1800,radius=.035f,requiredCoverage=.1f,coverage=0,referenceMm=2000;int minSamples=12;
 bool migrateSamples=false;std::vector<int> mask;
 glm::vec2 cachedA{-100,-100},cachedB{-100,-100};float cachedRadius=-1;int cachedType=-1;
 void rebuildMask(){
  if(cachedA==a&&cachedB==b&&cachedRadius==radius&&cachedType==type)return;
  mask.clear();blobs.clear();int oldTotal=0;
  for(int y=0;y<height;++y)for(int x=0;x<width;++x)if(contains({x/float(width),y/float(height)})){mask.push_back(y*width+x);if(x%4==0&&y%4==0)++oldTotal;}
  if(migrateSamples){requiredCoverage=std::clamp(oldTotal?minSamples/float(oldTotal):1.f,.001f,1.f);migrateSamples=false;}
  cachedA=a;cachedB=b;cachedRadius=radius;cachedType=type;
 }
 bool positionInitialized=false;
 bool active=false,candidate=false;float candidateSince=0,value=0;int hits=0;
 bool contains(glm::vec2 normalized)const{
  if(type==1||type==4||type==5)return normalized.x>=std::min(a.x,b.x)&&normalized.x<=std::max(a.x,b.x)&&normalized.y>=std::min(a.y,b.y)&&normalized.y<=std::max(a.y,b.y);
  const glm::vec2 scale(width,height),p=normalized*scale,aa=a*scale,bb=b*scale;
  if(type==2)return glm::distance(p,aa)<=glm::distance(aa,bb);
  const auto ab=bb-aa;const float n=glm::dot(ab,ab);if(n<=0)return false;
  const float t=glm::dot(p-aa,ab)/n;if(t<0||t>1)return false;
  return glm::distance(p,aa+t*ab)<=radius*width;
 }
 void evaluate(const std::vector<float>& depth,float now){
  hits=0;coverage=0;glm::vec2 sum(0);rebuildMask();if(depth.size()!=width*height){active=false;candidate=false;blobs.clear();return;}
  for(int i:mask){float d=depth[i];if(std::isfinite(d)&&d>0&&d>=nearMm&&d<=farMm){++hits;sum+=glm::vec2(i%width,i/width);}}
  coverage=mask.empty()?0:hits/float(mask.size());
  if(type==5){auto lo=glm::min(a,b),span=glm::abs(b-a);blobs.update(depth,width,height,mask,nearMm,farMm,minBlobPixels,lo.x,lo.y,span.x,span.y,now);active=std::any_of(blobs.tracks.begin(),blobs.tracks.end(),[](const auto& t){return t.visible;});candidate=active;return;}
  bool detected=!mask.empty()&&hits>=int(std::ceil(requiredCoverage*mask.size()-1e-5f));if(detected!=candidate){candidate=detected;candidateSince=now;}
  if(now-candidateSince>=(candidate?.12f:.2f))active=candidate;
  if(type==4&&detected&&hits){const auto center=sum/float(hits)/glm::vec2(width,height);const auto lo=glm::min(a,b),span=glm::abs(b-a);const float tx=span.x>0?std::clamp((center.x-lo.x)/span.x,0.f,1.f):0,ty=span.y>0?std::clamp((center.y-lo.y)/span.y,0.f,1.f):0;value=positionInitialized?.9f*value+.1f*tx:tx;valueY=positionInitialized?.9f*valueY+.1f*ty:ty;positionInitialized=true;}
  if(type==3&&detected&&hits){const glm::vec2 aa=a*glm::vec2(width,height),ab=(b-a)*glm::vec2(width,height);const float n=glm::dot(ab,ab);const float target=n>0?std::clamp(glm::dot(sum/float(hits)-aa,ab)/n,0.f,1.f):0;value=positionInitialized?.9f*value+.1f*target:target;positionInitialized=true;}
 }
};
