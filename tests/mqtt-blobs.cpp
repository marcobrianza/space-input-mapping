#include "../gpu/src/MqttOutput.h"
#include <thread>
int main(){MqttOutput m;m.start("127.0.0.1",18884,"check");std::this_thread::sleep_for(std::chrono::milliseconds(200));
 for(int i=0;i<10;i++){m.update(std::vector<MqttOutput::AreaState>{},{{"stage",101,.25f,.75f},{"stage",102,.8f,.2f}});std::this_thread::sleep_for(std::chrono::milliseconds(60));}
 for(int i=0;i<5;i++){m.update(std::vector<MqttOutput::AreaState>{},{{"stage",102,.9f,.3f}});std::this_thread::sleep_for(std::chrono::milliseconds(60));}
 m.update(std::vector<MqttOutput::AreaState>{});std::this_thread::sleep_for(std::chrono::milliseconds(100));
}
