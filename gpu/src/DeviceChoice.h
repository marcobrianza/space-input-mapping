#pragma once
#include <string>
#include <vector>
#include <algorithm>
struct CameraDevice {
 int generation=2,index=0;std::string serial;
 std::string label()const{return "Kinect "+std::to_string(generation)+" | "+(serial.empty()?"no serial":serial)+" | #"+std::to_string(index+1);}
};
inline bool persistentSerial(const std::string& serial){return !serial.empty()&&serial.find_first_not_of('0')!=std::string::npos;}
inline int preferredCamera(const std::vector<CameraDevice>& devices,int generation,const std::string& serial){
 if(devices.size()==1)return 0;
 if(!persistentSerial(serial))return -1;
 int match=-1;
 for(size_t i=0;i<devices.size();++i)if(devices[i].generation==generation&&devices[i].serial==serial){if(match!=-1)return -1;match=int(i);}
 return match;
}
