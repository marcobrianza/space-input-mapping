#pragma once
#include "ofMain.h"
struct MqttSettings {
 std::string host="mqtt.marcobrianza.it",username,password,topicPrefix="naba/kinect/";int port=1883;
 bool tls()const{return port==8883;}
 std::string validate()const{
  if(host.empty()||host.find_first_of(" /\\\t\r\n")!=std::string::npos)return "Enter a server hostname, without mqtt:// or a path";
  if(port<1||port>65535)return "Port must be between 1 and 65535";
  if(topicPrefix.find_first_of("+#\r\n")!=std::string::npos)return "Topic root cannot contain MQTT wildcards (+ or #)";
  if(username.empty()&&!password.empty())return "Enter a username or clear the password";
  return "";
 }
 ofJson json()const{return {{"host",host},{"port",port},{"username",username},{"password",password},{"topic_prefix",topicPrefix}};}
 void load(const ofJson& j){host=j.value("host",host);port=j.value("port",port);username=j.value("username",std::string());password=j.value("password",std::string());topicPrefix=j.value("topic_prefix",topicPrefix);}
};
