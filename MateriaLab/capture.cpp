#include "solver.hpp"
#include <fstream>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <stdexcept>
int main(int argc,char**argv){
 using namespace materia;
 if(argc!=3)return 2;
 int mode=std::stoi(argv[1]); if(mode<0||mode>=12)return 2;
 std::filesystem::create_directories(argv[2]);
 Solver s(mode);
 for(int i=0;i<180;i++){s.clock(21*3600+37*60);s.step();}
 for(int i=0;i<120;i++){
  for(int j=0;j<6;j++){s.clock(21*3600+37*60+i/20);s.step();}
  if(!s.finite())return 3;
  const auto& pix=s.render();
  std::ostringstream name;name<<argv[2]<<"/"<<std::setw(4)<<std::setfill('0')<<i<<".ppm";
  std::ofstream f(name.str(),std::ios::binary);f<<"P6\n"<<W<<" "<<H<<"\n255\n";
  for(auto p:pix){char b[3]={char(p>>16),char(p>>8),char(p)};f.write(b,3);}
  if(!f)return 4;
 }
}
