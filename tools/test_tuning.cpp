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
    for(renderer=1;renderer<=2;renderer++){
        for(extended=0;extended<=1;extended++){
            preset(0);choice[DETAIL]=renderer==2;choice[REFLECT]=1;
            tune=SUN|TEX|CLEARZ|LOD;plan();
            for(int k=0;k<630;k++){
                if(!Vault::prepare(cases,k/629.f))return 9;
                for(int m=0;m<28;m++){
                    int n=Vault::count[m];
                    if(n%3||n>12288||(n&&(m==13||(m>=15&&m<=23))))return 10;
                    if(n&&!active[m==27?23:m])return 11;
                    for(int j=0;j<n;j++){
                        C3D_VTCF &v=Vault::list[m][j];
                        if(!(v.x>=0&&v.x<=640&&v.y>=0&&v.y<=480&&v.w>0))return 12;
                    }
                }
            }
            printf("PASS renderer %d range %d 630 frames\n",renderer,extended);
        }
    }
    renderer=0;
    for(int ext=0;ext<=1;ext++){
        extended=ext;
        int tris8=0,tris400=0;
        preset(1);tune=0;plan();
        for(int k=0;k<72;k++){
            if(!Vault::prepare(cases,k/71.f))return 13;
            for(int m=0;m<28;m++){
                int n=Vault::count[m];
                if(n%3||n>12288)return 14;
                for(int j=0;j<n;j++){
                    C3D_VTCF &v=Vault::list[m][j];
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
                    C3D_VTCF &v=Vault::list[m][j];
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
