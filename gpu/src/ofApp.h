#pragma once
#include "ofMain.h"
#include "ofxKinect.h"
#include "DeviceChoice.h"
#include "DepthDiagnostic.h"
#include "Area.h"
#include "MqttOutput.h"
#include "MqttSettings.h"
#include <libfreenect2/registration.h>
#include <deque>
#include <atomic>
#include <libfreenect2/libfreenect2.hpp>
#include <libfreenect2/frame_listener_impl.h>
#include <libfreenect2/packet_pipeline.h>
#include <libfreenect2/logger.h>
#include <mutex>
#include <fstream>
struct DebugLog {std::mutex mutex;std::string lastError;};
class FileLogger:public libfreenect2::Logger {
 std::shared_ptr<DebugLog> state;std::ofstream file;
public:
 FileLogger(std::shared_ptr<DebugLog> s,const std::string& path):state(s),file(path){level_=Debug;}
 void log(Level level,const std::string& message)override {std::lock_guard<std::mutex> lock(state->mutex);file<<level2str(level)<<": "<<message<<std::endl;if(level<=Error)state->lastError=message;}
};
class MeteredListener:public libfreenect2::SyncMultiFrameListener {
public:
 std::atomic<uint64_t> received{0};
 unsigned wanted;
 explicit MeteredListener(unsigned types):SyncMultiFrameListener(types),wanted(types){}
 bool onNewFrame(libfreenect2::Frame::Type type,libfreenect2::Frame* frame)override{if(wanted&unsigned(type))++received;return SyncMultiFrameListener::onNewFrame(type,frame);}
};
class ofApp:public ofBaseApp {
 ofxKinect kinect1;int cameraGeneration=2,depthWidth=512,depthHeight=424,colorWidth=1920,colorHeight=1080;
 std::vector<CameraDevice> cameraDevices;int chosenDevice=-1,kinect1Index=0,deviceListOffset=0;bool deviceDropdown=false;
 void refreshDevices(bool autoConnect);void chooseDevice(int index,bool autoConnect);
 bool showSensor=false,tiltCommanded=false;float tiltTarget=0;std::string tiltMessage;
 void selectCamera(int generation);void setTilt(float angle);void stepTilt(float delta);void drawSensorDialog();
 std::shared_ptr<DebugLog> log=std::make_shared<DebugLog>();
 std::unique_ptr<libfreenect2::Freenect2> context;
 libfreenect2::Freenect2Device* device=nullptr;
 std::unique_ptr<MeteredListener> rgbListener,depthListener;
 std::unique_ptr<libfreenect2::Registration> registration;
 std::unique_ptr<libfreenect2::Frame> undistorted;
 float overlayMs=0,depthMs=0,driverRgbFps=0,driverDepthFps=0,rateTime=0;uint64_t rateRgb=0,rateDepth=0;
 ofVboMesh matchingMesh;std::vector<unsigned char> matchingPixels;
 ofVboMesh overlayMesh;ofRectangle unionBounds{0,0,1920,1080};
 bool editingName=false;std::string nameDraft;void commitName();
 std::vector<DetectionArea> areas;MqttOutput mqtt;MqttSettings mqttSettings;
 bool showHelp=false,showMqtt=false,settingsSelectAll=false;int settingsField=0;
 std::array<std::string,5> mqttDraft;std::string mqttSettingsMessage;
 void openMqttSettings();void saveMqttSettings();void connectMqtt();void drawDialogs();void openSettingsFolder();
 int selected=-1,nextAreaId=1,areaTool=0,viewMode=0,dragControl=0;
 bool drawingArea=false,movingArea=false,settingsDirty=false;
 glm::vec2 areaStart,lastDrag;DetectionArea preview;
 std::string configStatus="Draw an area in Depth or Mix view";
 ofRectangle viewBounds,depthImageBounds;float inspectorX=1080;
 glm::vec2 mixDepthOrigin{0};float mixDepthScale=1;bool mixMappingReady=false;
 void prepareAreaMapping();glm::vec2 areaToColor(glm::vec2 p,float distance)const;
 float surfaceDepth(glm::vec2 p)const;
 void evaluateAreas();void publishAreas();void saveAreas();void loadAreas();void drawArea(const DetectionArea&,bool selected=false);void drawInspector();
 void adjustControl(int x);bool depthPoint(int x,int y,glm::vec2& point,float reference=0)const;
 void drawButton(const ofRectangle& r,const std::string& text,bool active=false);
 bool combined=true;float depthAlpha=0.45f;bool draggingAlpha=false;
 void buildOverlay();void computeUnionBounds();
 void drawCombined(const ofRectangle& bounds);void setAlphaFromMouse(int x);
 ofTexture rgbTexture,depthTexture;ofPixels rgbPixels,depthPixels;
 std::string serial,status="1: scan for Kinect"; bool streaming=false,rgbEnabled=false,depthEnabled=false;
 bool stripes=true;
 std::deque<float> rgbTimes,depthTimes;
 std::vector<float> rawDepth;
 std::array<int,4> depthKinds{};float measuredMin=0,measuredMax=0;
 void renderDepth();
 float fps(const std::deque<float>& samples) const;
 uint64_t rgbCount=0,depthCount=0;float lastRgb=0,lastDepth=0;
 void find();void open();void start(bool color,bool depth);void stop();void close();
 void panel(const ofTexture& texture,const ofRectangle& bounds,const std::string& label);
public:
 void setup()override;void update()override;void draw()override;
 void mousePressed(int x,int y,int button)override;void mouseDragged(int x,int y,int button)override;void mouseReleased(int x,int y,int button)override;
 void keyPressed(int key)override;void exit()override;
};
