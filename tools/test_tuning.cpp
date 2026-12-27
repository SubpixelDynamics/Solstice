// Build from the project root using tools\test_tuning.cmd.
// Exercise the same clipped geometry as Sun Vault without opening DirectDraw.
#define main benchmark_main
#include "../src/probe.cpp"
#undef main

int main(){
    makeCases();preset(0);
    _controlfp(_PC_53|_RC_NEAR,_MCW_PC|_MCW_RC);
    int base[630], total=0;
    for(int mode=0;mode<=5;mode++){
        static const int flags[]={0,FRONT,OCC,BAKE,LOD,511};
        tune=flags[mode];plan();
        int faces=0,removed=0,baked=0;
        for(int f=0;f<630;f++){
            if(!Vault::prepare(cases,f/629.f))return 1;
            int n=0;
            for(int m=0;m<28;m++){
                int vertices=Vault::count[m];
                if(vertices%3 || vertices>12288)return 2;
                n+=vertices/3;
                if(vertices && (tune&FRONT)){
                    Vault::frontOrder(m,vertices);
                    unsigned char used[4096]={0};
                    for(int j=0;j<vertices/3;j++){
                        int start=Vault::sorted[j];
                        if(start<0 || start>=vertices || start%3 || used[start/3]++)return 3;
                    }
                }
            }
            if(!mode)base[f]=n;
            if(mode==1 && n!=base[f])return 4;
            if(mode==3 && n+Vault::count[11]/3!=base[f])return 5;
            removed+=Vault::culled;baked+=Vault::count[11]/3;faces+=n;
        }
        printf("mask %d prepared %d culled %d baked %d\n",tune,faces,removed,baked);
        if(!mode)total=faces;
        if((tune&OCC)&&!removed)return 6;
        if((tune&BAKE)&&!baked)return 7;
        if(mode>=2&&faces>=total)return 8;
    }
    return 0;
}
