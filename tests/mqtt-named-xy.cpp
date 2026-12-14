#include "../gpu/src/MqttOutput.h"
#include <thread>
int main(){MqttOutput m;m.start("mqtt.marcobrianza.it",1883,"naba/kinect/_check/");
for(int i=0;i<100;++i){m.update(std::vector<MqttOutput::AreaState>{{true,true,.25f,1,i<60?"test_xy":"renamed_xy",true,.75f}});std::this_thread::sleep_for(std::chrono::milliseconds(25));}
}
