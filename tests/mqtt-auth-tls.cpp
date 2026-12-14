#include "../gpu/src/MqttOutput.h"
#include <thread>
#include <iostream>
int main(int argc,char** argv){
 if(argc!=5)return 2;MqttOutput m;m.start("127.0.0.1",std::stoi(argv[1]),"test/","test-user",argv[2],argv[3]);
 for(int i=0;i<120;++i){m.update(std::vector<MqttOutput::AreaState>{{true,true,.25f,1,"xy",true,.75f}});if(m.lastPublished!="-"){std::cout<<"published";return std::string(argv[4])=="yes"?0:1;}std::this_thread::sleep_for(std::chrono::milliseconds(20));}
 std::cout<<m.status();return std::string(argv[4])=="no"?0:1;
}
