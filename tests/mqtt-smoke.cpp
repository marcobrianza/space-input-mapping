#include "../app/src/MqttOutput.h"
#include <thread>
#include <iostream>
int main(){MqttOutput m;m.start("mqtt.marcobrianza.it",1883,"naba/kinect/");for(int i=0;i<450;i++){m.update({i>=60&&i<120,false,false});if(i%20==0)std::cout<<m.status()<<" "<<m.lastPublished<<std::endl;std::this_thread::sleep_for(std::chrono::milliseconds(100));}}
