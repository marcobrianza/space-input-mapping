#include "ofApp.h"
#include "AppVersion.h"
#include <filesystem>
#include <cstdlib>
#include <spawn.h>
#include <sys/wait.h>
extern char** environ;
void ofApp::setup(){ofSetWindowTitle(std::string("Space Input Mapping v")+appVersion);ofSetFrameRate(60);ofSetEscapeQuitsApp(false);
 // Packaged copies keep mutable data outside the application bundle.
 const auto defaults=std::filesystem::path(ofFilePath::getCurrentExeDir())/"../Resources/defaults";
 if(std::filesystem::exists(defaults)){
  const char* overridePath=std::getenv("SPACE_INPUT_MAPPING_DATA_DIR");
  const auto data=overridePath?std::filesystem::path(overridePath):std::filesystem::path(ofFilePath::getUserHomeDir())/"Library/Application Support/Space Input Mapping";
  try{std::filesystem::create_directories(data);
   for(const char* file:{"areas.json","mqtt.json"})if(!std::filesystem::exists(data/file))std::filesystem::copy_file(defaults/file,data/file);
   ofSetDataPathRoot(data.string()+"/");
  }catch(const std::exception& e){ofSystemAlertDialog(std::string("Cannot prepare application settings: ")+e.what());ofExit(1);return;}
 }
 ofDirectory::createDirectory(ofToDataPath(""),true,true);libfreenect2::setGlobalLogger(new FileLogger(log,ofToDataPath("kinect-gpu.log")));context=std::make_unique<libfreenect2::Freenect2>();loadAreas();
 try{if(ofFile::doesFileExist("mqtt.json"))mqttSettings.load(ofLoadJson("mqtt.json"));}catch(...){configStatus="Could not read mqtt.json; using defaults";}
 connectMqtt();viewMode=0;refreshDevices(true);}
void ofApp::find(){refreshDevices(false);}
void ofApp::open(){if(cameraGeneration==1){if(chosenDevice<0){status="Choose a Kinect in Sensor Settings (K).";showSensor=true;return;}if(kinect1.isConnected()){status="Kinect 1 open. Press 3 to display streams.";return;}kinect1.init(false,true,false);kinect1.setRegistration(false);if((persistentSerial(serial)&&std::count_if(cameraDevices.begin(),cameraDevices.end(),[&](const auto& item){return item.generation==1&&item.serial==serial;})==1?kinect1.open(serial):kinect1.open(kinect1Index))){tiltCommanded=false;tiltTarget=kinect1.getCurrentCameraTiltAngle();status="Kinect 1 open. Press 3 to display RGB + depth.";}else status="Could not open Kinect 1. Check power and USB.";return;}if(device){status="USB already open. Press 3, C or D.";return;}if(chosenDevice<0){status="Choose a Kinect in Sensor Settings (K).";showSensor=true;return;}{std::lock_guard<std::mutex> lock(log->mutex);log->lastError.clear();}libfreenect2::PacketPipeline* pipeline=new libfreenect2::OpenCLPacketPipeline();device=context->openDevice(serial,pipeline);status=device?"USB open. 3: Start RGB + depth | C: RGB view | D: Depth view":"USB open FAILED. See driver error below.";}
void ofApp::start(bool color,bool depth){if(cameraGeneration==1){if(!kinect1.isConnected())open();streaming=kinect1.isConnected();rgbEnabled=depthEnabled=streaming;rgbCount=depthCount=0;rgbTimes.clear();depthTimes.clear();rawDepth.clear();rgbTexture.clear();depthTexture.clear();matchingMesh.clear();overlayMesh.clear();depthPixels.allocate(depthWidth,depthHeight,OF_PIXELS_RGB);prepareAreaMapping();computeUnionBounds();lastRgb=lastDepth=ofGetElapsedTimef();status=streaming?"Kinect 1 streaming RGB + depth":"Kinect 1 start failed";return;}if(!device){status="Press 2 to open USB first.";return;}stop();rgbCount=depthCount=0;rgbTimes.clear();depthTimes.clear();rawDepth.clear();overlayMesh.clear();depthKinds.fill(0);rgbTexture.clear();depthTexture.clear();rgbListener=std::make_unique<MeteredListener>(libfreenect2::Frame::Color);depthListener=std::make_unique<MeteredListener>(libfreenect2::Frame::Depth);device->setColorFrameListener(rgbListener.get());device->setIrAndDepthFrameListener(depthListener.get());libfreenect2::Freenect2Device::Config config;config.MinDepth=0.f;config.MaxDepth=65.535f;device->setConfiguration(config);streaming=device->startStreams(color,depth);rgbEnabled=streaming&&color;depthEnabled=streaming&&depth;if(streaming){registration=std::make_unique<libfreenect2::Registration>(device->getIrCameraParams(),device->getColorCameraParams());undistorted=std::make_unique<libfreenect2::Frame>(depthWidth,depthHeight,4);prepareAreaMapping();computeUnionBounds();}lastRgb=lastDepth=rateTime=ofGetElapsedTimef();rateRgb=rateDepth=0;driverRgbFps=driverDepthFps=0;status=streaming?"Streams started. Waiting for real frames...":"Stream start FAILED. See driver error.";}
void ofApp::stop(){if(cameraGeneration==1&&kinect1.isConnected())kinect1.close();if(streaming&&device)device->stop();streaming=false;}
void ofApp::close(){stop();if(kinect1.isConnected())kinect1.close();if(device){device->close();device=nullptr;}registration.reset();undistorted.reset();overlayMesh.clear();rgbListener.reset();depthListener.reset();status="Device closed. Press 1 to scan again.";}
void ofApp::update(){
 if(cameraGeneration==1){const float now=ofGetElapsedTimef();
  if(streaming&&kinect1.isConnected()){kinect1.update();
   if(kinect1.isFrameNewVideo()){rgbPixels=kinect1.getPixels();rgbTexture.loadData(rgbPixels);++rgbCount;lastRgb=now;rgbTimes.push_back(now);}
   if(kinect1.isFrameNewDepth()){const auto& pixels=kinect1.getDistancePixels();rawDepth.assign(pixels.getData(),pixels.getData()+pixels.size());evaluateAreas();renderDepth();++depthCount;lastDepth=now;depthTimes.push_back(now);}
  }
  while(!rgbTimes.empty()&&rgbTimes.front()<now-2)rgbTimes.pop_front();while(!depthTimes.empty()&&depthTimes.front()<now-2)depthTimes.pop_front();
  driverRgbFps=fps(rgbTimes);driverDepthFps=fps(depthTimes);
  if(!streaming||!kinect1.isConnected()||now-lastDepth>.5f)for(auto& area:areas){area.active=area.candidate=false;area.coverage=0;area.blobs.clear();}
  publishAreas();return;
 }
 const float now=ofGetElapsedTimef();
 if(streaming&&now-rateTime>=2){auto r=rgbListener->received.load(),d=depthListener->received.load();driverRgbFps=(r-rateRgb)/(now-rateTime);driverDepthFps=(d-rateDepth)/(now-rateTime);rateRgb=r;rateDepth=d;rateTime=now;}
 const float cutoff=ofGetElapsedTimef()-2;while(!rgbTimes.empty()&&rgbTimes.front()<cutoff)rgbTimes.pop_front();while(!depthTimes.empty()&&depthTimes.front()<cutoff)depthTimes.pop_front();if(!streaming){for(auto& a:areas){a.active=false;a.candidate=false;a.blobs.clear();}publishAreas();return;}
 if(now-lastDepth>.5f){for(auto& a:areas){a.active=false;a.candidate=false;a.blobs.clear();}}
 publishAreas();libfreenect2::FrameMap frames;
 if(rgbListener->hasNewFrame()&&rgbListener->waitForNewFrame(frames,1)){
  auto* f=frames[libfreenect2::Frame::Color];if(f->bytes_per_pixel==4){rgbPixels.setFromPixels(f->data,f->width,f->height,OF_PIXELS_BGRA);rgbTexture.loadData(rgbPixels);++rgbCount;lastRgb=ofGetElapsedTimef();rgbTimes.push_back(lastRgb);}rgbListener->release(frames);
 }
 frames.clear();if(depthListener->hasNewFrame()&&depthListener->waitForNewFrame(frames,1)){
  auto* f=frames[libfreenect2::Frame::Depth];depthPixels.allocate(f->width,f->height,OF_PIXELS_RGB);auto* data=reinterpret_cast<float*>(f->data);rawDepth.assign(data,data+f->width*f->height);evaluateAreas();renderDepth();++depthCount;lastDepth=ofGetElapsedTimef();depthTimes.push_back(lastDepth);depthListener->release(frames);
 }
}
void ofApp::renderDepth(){
 if(rawDepth.empty())return;const auto begin=ofGetElapsedTimeMicros();depthKinds.fill(0);measuredMin=std::numeric_limits<float>::infinity();measuredMax=0;
 const int width=depthPixels.getWidth();
 // Green wins when a pixel contributes to multiple areas with different states.
 matchingPixels.assign(rawDepth.size(),0);
 for(const auto& area:areas){const unsigned char state=area.coverage>=area.requiredCoverage?2:1;
  for(int i:area.mask){const float d=rawDepth[i];if(std::isfinite(d)&&d>0&&d>=area.nearMm&&d<=area.farMm)matchingPixels[i]=std::max(matchingPixels[i],area.type==5?static_cast<unsigned char>(area.blobs.acceptedPixels.size()==rawDepth.size()&&area.blobs.acceptedPixels[i]?2:1):state);}
 }

 for(size_t i=0;i<rawDepth.size();++i){float d=rawDepth[i];++depthKinds[int(depthDiagnostic::classify(d))];if(std::isfinite(d)&&d>0){measuredMin=std::min(measuredMin,d);measuredMax=std::max(measuredMax,d);}auto c=matchingPixels[i]? (matchingPixels[i]==2?std::array<unsigned char,3>{35,235,95}:std::array<unsigned char,3>{255,210,35}):depthDiagnostic::color(d,i%width,i/width,stripes);for(int k=0;k<3;k++)depthPixels[3*i+k]=c[k];}
 if(!std::isfinite(measuredMin))measuredMin=0;depthTexture.loadData(depthPixels);if(viewMode==1)buildOverlay();depthMs=(ofGetElapsedTimeMicros()-begin)/1000.f;
}
void ofApp::computeUnionBounds(){
 const auto end=mixDepthOrigin+glm::vec2(depthWidth,depthHeight)*mixDepthScale;
 const float left=std::min(0.f,mixDepthOrigin.x),top=std::min(0.f,mixDepthOrigin.y);
 unionBounds.set(left,top,std::max(float(colorWidth),end.x)-left,std::max(float(colorHeight),end.y)-top);
}
void ofApp::buildOverlay(){
 const auto begin=ofGetElapsedTimeMicros();
 overlayMesh.setMode(OF_PRIMITIVE_TRIANGLES);
 if(!mixMappingReady||rawDepth.size()!=depthWidth*depthHeight)return;
 const float* depths=rawDepth.data();
 // Feedback is a 2D depth-area visualization, not a reprojected 3D object.
 // Use precisely the same fixed reference mapping as drawArea and mouse editing.
 matchingMesh.clear();matchingMesh.setMode(OF_PRIMITIVE_POINTS);
 for(int pass=1;pass<=2;++pass)for(const auto& area:areas){
  const int state=area.coverage>=area.requiredCoverage?2:1;if(area.type!=5&&state!=pass)continue;
  for(int raw:area.mask){const int pixelState=area.type==5?(area.blobs.acceptedPixels.size()==rawDepth.size()&&area.blobs.acceptedPixels[raw]?2:1):state;if(pixelState!=pass)continue;const float d=rawDepth[raw];if(!std::isfinite(d)||d<=0||d<area.nearMm||d>area.farMm)continue;
   const auto p=areaToColor({float(raw%depthWidth)/depthWidth,float(raw/depthWidth)/depthHeight},area.referenceMm);
   if(!std::isfinite(p.x)||!std::isfinite(p.y))continue;
   matchingMesh.addVertex({p.x,p.y,0});matchingMesh.addColor(pixelState==2?ofFloatColor(35/255.f,235/255.f,95/255.f,.7f):ofFloatColor(1,210/255.f,35/255.f,.7f));
  }
 }

 const int step=2,cols=depthWidth/2,rows=depthHeight/2,total=cols*rows;
 auto& vertices=overlayMesh.getVertices();auto& colors=overlayMesh.getColors();auto& indices=overlayMesh.getIndices();
 vertices.resize(total);colors.resize(total);indices.clear();indices.reserve((cols-1)*(rows-1)*6);
 std::vector<unsigned char> valid(total,0);
 for(int gy=0;gy<rows;++gy)for(int gx=0;gx<cols;++gx){int x=gx*step,y=gy*step,i=y*depthWidth+x,j=gy*cols+gx;float d=depths[i];
  if(depthDiagnostic::classify(d)!=depthDiagnostic::Kind::Valid)continue;
  const auto mapped=areaToColor({x/float(depthWidth),y/float(depthHeight)},2000);const float cx=mapped.x,cy=mapped.y;
  if(!std::isfinite(cx)||!std::isfinite(cy)||!unionBounds.inside(cx,cy))continue;
  vertices[j]={cx,cy,0};valid[j]=1;
  auto shade=depthDiagnostic::color(d,x,y,false);
  const bool overlap=rgbTexture.isAllocated()&&cx>=0&&cx<colorWidth&&cy>=0&&cy<colorHeight;
  colors[j]=ofFloatColor(shade[0]/255.f,shade[1]/255.f,shade[2]/255.f,overlap?depthAlpha:1.f);
 }
 auto distanceAt=[&](int j){return depths[(j/cols)*step*depthWidth+(j%cols)*step];};
 auto triangle=[&](int a,int b,int c){
  if(!valid[a]||!valid[b]||!valid[c])return;
  const float da=distanceAt(a),db=distanceAt(b),dc=distanceAt(c),lo=std::min({da,db,dc}),hi=std::max({da,db,dc});
  if(hi-lo>150.f+lo*.03f)return;
  indices.push_back(a);indices.push_back(b);indices.push_back(c);
 };
 for(int y=0;y<rows-1;++y)for(int x=0;x<cols-1;++x){int a=y*cols+x,b=a+1,c=a+cols,d=c+1;triangle(a,b,c);triangle(b,d,c);}
 overlayMs=(ofGetElapsedTimeMicros()-begin)/1000.f;
}
void ofApp::drawCombined(const ofRectangle& bounds){
 ofFill();ofSetColor(5);ofDrawRectangle(bounds);
 ofRectangle destination=unionBounds;destination.scaleTo(bounds,OF_SCALEMODE_FIT);
 ofPushMatrix();ofTranslate(destination.x,destination.y);ofScale(destination.width/unionBounds.width,destination.height/unionBounds.height);ofTranslate(-unionBounds.x,-unionBounds.y);
 ofSetColor(255);if(rgbTexture.isAllocated())rgbTexture.draw(0,0,colorWidth,colorHeight);
 ofEnableAlphaBlending();overlayMesh.draw();
 if(streaming&&ofGetElapsedTimef()-lastDepth<=.5f){ofSetColor(255);glPointSize(2);matchingMesh.draw();glPointSize(1);}
 ofDisableAlphaBlending();ofPopMatrix();
 ofSetColor(255);ofDrawBitmapStringHighlight("MIX | driver RGB "+ofToString(driverRgbFps,1)+" / depth "+ofToString(driverDepthFps,1)+" fps | video "+ofToString(fps(rgbTimes),1)+" / "+ofToString(fps(depthTimes),1)+" fps",bounds.x+12,bounds.y+20);
}
float ofApp::fps(const std::deque<float>& samples)const{
 const float now=ofGetElapsedTimef();size_t count=0;float oldest=now;
 for(float t:samples)if(t>=now-2){if(count==0)oldest=t;++count;}
 return count>1&&now>oldest?(count-1)/(now-oldest):0;
}
void ofApp::panel(const ofTexture& texture,const ofRectangle& bounds,const std::string& label){ofFill();ofSetColor(5);ofDrawRectangle(bounds);ofSetColor(255);if(texture.isAllocated()){ofRectangle image(0,0,texture.getWidth(),texture.getHeight());image.scaleTo(bounds,OF_SCALEMODE_FIT);texture.draw(image);}ofDrawBitmapStringHighlight(label,bounds.x+12,bounds.y+20);}
void ofApp::evaluateAreas(){const float now=ofGetElapsedTimef();for(auto& a:areas){a.setResolution(depthWidth,depthHeight);a.evaluate(rawDepth,now);}publishAreas();}
void ofApp::publishAreas(){std::vector<MqttOutput::AreaState> states;std::vector<MqttOutput::BlobState> blobs;for(const auto& a:areas){if(a.type==5){if(a.active)for(const auto& t:a.blobs.tracks)if(t.visible)blobs.push_back({a.label(),t.id,t.x,t.y});}else states.push_back({a.active,a.type==3||a.type==4,a.value,a.id,a.label(),a.type==4,a.valueY});}mqtt.update(states,blobs);}
void ofApp::saveAreas(){
 ofJson j;j["version"]=7;j["device_serial"]=serial;j["camera_generation"]=cameraGeneration;j["depth_alpha"]=depthAlpha;j["view_mode"]=viewMode;j["coordinate_space"]="depth_normalized";j["next_id"]=nextAreaId;j["areas"]=ofJson::array();
 for(const auto& a:areas)j["areas"].push_back({{"id",a.id},{"name",a.label()},{"type",a.type},{"a",{a.a.x,a.a.y}},{"b",{a.b.x,a.b.y}},{"near_mm",a.nearMm},{"far_mm",a.farMm},{"half_width_normalized",a.radius},{"min_blob_pixels",a.minBlobPixels},{"required_coverage",a.requiredCoverage},{"reference_mm",a.referenceMm}});
 try{if(ofSavePrettyJson("areas.json",j)){configStatus="Saved automatically";settingsDirty=false;}else configStatus="Could not save areas.json";}catch(const std::exception& e){configStatus=std::string("Save failed: ")+e.what();}
}
void ofApp::loadAreas(){
 if(!ofFile::doesFileExist("areas.json"))return;
 try{auto j=ofLoadJson("areas.json");serial=j.value("device_serial",std::string());cameraGeneration=j.value("camera_generation",2)==1?1:2;depthWidth=cameraGeneration==1?640:512;depthHeight=cameraGeneration==1?480:424;colorWidth=cameraGeneration==1?640:1920;colorHeight=cameraGeneration==1?480:1080;std::vector<DetectionArea> loaded;std::set<int> ids;int next=1;
  if(j.at("coordinate_space")!="depth_normalized")throw std::runtime_error("Unsupported coordinates");
  std::set<std::string> names;for(const auto& v:j.at("areas")){DetectionArea a;a.id=v.at("id");a.type=v.at("type");a.name=v.value("name",std::string("area")+std::to_string(a.id));a.a={v.at("a").at(0).get<float>(),v.at("a").at(1).get<float>()};a.b={v.at("b").at(0).get<float>(),v.at("b").at(1).get<float>()};a.nearMm=v.value("near_mm",500.f);a.farMm=v.value("far_mm",1800.f);a.radius=v.value("half_width_normalized",.035f);a.minBlobPixels=v.value("min_blob_pixels",100);a.minSamples=v.value("min_samples",12);a.requiredCoverage=v.value("required_coverage",.1f);a.migrateSamples=!v.contains("required_coverage");a.referenceMm=v.value("reference_mm",2000.f);
   if(!std::isfinite(a.requiredCoverage)||a.requiredCoverage<.001f||a.requiredCoverage>1||!std::isfinite(a.referenceMm)||a.referenceMm<500||a.referenceMm>8000)throw std::runtime_error("Invalid coverage or registration distance");
   if(a.id<=0||!ids.insert(a.id).second||a.type<1||a.type>5||a.minBlobPixels<1||a.minBlobPixels>307200||!std::isfinite(a.nearMm)||!std::isfinite(a.farMm)||a.nearMm<0||a.farMm<=a.nearMm||a.farMm>8000||!std::isfinite(a.radius)||a.radius<=0||a.radius>.25||a.minSamples<1||a.minSamples>1000)throw std::runtime_error("Invalid area settings");
   for(float f:{a.a.x,a.a.y,a.b.x,a.b.y})if(!std::isfinite(f)||f<0||f>1)throw std::runtime_error("Invalid area coordinates");
   if(a.name.empty()||a.name.size()>24||a.name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-")!=std::string::npos||!names.insert(a.name).second)throw std::runtime_error("Invalid or duplicate area name");
   a.setResolution(depthWidth,depthHeight);a.rebuildMask();loaded.push_back(a);next=std::max(next,a.id+1);
  }
  depthAlpha=ofClamp(j.value("depth_alpha",.45f),0,1);viewMode=ofClamp(j.value("view_mode",0),0,3);areas=std::move(loaded);nextAreaId=std::max(next,j.value("next_id",next));selected=areas.empty()?-1:0;configStatus="Loaded areas.json";
 }catch(const std::exception& e){configStatus=std::string("Load failed: ")+e.what();}
}
void ofApp::drawButton(const ofRectangle& r,const std::string& text,bool active){ofFill();ofSetColor(active?ofColor(92,66,125):ofColor(48));ofDrawRectRounded(r,4);ofSetColor(245);ofDrawBitmapString(text,r.x+10,r.y+r.height/2+4);}
void ofApp::prepareAreaMapping(){
 if(cameraGeneration==1){mixDepthScale=1;mixDepthOrigin={0,0};mixMappingReady=true;return;}
 // A single translation and uniform scale: preserve raw-depth shapes and aspect ratio.
 glm::vec2 center,left,right,top,bottom;
 registration->apply(256,212,2000,center.x,center.y);
 registration->apply(128,212,2000,left.x,left.y);registration->apply(384,212,2000,right.x,right.y);
 registration->apply(256,106,2000,top.x,top.y);registration->apply(256,318,2000,bottom.x,bottom.y);
 mixDepthScale=((right.x-left.x)/256.f+(bottom.y-top.y)/212.f)*.5f;
 if(!std::isfinite(mixDepthScale)||mixDepthScale<=0)mixDepthScale=3.f;
 mixDepthOrigin=center-glm::vec2(256,212)*mixDepthScale;mixMappingReady=true;
}
glm::vec2 ofApp::areaToColor(glm::vec2 p,float)const{
 if(!mixMappingReady)return {NAN,NAN};
 return mixDepthOrigin+p*glm::vec2(depthWidth,depthHeight)*mixDepthScale;
}
float ofApp::surfaceDepth(glm::vec2 p)const{
 std::vector<float> values;int x=p.x*depthWidth,y=p.y*depthHeight;
 if(rawDepth.size()==depthWidth*depthHeight)for(int yy=std::max(0,y-3);yy<=std::min(depthHeight-1,y+3);++yy)for(int xx=std::max(0,x-3);xx<=std::min(depthWidth-1,x+3);++xx){float d=rawDepth[yy*depthWidth+xx];if(std::isfinite(d)&&d>=500&&d<=8000)values.push_back(d);}
 if(values.empty())return 2000;std::sort(values.begin(),values.end());return values[values.size()/2];
}
bool ofApp::depthPoint(int x,int y,glm::vec2& p,float reference)const{
 if(viewMode==0){if(!depthImageBounds.inside(x,y))return false;p={(x-depthImageBounds.x)/depthImageBounds.width,(y-depthImageBounds.y)/depthImageBounds.height};return true;}
 if(viewMode!=1||!mixMappingReady)return false;
 ofRectangle destination=unionBounds;destination.scaleTo(viewBounds,OF_SCALEMODE_FIT);if(!destination.inside(x,y))return false;
 glm::vec2 target((x-destination.x)*unionBounds.width/destination.width+unionBounds.x,(y-destination.y)*unionBounds.height/destination.height+unionBounds.y);
 p=(target-mixDepthOrigin)/(glm::vec2(depthWidth,depthHeight)*mixDepthScale);
 return p.x>=0&&p.x<=1&&p.y>=0&&p.y<=1;
}
void ofApp::drawArea(const DetectionArea& a,bool isSelected){
 ofRectangle destination=unionBounds;destination.scaleTo(viewBounds,OF_SCALEMODE_FIT);
 auto screen=[&](glm::vec2 raw){if(viewMode==0)return glm::vec2(depthImageBounds.x+raw.x/depthWidth*depthImageBounds.width,depthImageBounds.y+raw.y/depthHeight*depthImageBounds.height);
  auto rgb=areaToColor(raw/glm::vec2(depthWidth,depthHeight),a.referenceMm);return glm::vec2(destination.x+(rgb.x-unionBounds.x)/unionBounds.width*destination.width,destination.y+(rgb.y-unionBounds.y)/unionBounds.height*destination.height);
 };
 const glm::vec2 scale(depthWidth,depthHeight),aa=a.a*scale,bb=a.b*scale;const ofColor color=a.active?ofColor(60,245,140):ofColor(230,180,65);
 ofSetColor(color);ofSetLineWidth(isSelected?3:1.5);ofNoFill();ofPolyline outline;
 auto edge=[&](glm::vec2 from,glm::vec2 to){for(int i=0;i<16;++i)outline.addVertex(glm::vec3(screen(glm::mix(from,to,i/16.f)),0));};
 if(a.type==1||a.type==4||a.type==5){glm::vec2 tl(std::min(aa.x,bb.x),std::min(aa.y,bb.y)),br(std::max(aa.x,bb.x),std::max(aa.y,bb.y));edge(tl,{br.x,tl.y});edge({br.x,tl.y},br);edge(br,{tl.x,br.y});edge({tl.x,br.y},tl);}
 else if(a.type==2){float r=glm::distance(aa,bb);for(int i=0;i<80;++i){float angle=TWO_PI*i/80;outline.addVertex(glm::vec3(screen(aa+glm::vec2(std::cos(angle),std::sin(angle))*r),0));}}
 else {auto ab=bb-aa;float len=glm::length(ab);if(len>0){glm::vec2 n(-ab.y/len,ab.x/len);n*=a.radius*depthWidth;edge(aa+n,bb+n);edge(bb+n,bb-n);edge(bb-n,aa-n);edge(aa-n,aa+n);ofSetLineWidth(1);ofDrawLine(screen(aa),screen(bb));ofDrawBitmapStringHighlight("A=0",screen(aa)+glm::vec2(0,-8));ofDrawBitmapStringHighlight("B=1",screen(bb)+glm::vec2(0,-8));if(a.active){const auto center=aa+ab*a.value,from=screen(center-n),to=screen(center+n),point=screen(center);
 ofSetColor(20);ofSetLineWidth(10);ofDrawLine(from,to);ofFill();ofDrawCircle(point,10);
 ofSetColor(255,55,65);ofSetLineWidth(6);ofDrawLine(from,to);ofDrawCircle(point,7);ofNoFill();}}}
 outline.close();ofSetColor(color);ofSetLineWidth(isSelected?3:1.5);outline.draw();
 if(a.type==4){const auto lo=glm::min(aa,bb),hi=glm::max(aa,bb);ofSetColor(255);ofDrawBitmapStringHighlight("0,0",screen(lo)+glm::vec2(0,-8));ofDrawBitmapStringHighlight("1,1",screen(hi)+glm::vec2(0,16));if(a.active){auto point=screen(lo+(hi-lo)*glm::vec2(a.value,a.valueY));ofFill();ofSetColor(20);ofDrawCircle(point,11);ofSetColor(255,55,65);ofDrawCircle(point,8);}}

 if(a.type==5){const auto lo=glm::min(aa,bb),span=glm::abs(bb-aa);for(const auto& t:a.blobs.tracks)if(t.visible){auto point=screen(lo+span*glm::vec2(t.x,t.y));ofFill();ofSetColor(20);ofDrawCircle(point,11);ofSetColor(255,55,65);ofDrawCircle(point,8);ofSetColor(255);ofDrawBitmapStringHighlight("#"+std::to_string(t.id)+" ("+ofToString(t.x,2)+", "+ofToString(t.y,2)+")",point+glm::vec2(12,-12));}}
 ofSetColor(255);ofDrawBitmapStringHighlight(a.label()+(a.active?(a.type==4?" "+ofToString(a.value,3)+" "+ofToString(a.valueY,3):a.type==3?" "+ofToString(a.value,3):" ON"):" OFF"),screen(aa)+glm::vec2(0,16));
 if(isSelected){ofFill();ofSetColor(210,150,240);ofDrawCircle(screen(aa),3);ofDrawCircle(screen(bb),3);}ofSetLineWidth(1);ofFill();
}
void ofApp::drawInspector(){
 const float x=inspectorX,w=ofGetWidth()-x-20;ofSetColor(35);ofDrawRectRounded(x,135,w,ofGetHeight()-250,6);ofSetColor(245);ofDrawBitmapString("DETECTION AREAS",x+15,160);
 for(size_t i=0;i<std::min(size_t(8),areas.size());++i){const auto& a=areas[i];drawButton({x+10,180.f+float(i)*30,w-20,26},a.label()+"  "+(a.type==1?"Rectangle":a.type==2?"Circle":a.type==3?"Axis rectangle":a.type==4?"XY rectangle":"Blob tracking")+"  "+(a.active?(a.type==4?ofToString(a.value,2)+" "+ofToString(a.valueY,2):a.type==3?ofToString(a.value,3):"ON"):"OFF"),selected==int(i));}
 if(areas.size()>8){ofSetColor(180);ofDrawBitmapString("More areas: select in the image",x+15,440);}
 if(selected<0||selected>=int(areas.size())){ofSetColor(190);ofDrawBitmapString("Choose a drawing tool.\nDrag in Depth or Mix view.\n\nClick an area to edit its range.\n\nSettings save automatically.",x+15,485);return;}
 const auto& a=areas[selected];ofSetColor(245);ofDrawBitmapString("NAME / MQTT TOPIC",x+15,430);drawButton({x+15,437,w-110,25},editingName?nameDraft+"|":a.label(),editingName);drawButton({x+w-85,437,70,25},"Save");
 auto slider=[&](const std::string& label,float y,float t){ofSetColor(230);ofDrawBitmapString(label,x+15,y-12);ofSetColor(75);ofDrawRectangle(x+15,y,w-30,5);ofSetColor(200,140,235);ofDrawRectangle(x+15,y,(w-30)*ofClamp(t,0,1),5);ofDrawCircle(x+15+(w-30)*ofClamp(t,0,1),y+2,5);};
 slider("Near: "+ofToString(a.nearMm/1000,2)+" m",485,a.nearMm/8000);
 slider("Far / trigger distance: "+ofToString(a.farMm/1000,2)+" m",540,a.farMm/8000);
 if(a.type==5)slider("Minimum blob: "+ofToString(a.minBlobPixels)+" pixels",595,std::sqrt((a.minBlobPixels-1)/9999.f));else slider("Required coverage: "+ofToString(a.requiredCoverage*100,1)+"%",595,(a.requiredCoverage-.001f)/.999f);
 if(a.type==3)slider("Axis rectangle width: "+ofToString(2*a.radius*100,1)+"%",650,(a.radius-.005f)/.145f);
 ofSetColor(a.active?ofColor(60,245,140):ofColor(200));ofDrawBitmapString("State: "+std::string(a.active?"ACTIVE":"INACTIVE")+" | coverage: "+ofToString(a.coverage*100,1)+"%",x+15,690);
 ofSetColor(180);ofDrawBitmapString(editingName?"Editing name: Enter saves, Esc cancels":(a.type==5?"Blob XY: 90/10 smoothing | max 20 Hz":"Enter 120 ms | Exit 200 ms"),x+15,716);
 drawButton({x+15,float(ofGetHeight()-160),(w-40)/2,30},"Save");drawButton({x+25+(w-40)/2,float(ofGetHeight()-160),(w-40)/2,30},"Delete");
}
void ofApp::adjustControl(int x){
 if(dragControl==1){depthAlpha=ofClamp((x-20)/300.f,0,1);if(viewMode==1)buildOverlay();settingsDirty=true;return;}
 if(selected<0||selected>=int(areas.size()))return;auto& a=areas[selected];const float t=ofClamp((x-inspectorX-15)/(ofGetWidth()-inspectorX-50),0,1);
 if(dragControl==2)a.nearMm=std::min(std::round(t*8000/10)*10,a.farMm-10);
 if(dragControl==3)a.farMm=std::max(std::round(t*8000/10)*10,a.nearMm+10);
 if(dragControl==4&&a.type==5)a.minBlobPixels=1+int(std::round(t*t*9999));
 if(dragControl==4&&a.type!=5)a.requiredCoverage=std::clamp(std::round((.001f+t*.999f)*1000)/1000,.001f,1.f);
 if(dragControl==5)a.radius=.005f+t*.145f;
 settingsDirty=true;
}
void ofApp::mousePressed(int x,int y,int button){if(button!=0)return;
 if(showSensor){const float left=(ofGetWidth()-760)/2.f,top=(ofGetHeight()-420)/2.f;
 if(deviceDropdown){const int count=std::min(6,int(cameraDevices.size())-deviceListOffset);
  if(x>=left+25&&x<=left+735&&y>=top+115&&y<top+115+count*32){int item=deviceListOffset+int((y-top-115)/32);deviceDropdown=false;chooseDevice(item,true);return;}
  if(y>=top+115+count*32&&y<=top+147+count*32&&cameraDevices.size()>6){deviceListOffset=(deviceListOffset+6)%cameraDevices.size();return;}
  deviceDropdown=false;return;
 }
 if(y>=top+75&&y<=top+115){if(x>=left+25&&x<left+575){deviceDropdown=!cameraDevices.empty();deviceListOffset=0;}else if(x>=left+590&&x<=left+735)refreshDevices(true);return;}
 if(y>=top+210&&y<=top+248){if(x>=left+25&&x<left+185)stepTilt(-2);else if(x>=left+205&&x<left+365)setTilt(0);else if(x>=left+385&&x<left+545)stepTilt(2);return;}
 if(y>=top+280&&y<=top+310&&x>=left+25&&x<=left+735){setTilt(-27+54*(x-left-25)/710.f);return;}
 if(y>=top+355){showSensor=false;deviceDropdown=false;return;}return;}

 if(showHelp){showHelp=false;return;}
 if(showMqtt){const float left=(ofGetWidth()-760)/2.f,top=(ofGetHeight()-590)/2.f;
  for(int i=0;i<5;++i)if(x>=left+190&&x<=left+730&&y>=top+75+i*58&&y<=top+112+i*58){settingsField=i;settingsSelectAll=true;return;}
  if(y>=top+510&&y<=top+548){if(x>=left+20&&x<left+220)saveMqttSettings();else if(x>=left+240&&x<left+480)openSettingsFolder();else if(x>=left+520&&x<=left+730)showMqtt=false;}return;}
 if(y>=10&&y<=37){if(x>=ofGetWidth()-395&&x<ofGetWidth()-245){showSensor=true;editingName=false;return;}if(x>=ofGetWidth()-235&&x<ofGetWidth()-95){openMqttSettings();return;}if(x>=ofGetWidth()-85){showHelp=true;editingName=false;return;}}

 if(x>=inspectorX&&selected>=0&&y>=437&&y<=462){if(x>=ofGetWidth()-105)commitName();else{editingName=true;nameDraft=areas[selected].label();}return;}
 editingName=false;
 if(y>=95&&y<=125){
  if(x>=20&&x<380){viewMode=ofClamp((x-20)/90,0,3);if(viewMode==1)buildOverlay();return;}
  if(x>=420&&x<1080){areaTool=ofClamp((x-420)/110,0,5);return;}
 }
 if(x>=20&&x<=320&&y>=ofGetHeight()-185&&y<=ofGetHeight()-155){dragControl=1;adjustControl(x);return;}
 if(x>=inspectorX){
  if(y>=180&&y<420){int row=(y-180)/30;if(row<int(areas.size())&&row<8)selected=row;return;}
  if(selected>=0&&selected<int(areas.size())){
   for(auto pair:{std::pair<int,int>{485,2},{540,3},{595,4},{650,5}})if(std::abs(y-pair.first)<=14&&(pair.second!=5||areas[selected].type==3)){dragControl=pair.second;adjustControl(x);return;}
   if(y>=ofGetHeight()-160&&y<=ofGetHeight()-130){float mid=(inspectorX+ofGetWidth()-20)/2;if(x<mid)saveAreas();else{areas.erase(areas.begin()+selected);selected=areas.empty()?-1:std::min(selected,int(areas.size())-1);saveAreas();publishAreas();}return;}
  }return;
 }
 glm::vec2 p;if(!depthPoint(x,y,p)){if(viewBounds.inside(x,y))configStatus="Draw in Depth or Mix where depth coverage is available";return;}
 if(areaTool){preview=DetectionArea();preview.setResolution(depthWidth,depthHeight);preview.id=nextAreaId;preview.type=areaTool;preview.a=preview.b=areaStart=p;preview.referenceMm=surfaceDepth(p);drawingArea=true;return;}
 selected=-1;for(int i=int(areas.size())-1;i>=0;--i)if(depthPoint(x,y,p,areas[i].referenceMm)&&areas[i].contains(p)){selected=i;movingArea=true;lastDrag=p;break;}
}
void ofApp::mouseDragged(int x,int y,int button){if(showHelp||showMqtt||showSensor)return;if(dragControl){adjustControl(x);return;}glm::vec2 p;
 const float reference=drawingArea?preview.referenceMm:(selected>=0?areas[selected].referenceMm:2000);
 if(!depthPoint(x,y,p,reference))return;
 if(drawingArea)preview.b=p;
 if(movingArea&&selected>=0){auto& a=areas[selected];auto delta=p-lastDrag;delta.x=ofClamp(delta.x,-std::min(a.a.x,a.b.x),1-std::max(a.a.x,a.b.x));delta.y=ofClamp(delta.y,-std::min(a.a.y,a.b.y),1-std::max(a.a.y,a.b.y));a.a+=delta;a.b+=delta;lastDrag=p;settingsDirty=true;}
}
void ofApp::mouseReleased(int x,int y,int button){if(showHelp||showMqtt||showSensor)return;if(drawingArea){if(glm::distance(preview.a,preview.b)>.015){while(std::any_of(areas.begin(),areas.end(),[&](const auto& a){return a.label()=="area"+std::to_string(nextAreaId);}))++nextAreaId;preview.id=nextAreaId++;areas.push_back(preview);selected=areas.size()-1;saveAreas();}drawingArea=false;}
 if(movingArea||dragControl){if(settingsDirty)saveAreas();}movingArea=false;dragControl=0;
}
void ofApp::draw(){
 ofBackground(24);inspectorX=ofGetWidth()-350;viewBounds={20,135,inspectorX-40,float(ofGetHeight()-345)};
 ofSetColor(245);ofDrawBitmapString(std::string("SPACE INPUT MAPPING  v")+appVersion+" (build "+std::to_string(appBuild)+")  |  "+status,20,25);
 ofSetColor(180);ofDrawBitmapString("1 Scan   2 Open USB   3 Start + Mix   D Depth view   C RGB view   4 Stop   0 Close USB",20,48);
 ofDrawBitmapString("Q Select/move   R Rectangle   O Circle   L Axis rectangle   X XY rectangle   B Blobs   S Save   Delete Remove   Z Zebra   M Mix",20,70);
 for(int i=0;i<4;++i)drawButton({20+90.f*i,95,85,30},i==0?"Depth":i==1?"Mix":i==2?"RGB":"Split",viewMode==i);
 for(int i=0;i<6;++i)drawButton({420+110.f*i,95,105,30},i==0?"Select":i==1?"Rectangle":i==2?"Circle":i==3?"Axis rect":i==4?"XY rect":"Blobs",areaTool==i);
 if(viewMode==0){panel(depthTexture,viewBounds,"DEPTH | "+ofToString(fps(depthTimes),1)+" fps");depthImageBounds=ofRectangle(0,0,depthWidth,depthHeight);depthImageBounds.scaleTo(viewBounds,OF_SCALEMODE_FIT);for(size_t i=0;i<areas.size();++i)drawArea(areas[i],int(i)==selected);if(drawingArea)drawArea(preview,true);}
 else if(viewMode==1){drawCombined(viewBounds);for(size_t i=0;i<areas.size();++i)drawArea(areas[i],int(i)==selected);if(drawingArea)drawArea(preview,true);}
 else if(viewMode==2)panel(rgbTexture,viewBounds,"RGB | "+ofToString(fps(rgbTimes),1)+" fps");
 else {float w=(viewBounds.width-15)/2;panel(rgbTexture,{viewBounds.x,viewBounds.y,w,viewBounds.height},"RGB");panel(depthTexture,{viewBounds.x+w+15,viewBounds.y,w,viewBounds.height},"DEPTH");}
 drawInspector();
 const float y=ofGetHeight()-185;ofFill();ofSetColor(65);ofDrawRectangle(20,y,300,5);ofSetColor(200,140,235);ofDrawRectangle(20,y,300*depthAlpha,5);ofDrawCircle(20+300*depthAlpha,y+2,5);ofSetColor(230);ofDrawBitmapString("Mix depth opacity: "+ofToString(depthAlpha*100,0)+"%",340,y+7);
 ofDrawBitmapString("Driver RGB / depth: "+ofToString(driverRgbFps,1)+" / "+ofToString(driverDepthFps,1)+" fps | Display: "+ofToString(fps(rgbTimes),1)+" / "+ofToString(fps(depthTimes),1)+" fps | Depth + mix: "+ofToString(depthMs,1)+" ms",20,y+35);
 ofSetColor(190);ofDrawBitmapString("Matching pixels: yellow = below coverage threshold; green = threshold reached. Purple zebra = unavailable / out of range.",20,y+58);
 ofSetColor(230);ofDrawBitmapString(mqtt.status()+" | "+mqtt.lastPublished,20,y+83);ofSetColor(180);ofDrawBitmapString(configStatus+" | Coverage = matching depth pixels / entire area. No person recognition.",20,y+106);
 std::string error;{std::lock_guard<std::mutex> lock(log->mutex);error=log->lastError;}if(!error.empty()){ofSetColor(240,150,130);ofDrawBitmapString("Driver: "+error.substr(0,150),20,y+134);}
 drawButton({float(ofGetWidth()-395),10,150,27},"Sensor: Kinect "+ofToString(cameraGeneration));drawButton({float(ofGetWidth()-235),10,140,27},"MQTT Settings");drawButton({float(ofGetWidth()-85),10,65,27},"Help H");drawDialogs();drawSensorDialog();
}
void ofApp::commitName(){if(selected<0||selected>=int(areas.size()))return;
 if(nameDraft.empty()){configStatus="Name cannot be empty";return;}
 for(const auto& a:areas)if(a.id!=areas[selected].id&&a.label()==nameDraft){configStatus="Name already used";return;}
 areas[selected].name=nameDraft;editingName=false;saveAreas();publishAreas();}
void ofApp::keyPressed(int key){try{
 if(showSensor){if(key==OF_KEY_ESC||key=='k'||key=='K'){showSensor=false;deviceDropdown=false;}return;}
 if(showHelp){if(key=='h'||key=='H'||key==OF_KEY_ESC)showHelp=false;return;}
 if(showMqtt){if(key==OF_KEY_ESC){showMqtt=false;return;}if(key==OF_KEY_TAB){settingsField=(settingsField+1)%5;settingsSelectAll=true;return;}if(key==OF_KEY_RETURN){saveMqttSettings();return;}
  auto& text=mqttDraft[settingsField];if((ofGetKeyPressed(OF_KEY_SUPER)||ofGetKeyPressed(OF_KEY_CONTROL))&&(key=='a'||key=='A')){settingsSelectAll=true;return;}
  if((ofGetKeyPressed(OF_KEY_SUPER)||ofGetKeyPressed(OF_KEY_CONTROL))&&(key=='v'||key=='V')){auto pasted=ofGetWindowPtr()->getClipboardString();if(pasted.find_first_of("\r\n")==std::string::npos&&pasted.find('\0')==std::string::npos&&(settingsField!=1||pasted.find_first_not_of("0123456789")==std::string::npos)){if(settingsSelectAll)text.clear();text+=pasted;text=text.substr(0,256);settingsSelectAll=false;}return;}
  if(key==OF_KEY_BACKSPACE||key==OF_KEY_DEL){if(settingsSelectAll)text.clear();else if(!text.empty())text.pop_back();settingsSelectAll=false;return;}
  if(key>=32&&key<127){if(settingsField==1&&(key<'0'||key>'9'))return;if(text.size()<256||settingsSelectAll){if(settingsSelectAll)text.clear();text+=char(key);settingsSelectAll=false;}}return;}
 if(!editingName&&(key=='k'||key=='K')){showSensor=true;return;}
 if(!editingName&&(key=='h'||key=='H')){showHelp=true;return;}
 if(!editingName&&(key=='p'||key=='P')){openMqttSettings();return;}

 if(editingName){if(key==OF_KEY_RETURN||key==OF_KEY_TAB){commitName();return;}if(key==OF_KEY_ESC){editingName=false;return;}if(key==OF_KEY_BACKSPACE||key==OF_KEY_DEL){if(!nameDraft.empty())nameDraft.pop_back();return;}if(key>=32&&key<127&&nameDraft.size()<24){char c=char(key);if(c>='A'&&c<='Z')c+=32;if((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c=='-')nameDraft+=c;else configStatus="Names: a-z, 0-9, dash or underscore";}return;}
 if(key=='b'||key=='B')areaTool=5;
 if(key=='x'||key=='X')areaTool=4;
 if(key=='q'||key=='Q')areaTool=0;if(key=='r'||key=='R')areaTool=1;if(key=='o'||key=='O')areaTool=2;if(key=='l'||key=='L')areaTool=3;
 if(key=='s'||key=='S')saveAreas();
 if((key==OF_KEY_DEL||key==OF_KEY_BACKSPACE)&&selected>=0){areas.erase(areas.begin()+selected);selected=areas.empty()?-1:std::min(selected,int(areas.size())-1);saveAreas();publishAreas();}
 if(key=='m'||key=='M'){viewMode=viewMode==1?0:1;if(viewMode==1)buildOverlay();}

 if(key=='z'||key=='Z'){stripes=!stripes;renderDepth();}
 if(key=='1')find();if(key=='2')open();if(key=='3'){start(true,true);viewMode=1;if(streaming)buildOverlay();}
 if(key=='c'||key=='C'){if(!streaming||!rgbEnabled)start(true,true);viewMode=2;}
 if(key=='d'||key=='D'){if(!streaming||!depthEnabled)start(true,true);viewMode=0;}if(key=='4'){stop();status="Streams stopped.";}if(key=='0')close();
 }catch(const std::exception& e){status=std::string("Error: ")+e.what();}}
void ofApp::exit(){if(settingsDirty)saveAreas();for(auto& a:areas)a.active=false;publishAreas();mqtt.stop();close();context.reset();libfreenect2::setGlobalLogger(nullptr);}

void ofApp::connectMqtt(){
 const auto error=mqttSettings.validate();if(!error.empty()){configStatus=error;return;}
 auto ca=std::filesystem::path(ofFilePath::getCurrentExeDir())/"../Resources/certificates/cacert.pem";
 if(!std::filesystem::exists(ca))ca="/etc/ssl/cert.pem";
 mqtt.start(mqttSettings.host,mqttSettings.port,mqttSettings.topicPrefix,mqttSettings.username,mqttSettings.password,ca.string());
}
void ofApp::openMqttSettings(){
 editingName=false;showHelp=false;showMqtt=true;settingsField=0;settingsSelectAll=true;
 mqttDraft={mqttSettings.host,std::to_string(mqttSettings.port),mqttSettings.username,mqttSettings.password,mqttSettings.topicPrefix};mqttSettingsMessage="";
}
void ofApp::saveMqttSettings(){
 MqttSettings next;next.host=mqttDraft[0];next.username=mqttDraft[2];next.password=mqttDraft[3];next.topicPrefix=mqttDraft[4];
 try{size_t used=0;next.port=std::stoi(mqttDraft[1],&used);if(used!=mqttDraft[1].size())throw std::invalid_argument("port");}catch(...){mqttSettingsMessage="Enter a valid port (1-65535)";return;}
 mqttSettingsMessage=next.validate();if(!mqttSettingsMessage.empty())return;
 if(!next.topicPrefix.empty()&&next.topicPrefix.back()!='/')next.topicPrefix+='/';
 try{if(!ofSavePrettyJson("mqtt.json",next.json())){mqttSettingsMessage="Could not save mqtt.json";return;}
  // MQTT passwords are user settings, never part of the public distribution defaults.
  std::filesystem::permissions(ofToDataPath("mqtt.json",true),std::filesystem::perms::owner_read|std::filesystem::perms::owner_write,std::filesystem::perm_options::replace);
 }catch(...){mqttSettingsMessage="Could not save private MQTT settings";return;}
 mqttSettings=next;connectMqtt();mqttSettingsMessage="Saved. "+mqtt.status();showMqtt=false;configStatus="MQTT settings saved; reconnecting";
}
void ofApp::openSettingsFolder(){
 const std::string path=ofToDataPath("",true);pid_t process;
 char* args[]={const_cast<char*>("/usr/bin/open"),const_cast<char*>(path.c_str()),nullptr};
 if(posix_spawn(&process,"/usr/bin/open",nullptr,nullptr,args,environ)==0){int result=0;waitpid(process,&result,0);if(result!=0)mqttSettingsMessage="Could not open settings folder";}
 else mqttSettingsMessage="Could not open settings folder";
}
void ofApp::drawDialogs(){
 if(!showHelp&&!showMqtt)return;
 ofPushStyle();ofEnableAlphaBlending();ofSetColor(0,0,0,185);ofFill();ofDrawRectangle(0,0,ofGetWidth(),ofGetHeight());
 if(showMqtt){const float x=(ofGetWidth()-760)/2.f,y=(ofGetHeight()-590)/2.f;
  ofSetColor(38);ofDrawRectRounded(x,y,760,590,10);ofSetColor(245);ofDrawBitmapString("MQTT SETTINGS",x+20,y+30);
  const std::array<std::string,5> labels={"Server","Port","Username (optional)","Password (optional)","Topic root"};
  for(int i=0;i<5;++i){ofSetColor(220);ofDrawBitmapString(labels[i],x+20,y+99+i*58);drawButton({x+190,y+75+i*58,540,37},i==3?std::string(std::min(size_t(60),mqttDraft[i].size()),'*'):mqttDraft[i].substr(mqttDraft[i].size()>60?mqttDraft[i].size()-60:0),settingsField==i);if(settingsField==i&&settingsSelectAll){ofNoFill();ofSetColor(240,200,255);ofDrawRectangle(x+193,y+78+i*58,534,31);ofFill();}}
  ofSetColor(210);ofDrawBitmapString(mqttDraft[1]=="8883"?"TLS enabled: certificate and hostname verification required":"Plain MQTT (1883 standard). Port 8883 automatically enables TLS.",x+20,y+398);
  ofDrawBitmapString("Empty username/password = no authentication. Tab moves between fields.",x+20,y+425);
  ofDrawBitmapString("Password is saved locally in mqtt.json (owner access only).",x+20,y+450);
  ofSetColor(245,190,100);ofDrawBitmapString(mqttSettingsMessage,x+20,y+480);
  drawButton({x+20,y+510,200,38},"Save + Connect");drawButton({x+240,y+510,240,38},"Open settings folder");drawButton({x+520,y+510,210,38},"Cancel / Esc");
  ofSetColor(175);ofDrawBitmapString(mqtt.status(),x+20,y+573);
 }else{const float x=(ofGetWidth()-1000)/2.f,y=(ofGetHeight()-690)/2.f;
  ofSetColor(38);ofDrawRectRounded(x,y,1000,690,10);ofSetColor(245);
  const std::string text=std::string("SPACE INPUT MAPPING ")+appVersion+"  |  HELP\n\n"
   "Built with C++ / openFrameworks and libfreenect2. Kinect 1 / Xbox 360 and Kinect 2 / Xbox One.\n\n"
   "START: Connect Kinect power + USB. A single camera starts automatically in Depth.\n"
   "VIEWS: C RGB, D Depth, M Mix/Depth. Mix uses RGB as an approximate visual reference.\n"
   "4 stops streams. 0 closes USB. Help: H. MQTT Settings: P. Sensor + Kinect 1 tilt: K.\n\n"
   "AREAS: R Rectangle, O Circle, L Axis rectangle, X XY rectangle, B Blobs.\n"
   "Q selects/moves. Click an area or its list entry. Delete removes the selected area.\n"
   "Edit NAME / MQTT TOPIC, then Save or Enter. Names: a-z, 0-9, dash, underscore.\n\n"
   "DETECTION: Near-Far defines accepted distances in metres. Exclude the background!\n"
   "Required coverage = matching depth pixels / ALL pixels inside the area.\n"
   "Yellow pixels contribute but coverage is below threshold; green means reached.\n"
   "Missing depth cannot contribute. A 100% threshold is sensitive to missing pixels.\n"
   "Any object can contribute; this is pixel/centroid detection, not person recognition.\n\n"
   "POSITION: Axis A=0, B=1. XY: left/top=0, right/bottom=1. Red marker = position.\n"
   "All matching pixels contribute to one centroid. Smoothing: 90% previous + 10% new.\n"
   "BLOBS: draw a rectangle; set Near/Far and minimum native depth pixels.\n"
   "Each visible blob publishes root/name/ID: X Y (0..1).\n"
   "No messages while missing; ID expires after 250 ms. Positions use 90/10 smoothing.\n"
   "MQTT: binary areas -> root/name (0 or 1). Axis/XY -> root/name/active (0 or 1)\n"
   "and root/name/position (one number, or X Y separated by a space). Maximum 20 Hz.\n"
   "Position is held while inactive: use /active. Only changed rounded values are sent.\n\n"
   "SETTINGS: Open MQTT Settings -> Open settings folder. mqtt.json = connection;\n"
   "areas.json = areas. Packaged app: ~/Library/Application Support/Space Input Mapping/\n"
   "You can edit JSON manually: quit first, edit, then restart. The app contains only\n"
   "first-launch defaults. Active settings are outside the app; updates preserve them.\n\n"
   "Port 1883 = plain MQTT; 8883 = TLS. Username/password optional. See read_me.md.\n\n"
   "Press H or Escape, or click anywhere, to close this help.";
  ofDrawBitmapString(text,x+22,y+30);
 }
 ofPopStyle();
}

void ofApp::selectCamera(int generation){
 if(cameraGeneration==generation)return;
 close();cameraGeneration=generation;depthWidth=generation==1?640:512;depthHeight=generation==1?480:424;colorWidth=generation==1?640:1920;colorHeight=generation==1?480:1080;
 rawDepth.clear();rgbTexture.clear();depthTexture.clear();matchingMesh.clear();overlayMesh.clear();rgbTimes.clear();depthTimes.clear();mixMappingReady=false;driverRgbFps=driverDepthFps=0;rgbCount=depthCount=0;
 for(auto& area:areas){area.setResolution(depthWidth,depthHeight);area.rebuildMask();area.active=area.candidate=false;area.hits=0;area.coverage=0;}
 tiltMessage="";publishAreas();
}
void ofApp::stepTilt(float delta){
 if(cameraGeneration==1&&kinect1.isConnected()&&!tiltCommanded){const float current=kinect1.getCurrentCameraTiltAngle();
  if(!std::isfinite(current)||current< -27||current>27){tiltMessage="Measured angle outside range: choose Level or an absolute target.";return;}
  tiltTarget=current;
 }
 setTilt(tiltTarget+delta);
}
void ofApp::setTilt(float angle){
 if(cameraGeneration!=1||!kinect1.isConnected()){tiltMessage="Open Kinect 1 first (2, then 3).";return;}
 if(!kinect1.hasCamTiltControl()){tiltMessage="This device/adapter does not expose a tilt motor.";return;}
 angle=std::round(std::clamp(angle,-27.f,27.f));
 if(kinect1.setCameraTiltAngle(angle)){tiltTarget=angle;tiltCommanded=true;tiltMessage="Tilt requested. Recheck area placement after moving the camera.";}
 else tiltMessage="Tilt command could not be queued.";
}
void ofApp::drawSensorDialog(){
 if(!showSensor)return;
 ofPushStyle();ofEnableAlphaBlending();ofFill();ofSetColor(0,0,0,185);ofDrawRectangle(0,0,ofGetWidth(),ofGetHeight());
 const float x=(ofGetWidth()-760)/2.f,y=(ofGetHeight()-420)/2.f;ofSetColor(38);ofDrawRectRounded(x,y,760,420,10);ofSetColor(245);ofDrawBitmapString("SENSOR SETTINGS",x+25,y+30);
 drawButton({x+25,y+75,550,40},chosenDevice>=0&&chosenDevice<int(cameraDevices.size())?cameraDevices[chosenDevice].label()+"  v":(cameraDevices.empty()?"No Kinect found":"Choose a connected Kinect  v"),deviceDropdown);drawButton({x+590,y+75,145,40},"Refresh");
 ofSetColor(210);ofDrawBitmapString(cameraGeneration==1?"640 x 480 depth + RGB. Device selection starts capture automatically.":"512 x 424 depth + 1920 x 1080 RGB. GPU decoder. No tilt motor.",x+25,y+148);
 const bool enabled=cameraGeneration==1&&kinect1.isConnected()&&kinect1.hasCamTiltControl();
 ofSetColor(enabled?ofColor(240):ofColor(145));ofDrawBitmapString(enabled?std::string("TILT: target ")+(tiltCommanded?ofToString(tiltTarget,0)+" deg":"not set")+" | measured "+ofToString(kinect1.getCurrentCameraTiltAngle(),1)+" deg":"TILT: available only with a connected Kinect 1 and working motor.",x+25,y+185);
 drawButton({x+25,y+210,160,38},"Down (-2 deg)");drawButton({x+205,y+210,160,38},"Level (0 deg)");drawButton({x+385,y+210,160,38},"Up (+2 deg)");
 ofSetColor(enabled?ofColor(200,140,235):ofColor(90));ofDrawRectangle(x+25,y+290,710,5);ofDrawCircle(x+25+(std::clamp(tiltTarget,-27.f,27.f)+27)/54*710,y+292,7);
 ofSetColor(210);ofDrawBitmapString("-27 deg                  Absolute target angle                  +27 deg",x+25,y+278);ofDrawBitmapString(tiltMessage,x+25,y+333);
 drawButton({x+25,y+355,710,38},"Close / Esc");
 if(deviceDropdown){const int count=std::min(6,int(cameraDevices.size())-deviceListOffset);for(int i=0;i<count;++i)drawButton({x+25,y+115+i*32,710,32},cameraDevices[deviceListOffset+i].label(),chosenDevice==deviceListOffset+i);if(cameraDevices.size()>6)drawButton({x+25,y+115+count*32,710,32},"More devices...");}
 ofPopStyle();
}

void ofApp::refreshDevices(bool autoConnect){
 const int previousGeneration=cameraGeneration;const std::string previousSerial=serial;
 close();cameraDevices.clear();chosenDevice=-1;deviceDropdown=false;
 try{
  for(const auto& item:ofxKinect::getDeviceSerials())cameraDevices.push_back({1,item.first,item.second});
  const int count=context->enumerateDevices();for(int i=0;i<count;++i)cameraDevices.push_back({2,i,context->getDeviceSerialNumber(i)});
 }catch(const std::exception& e){status=std::string("Device scan failed: ")+e.what();return;}
 const int preferred=preferredCamera(cameraDevices,previousGeneration,previousSerial);
 if(preferred>=0){chooseDevice(preferred,autoConnect);return;}
 rawDepth.clear();rgbTexture.clear();depthTexture.clear();matchingMesh.clear();overlayMesh.clear();rgbTimes.clear();depthTimes.clear();driverRgbFps=driverDepthFps=0;
 for(auto& area:areas){area.active=area.candidate=false;area.coverage=0;area.blobs.clear();}
 status=cameraDevices.empty()?"No Kinect found. Connect power/USB, then Refresh in Sensor Settings.":"Multiple Kinects found. Choose a device in Sensor Settings (K).";
 if(!cameraDevices.empty())showSensor=true;
}
void ofApp::chooseDevice(int index,bool autoConnect){
 if(index<0||index>=int(cameraDevices.size()))return;
 const auto selectedDevice=cameraDevices[index];close();selectCamera(selectedDevice.generation);chosenDevice=index;serial=selectedDevice.serial;kinect1Index=selectedDevice.index;deviceDropdown=false;
 status=selectedDevice.label()+" selected";
 if(autoConnect){open();if(cameraGeneration==1?kinect1.isConnected():device!=nullptr)start(true,true);}
 saveAreas();
}
