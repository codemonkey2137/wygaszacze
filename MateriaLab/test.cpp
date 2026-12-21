#include "solver.hpp"
#include <chrono>
#include <iostream>
#include <fstream>
int main(int argc,char** argv){
 using namespace materia;bool all=true;int steps=argc>1?std::max(1,std::atoi(argv[1])):360;
 for(int k=0;k<12;k++){auto begin=std::chrono::steady_clock::now();Solver s(k);auto before=s.mass();bool ok=true;uint64_t hash=0;double maxDrift=0;auto snapshot=s.render();bool changed=false;
  for(int n=0;n<steps;n++){s.clock(21*3600+37*60+n/120);s.step();if(n%30==0){ok=ok&&s.finite();if(k==0||k==1||k==6)maxDrift=std::max(maxDrift,std::abs(s.mass()-before)/std::max(1.,std::abs(before)));}}
  const auto& pixels=s.render();for(size_t i=0;i<pixels.size();i++){hash=hash*1099511628211ULL^pixels[i];if(pixels[i]!=snapshot[i])changed=true;}
  ok=ok&&s.finite()&&changed&&((k!=0&&k!=1&&k!=6)||maxDrift<.001);
  std::cout<<names[k]<<" finite="<<s.finite()<<" changed="<<changed<<" max_mass_relative="<<maxDrift<<" hash="<<hash<<" ms="<<std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-begin).count()<<" "<<(ok?"PASS":"FAIL")<<"\n";
  if(argc>2){std::ofstream f(std::string(argv[2])+"/"+names[k]+".ppm",std::ios::binary);f<<"P6\n"<<W<<" "<<H<<"\n255\n";for(auto c:pixels){char p[3]={char(c>>16),char(c>>8),char(c)};f.write(p,3);}}
  all&=ok;
 }return all?0:1;
}
