// Read-only indexed static commands. Dynamic markers regenerate the moving pieces.
struct Surface {
    WORD index[4];
    int material;
    unsigned tint;
    float us,vs,du,dv;
};
struct LightPoint {V world;float ambient,cosZ,sinZ;};
struct Route {
    int points,faces,steps;
    int start[2][711]; // 630 long + 72 short + 8 capture views, plus sentinel
    unsigned sky[2][710][15];
    BYTE moteSkip[2][710][56];
    BYTE partial[2][710][128]; // high nibble = emitted count, low = rejected triangles
    BYTE reflection[2][710][32]; // reflected face ordinals, including clipped faces
    LightPoint point[16384];
    Surface face[8192];
    WORD step[3000000];
};
static Route route;
enum PathFlags { PARTIAL=1, MIRROR_MASK=2, RINGS=4, SPRITES=8, ALL_LIVE=15, PACKED=16 };
static int pathFlags,mirrorOrdinal;
static const BYTE *mirrorMask;
#ifdef ROUTE_COMPILER
static int bakingMirror;
static void bakeReflection(int,V,V,V,V,unsigned,float,float,float,float);
#endif
static int visibility=3;
static int frameIndex=-1,stamp;
static const Surface *batchFace;
struct Cached {
    V p;
    float shade,sx,sy,sz,hw,alpha;
    int frame;
    unsigned char clip;
};
static Cached transformed[16384];
static float flickerC,flickerS;
static inline unsigned char pointClip(const V &p){
    return (unsigned char)((p.z-.55f<0)|
        ((p.z*320.0f-p.x*382.0f<0)<<1)|
        ((p.z*320.0f+p.x*382.0f<0)<<2)|
        ((p.z*240.0f-p.y*382.0f<0)<<3)|
        ((p.z*240.0f+p.y*382.0f<0)<<4));
}
static inline const Cached *cachedIndex(int i){
    Cached &out=transformed[i];
    if(out.frame!=stamp){
        const LightPoint &v=route.point[i];
        out.p=camera(v.world);
        out.shade=v.ambient+.13f*(v.cosZ*flickerC-v.sinZ*flickerS);
        unsigned char c=pointClip(out.p);
        out.clip=c;
        if(!c){
            Point q;q.p=out.p;q.u=0.0f;q.v=0.0f;
            C3D_VTCF pv;
            project(pv,out.p,1.0f/out.p.z,q);
            out.sx=pv.x;out.sy=pv.y;out.sz=pv.z;out.hw=pv.w;
            out.alpha=255.0f*(1.0f-.74f*clamp((out.p.z-12.0f)*(1.0f/55.0f)));
        }
        out.frame=stamp;
    }
    return &out;
}
static inline V cachedPoint(int k){
    return cachedIndex(batchFace->index[k])->p;
}
#ifdef ROUTE_COMPILER
#include "../tools/coverage.h"
static int compiling;
static void bakeMote(int,V,float);
static void recordFace(int,V,V,V,V,unsigned,float,float,float,float);
#else
#include "route_id.h"
static int loadRoute(){
    char path[MAX_PATH];
    if(!GetModuleFileNameA(NULL,path,sizeof(path))||!strrchr(path,'\\')||strlen(path)>MAX_PATH-14)return 0;
    strcpy(strrchr(path,'\\')+1,"ROUTE.DAT");
    FILE *f=fopen(path,"rb");if(!f)return error("route open",errno);
    size_t n=fread(&route,1,sizeof(route),f);int extra=fgetc(f);fclose(f);
    unsigned h=2166136261u;
    for(unsigned i=0;i<n;i++){h^=((BYTE*)&route)[i];h*=16777619u;}
    if(h!=ROUTE_HASH||extra!=EOF||route.steps<1||route.steps>3000000||
       n!=sizeof(route)-sizeof(route.step)+route.steps*2)return error("route integrity",h);
    note("ROUTE vertices=%d faces=%d indices=%d hash=%08X",route.points,route.faces,route.steps,h);
    return 1;
}
#endif
// A reflected point can contribute only where its sightline intersects the canal.
// Half-spaces are linear before division, so reject only on a common outside plane.
static inline int outsideWater(const V &p){
    float den=eye.y+p.y;
    float x=p.x*eye.y+eye.x*p.y,z=p.z*eye.y+eye.z*p.y;
    return (x<-3.28f*den)|((x>3.28f*den)<<1)|((z<-14.1f*den)<<2)|((z>58.1f*den)<<3);
}
