#include "../Source/dsp/CenturyPreamp.h"
#include "../Source/dsp/Filters.h"
#include <cstdio>
using namespace decade;
int main(){ const double fs=176400;
 for(double pre:{0.3,0.6,0.9}){ std::printf("pre=%.1f:",pre);
 for(int k=0;k<=10;++k){ double s=k/10.0; CenturyPreamp d; d.prepare(fs); d.setParams({pre,s});
  double e=0; int N=(int)fs; for(int i=0;i<N;++i){ double x=0.15*std::sin(2*kPi*82.4*i/fs)+0.05*std::sin(2*kPi*660*i/fs); double y=d.process(x); if(i>N/2) e+=y*y;}
  std::printf(" %5.2f",std::sqrt(e/(N/2)));} std::printf("\n");}}
