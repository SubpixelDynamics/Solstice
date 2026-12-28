// Offline VC6 compiler. Uses the exact game camera and clipping code.
#define ROUTE_COMPILER
#define main probe_main
#include "../src/probe.cpp"
#undef main
namespace Vault {
static int hashes[32768],points[65536];
static unsigned key(void *ptr,int n){
    unsigned h=2166136261u;
    for(int i=0;i<n;i++)h=(h^((BYTE*)ptr)[i])*16777619u;
    return h^(h>>16);
}
static WORD add(V v){
    unsigned h=key(&v,sizeof(v))&65535;
    while(points[h]){
        if(!memcmp(&v,&route.point[points[h]-1].world,sizeof(v)))return WORD(points[h]-1);
        h=(h+1)&65535;
    }
    if(route.points>=16384)exit(10);
    LightPoint &p=route.point[route.points];
    p.world=v;p.ambient=.42f+.43f*clamp((v.z-7)*.18f);
    p.sinZ=S(v.z*1.35f);p.cosZ=C(v.z*1.35f);
    points[h]=++route.points;return WORD(route.points-1);
}
#include "fine.h"
static int depthPass;
static void recordFace(int m,V a,V b,V c,V d,unsigned col,float us,float vs,float du,float dv){
    // Build coverage from all static faces before testing visibility.
    // Dynamic calls are recorded only in the second pass.
    if(depthPass){
        if(m<28){
            compiling=0;
            face(m,a,b,c,d,col,us,vs,du,dv);
            compiling=1;
        }
        return;
    }
    Surface f={{add(a),add(b),add(c),add(d)},m,col,us,vs,du,dv};
    unsigned h=key(&f,sizeof(f))&32767;
    while(hashes[h]&&memcmp(&f,&route.face[hashes[h]-1],sizeof(f)))h=(h+1)&32767;
    if(!hashes[h]){
        if(route.faces>=INSIDE)exit(11);
        route.face[route.faces]=f;hashes[h]=++route.faces;
    }
    if(fineCount>=8192)exit(13);
    fineStart[fineCount]=fineEnd[fineCount]=0;
    int skip=0;
    if(m<28){
        compiling=0;
        int before=count[m];recordedPlanes=0;
        face(m,a,b,c,d,col,us,vs,du,dv);
        finePlanes[fineCount]=BYTE(recordedPlanes);
        if(before==count[m])skip=32768;
        else {
            fineStart[fineCount]=before;fineEnd[fineCount]=count[m];
            if(!(pointClip(camera(a))|pointClip(camera(b))|pointClip(camera(c))|pointClip(camera(d))))
                skip=INSIDE;
        }
        compiling=1;
    }
    fineCount++;
    if(route.steps>=3000000||overflow)exit(12);
    route.step[route.steps++]=WORD(hashes[h]-1+skip);
}
static int compile(){
    preset(0);city=0;plan();
    width=1024;height=768;rich=1;compiling=1;
    // Fixed UV endpoints are part of the scene. Both ranges in 1.8 use
    // the same 710 x 15 sky rows (ROUTE.DAT offset 5700, commit 813a050e).
    // Repartitioning visible rectangles changes CIF interpolation rounding.
    // fineSky can still remove completely occluded spans.
    FILE *layout=fopen("tools/sky18.dat","rb");if(!layout)return 5;
    if(fread(route.sky[0],1,sizeof(route.sky[0]),layout)!=sizeof(route.sky[0])||
       fgetc(layout)!=EOF||fclose(layout))return 6;
    memcpy(route.sky[1],route.sky[0],sizeof(route.sky[0]));
    int rejected=0;
    for(extended=0;extended<=1;extended++){
        for(int k=0;k<710;k++){
            clockT=k<630?k/629.f:k<702?(k-630)/71.f:(k-702+.4f)/8;
            travel();memset(count,0,sizeof(count));
            route.start[extended][k]=route.steps;
            memset(covered,0,sizeof(covered));
            depthPass=1;world();
            memset(count,0,sizeof(count));
            fineCount=0;depthPass=0;world();finePass(k);
        }
        route.start[extended][710]=route.steps;
    }
    for(int k=0;k<route.steps;k++)if(route.step[k]&32768)rejected++;
    size_t n=sizeof(route)-sizeof(route.step)+route.steps*2;
    unsigned h=2166136261u;
    for(unsigned i=0;i<n;i++)h=(h^((BYTE*)&route)[i])*16777619u;
    FILE *out=fopen("assets/ROUTE.DAT","wb");if(!out||fwrite(&route,1,n,out)!=n||fclose(out))return 3;
    out=fopen("src/route_id.h","w");if(!out)return 4;
    fprintf(out,"#define ROUTE_HASH %uu\n",h);fclose(out);
    printf("extra faces %d occluded motes %d empty motes %d\n",extraFaces,extraMotes,emptyMotes);
    printf("sky spans %d/%d omitted, cells %d -> %d\n",spanSkip,spanCount,skyBefore,skyAfter);
    printf("%d vertices %d surfaces %d steps %d rejected\n",route.points,route.faces,route.steps,rejected);
    return 0;
}
}
int main(){_controlfp(_PC_53|_RC_NEAR,_MCW_PC|_MCW_RC);return Vault::compile();}
