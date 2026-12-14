#pragma once
#include <mosquitto.h>
#include <atomic>
#include <chrono>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <map>
#include <set>

// Mosquitto handles network I/O on its own thread; callbacks only update atomics.
class MqttOutput {
 mosquitto* client=nullptr;
 std::atomic<bool> connected{false};
 std::atomic<unsigned> generation{0};
 unsigned seenGeneration=0;std::atomic<int> connectionCode{0};
 bool running=false;
 struct Sent {std::string payload; int active=-1; bool continuous=false;std::string topic;};
 std::map<int,Sent> sent;
 std::map<std::string,std::string> sentBlobs;
 std::chrono::steady_clock::time_point nextPublish{};
 std::string prefix="naba/kinect/";
 std::string message="MQTT: starting";
 static void onConnect(mosquitto*,void* self,int code){
  auto& s=*static_cast<MqttOutput*>(self);s.connectionCode=code;s.connected=code==0;if(code==0)++s.generation;
 }
 static void onDisconnect(mosquitto*,void* self,int){auto& s=*static_cast<MqttOutput*>(self);s.connected=false;}
public:
 std::string lastPublished="-";
 MqttOutput()=default;
 MqttOutput(const MqttOutput&)=delete;
 MqttOutput& operator=(const MqttOutput&)=delete;
 ~MqttOutput(){stop();}
 void start(const std::string& host,int port,const std::string& topicPrefix,const std::string& username="",const std::string& password="",const std::string& caFile=""){
  stop();connectionCode=0;lastPublished="-";nextPublish={}; prefix=topicPrefix;if(!prefix.empty()&&prefix.back()!='/')prefix+='/';
  if(mosquitto_lib_init()!=MOSQ_ERR_SUCCESS){message="MQTT: initialization failed";return;}
  const auto id="space-input-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
  client=mosquitto_new(id.c_str(),true,this);
  if(!client){message="MQTT: client unavailable";mosquitto_lib_cleanup();return;}
  mosquitto_connect_callback_set(client,onConnect);mosquitto_disconnect_callback_set(client,onDisconnect);
  int rc=MOSQ_ERR_SUCCESS;
  if(!username.empty())rc=mosquitto_username_pw_set(client,username.c_str(),password.empty()?nullptr:password.c_str());
  if(rc==MOSQ_ERR_SUCCESS&&port==8883){if(caFile.empty()){message="MQTT: TLS CA certificates unavailable";return;}rc=mosquitto_tls_set(client,caFile.c_str(),nullptr,nullptr,nullptr,nullptr);if(rc==MOSQ_ERR_SUCCESS)rc=mosquitto_tls_opts_set(client,1,"tlsv1.2",nullptr);}
  if(rc!=MOSQ_ERR_SUCCESS){message=std::string("MQTT configuration: ")+mosquitto_strerror(rc);return;}
  rc=mosquitto_connect(client,host.c_str(),port,30);
  message=rc==MOSQ_ERR_SUCCESS?"MQTT: connecting...":std::string("MQTT: ")+mosquitto_strerror(rc);
  mosquitto_reconnect_delay_set(client,2,20,true);
  running=mosquitto_loop_start(client)==MOSQ_ERR_SUCCESS;
  if(!running)message="MQTT: network loop failed";
 }
 struct AreaState {bool active=false; bool continuous=false; float value=0; int id=0;std::string name;bool xy=false;float valueY=0;};
 struct BlobState {std::string area;uint64_t id;float x,y;};
 void update(const std::vector<AreaState>& states,const std::vector<BlobState>& blobs={}){
  if(!client || !connected.load())return;
  const auto current=generation.load();if(current!=seenGeneration){sent.clear();sentBlobs.clear();seenGeneration=current;}
  const auto now=std::chrono::steady_clock::now();if(now<nextPublish)return;
  nextPublish=now+std::chrono::milliseconds(50);
  auto publish=[&](const std::string& topic,const std::string& payload){
   if(mosquitto_publish(client,nullptr,topic.c_str(),int(payload.size()),payload.c_str(),1,false)!=MOSQ_ERR_SUCCESS)return false;
   lastPublished=topic+" = "+payload;return true;
  };
  std::set<std::string> blobTopics;
  for(const auto& b:blobs){const auto topic=prefix+b.area+"/"+std::to_string(b.id);blobTopics.insert(topic);std::ostringstream out;out<<std::fixed<<std::setprecision(3)<<std::clamp(b.x,0.f,1.f)<<" "<<std::clamp(b.y,0.f,1.f);const auto payload=out.str();auto it=sentBlobs.find(topic);if((it==sentBlobs.end()||it->second!=payload)&&publish(topic,payload))sentBlobs[topic]=payload;}
  for(auto it=sentBlobs.begin();it!=sentBlobs.end();)if(!blobTopics.count(it->first))it=sentBlobs.erase(it);else ++it;
  std::set<int> currentIds;for(size_t i=0;i<states.size();++i)currentIds.insert(states[i].id>0?states[i].id:int(i+1));
  for(auto it=sent.begin();it!=sent.end();){if(!currentIds.count(it->first)){const auto topic=it->second.topic;if(it->second.continuous)publish(topic+"/active","0");else publish(topic,"0");it=sent.erase(it);}else ++it;}
  for(size_t i=0;i<states.size();++i){
   const auto& state=states[i];const int id=state.id>0?state.id:int(i+1);auto& previous=sent[id];
   const auto topic=prefix+(state.name.empty()?"area"+std::to_string(id):state.name);
   if(!previous.topic.empty()&&previous.topic!=topic){publish(previous.topic+(previous.continuous?"/active":""),"0");previous=Sent{};}
   previous.topic=topic;
   std::string payload=state.active?"1":"0";
   if(state.continuous){std::ostringstream out;out<<std::fixed<<std::setprecision(3)<<std::clamp(std::isfinite(state.value)?state.value:0.f,0.f,1.f);if(state.xy)out<<" "<<std::clamp(std::isfinite(state.valueY)?state.valueY:0.f,0.f,1.f);payload=out.str();}
   if(payload!=previous.payload && publish(topic+(state.continuous?"/position":""),payload))previous.payload=payload;
   if(state.continuous && previous.active!=int(state.active) && publish(topic+"/active",state.active?"1":"0"))previous.active=state.active;
   previous.continuous=state.continuous;
  }
 }
 // Compatibility for the binary MQTT smoke test.
 void update(const std::vector<bool>& states){std::vector<AreaState> areas;for(bool active:states)areas.push_back({active,false,0});update(areas);}
 std::string status()const{return connected.load()?"MQTT: connected":(connectionCode.load()!=0?std::string("MQTT: ")+mosquitto_connack_string(connectionCode.load()):(running?"MQTT: connecting / reconnecting...":message));}
 void stop(){if(client){mosquitto_disconnect(client);if(running)mosquitto_loop_stop(client,true);running=false;mosquitto_destroy(client);client=nullptr;mosquitto_lib_cleanup();}connected=false;sent.clear();sentBlobs.clear();}
};
