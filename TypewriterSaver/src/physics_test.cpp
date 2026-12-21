#include "physics.hpp"
#include <iostream>
int main(){Machine m;for(int i=0;i<8000*60;i++)m.step();
 std::cout<<"hits="<<m.hits<<" bells="<<m.bells<<" returns="<<m.returns<<" typos="<<m.typos<<" impulse_error="<<m.error<<" trial_overshoot="<<m.trial<<" energy="<<m.peak<<"\n";
 if(m.bad||m.hits!=72||m.bells!=2||m.returns!=2||m.error>1e-12||m.trial>.003)return 1;
 for(int i=0;i<8000*3600;i++)m.step();
 std::cout<<"long_run="<<m.t<<" page="<<m.page<<" hits="<<m.hits<<" finite="<<!m.bad<<"\n";
 return m.bad||m.page<1||m.hits<1000?1:0;
}
