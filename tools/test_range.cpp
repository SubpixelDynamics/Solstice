#define main solstice_main
#include "../src/probe.cpp"
#undef main
// Run from the project root with tools\test_range.cmd after building.
int main(){
 int classicJump=0;
 makeCases();preset(0);plan();
 _controlfp(_PC_53|_RC_NEAR,_MCW_PC|_MCW_RC);
 for(city=0;city<5;city++)for(extended=0;extended<=1;extended++){
   preset(0);normalizeScene();plan();
   int last=0,peak=0,delta=0,which=0;double mean=0;
   for(int i=0;i<630;i++){
     if(!Vault::prepare(cases,i/629.f))return 2;
     int n=0;for(int j=0;j<28;j++)n+=Vault::count[j]/3;
     if(n>peak)peak=n;mean+=n;
     if(i&&abs(n-last)>delta){delta=abs(n-last);which=i;}
     last=n;
   }
   // A sudden change can indicate a whole landmark switching on at once.
   if(!extended)classicJump=delta;
   else if(delta>400 || (city && delta>=classicJump))return 3;
   printf("%s %d avg %.1f peak %d jump %d at %d\n",flightNames[city],extended,mean/630,peak,delta,which);
 }
 return 0;
}
