#include "../gpu/src/DeviceChoice.h"
#include <cassert>
int main(){
 assert(preferredCamera({},1,"a")==-1);
 std::vector<CameraDevice> devices={{1,0,"a"}};
 assert(preferredCamera(devices,2,"missing")==0);
 devices.push_back({2,0,"b"});assert(preferredCamera(devices,2,"b")==1);
 assert(preferredCamera(devices,1,"missing")==-1);assert(preferredCamera(devices,1,"")==-1);
 devices.push_back({1,1,"a"});assert(preferredCamera(devices,1,"a")==-1);
 assert(preferredCamera({{1,0,"000000"},{1,1,"000000"}},1,"000000")==-1);
 assert(preferredCamera({{1,0,"same"},{2,0,"same"}},2,"same")==1);
 assert(!persistentSerial("")&&!persistentSerial("000000")&&persistentSerial("01234"));
}
