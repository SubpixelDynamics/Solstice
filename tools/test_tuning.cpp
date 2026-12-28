// Build from the project root using tools\test_tuning.cmd.
// Exercise the same clipped geometry as Sun Vault without opening DirectDraw.
#define main benchmark_main
#include "../src/probe.cpp"
#undef main

int main(){
    makeCases();preset(0);
    _controlfp(_PC_53|_RC_NEAR,_MCW_PC|_MCW_RC);
    normalizeScene();
    for(int detail=0;detail<=1;detail++){
        for(extended=0;extended<=1;extended++){
            preset(0);choice[DETAIL]=detail;choice[REFLECT]=1;
            plan();
            for(int k=0;k<630;k++){
                if(!Vault::prepare(cases,k/629.f))return 9;
                for(int m=0;m<28;m++){
                    int n=Vault::count[m];
                    if(n%3||n>12288||(n&&(m==13||(m>=15&&m<=23))))return 10;
                    if(n&&!active[m==27?23:m])return 11;
                    for(int j=0;j<n;j++){
                        C3D_VTCF &v=Vault::vertex(m,j);
                        if(!(v.x>=0&&v.x<=640&&v.y>=0&&v.y<=480&&v.w>0))return 12;
                    }
                }
            }
            printf("PASS detail %d range %d 630 frames\n",detail,extended);
        }
    }
    for(int ext=0;ext<=1;ext++){
        extended=ext;
        int tris8=0,tris400=0;
        preset(1);normalizeScene();plan();
        for(int k=0;k<72;k++){
            if(!Vault::prepare(cases,k/71.f))return 13;
            for(int m=0;m<28;m++){
                int n=Vault::count[m];
                if(n%3||n>12288)return 14;
                for(int j=0;j<n;j++){
                    C3D_VTCF &v=Vault::vertex(m,j);
                    if(!(v.x>=0&&v.x<=640&&v.y>=0&&v.y<=480&&v.w>0))return 15;
                }
            }
            tris8+=Vault::count[6]/3;
        }
        change(PARTICLES,8);plan();
        for(int k2=0;k2<72;k2++){
            if(!Vault::prepare(cases,k2/71.f))return 16;
            for(int m=0;m<28;m++){
                int n=Vault::count[m];
                if(n%3||n>12288)return 17;
                for(int j=0;j<n;j++){
                    C3D_VTCF &v=Vault::vertex(m,j);
                    if(!(v.x>=0&&v.x<=640&&v.y>=0&&v.y<=480&&v.w>0))return 18;
                }
            }
            tris400+=Vault::count[6]/3;
        }
        if(tris400<=tris8)return 19;
        printf("PASS preset 8 and particles 400 range %d fx_tris %d -> %d\n",extended,tris8,tris400);
    }
    return 0;
}
