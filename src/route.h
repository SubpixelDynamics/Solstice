// Read-only indexed static commands. Dynamic markers regenerate the moving pieces.
struct Surface {
    WORD index[4];
    int material;
    unsigned tint;
    float us,vs,du,dv;
};
struct LightPoint {V world;float ambient,cosZ,sinZ;};
// Four upper bits mark coarse/fine rejection, partial fans and full inclusion.
enum { INSIDE=4096, FACE_ID=INSIDE-1 };
struct Route {
    int points,faces,steps;
    int start[2][711]; // 630 long + 72 short + 8 capture views, plus sentinel
    unsigned sky[2][710][15];
    BYTE moteSkip[2][710][56];
    BYTE partial[2][710][128]; // high nibble = emitted count, low = rejected triangles
    BYTE reflection[2][710][32]; // reflected face ordinals, including clipped faces
    BYTE emptyMirror[2][710][32];
    BYTE planes[2][710][128]; // ordered static boundary faces after rejection
    LightPoint point[16384];
    Surface face[INSIDE];
    WORD step[3000000];
};
static Route route;
enum PathFlags { PARTIAL=1, MIRROR_MASK=2, RINGS=4, SPRITES=8, ALL_LIVE=15, PACKED=16, INTERIOR=32, EMPTY_MIRROR=64, EDGE_PLANES=128,
                 COMPACT=256, TURBO=ALL_LIVE|INTERIOR|EMPTY_MIRROR|EDGE_PLANES|COMPACT };
static int pathFlags,mirrorOrdinal,activePlanes;
// The fixed command array has room for a second, filtered index. Leave
// the original in place for the reference render and other visibility modes.
static int compactStart[2][711];
static int compactRoute(){
    int end=route.steps;
    for(int r=0;r<2;r++){
        for(int k=0;k<710;k++){
            compactStart[r][k]=end;
            for(int j=route.start[r][k];j<route.start[r][k+1];j++){
                WORD command=route.step[j];
                if(command&0xc000)continue;
                if(end>=3000000)return 0;
                route.step[end++]=command;
            }
        }
        compactStart[r][710]=end;
    }
    return 1;
}
static const BYTE *mirrorMask,*emptyMask;
#ifdef ROUTE_COMPILER
static int bakingMirror,recordedPlanes;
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
#include "seven.h"
#include "pulse.h"
static inline unsigned char pointClip(const V &p){
    if((pathFlags&PULSE)&&safeInterior(p))return 0;
    return (unsigned char)((p.z-.55f<0)|
        ((p.z*320.0f-p.x*382.0f<0)<<1)|
        ((p.z*320.0f+p.x*382.0f<0)<<2)|
        ((p.z*240.0f-p.y*382.0f<0)<<3)|
        ((p.z*240.0f+p.y*382.0f<0)<<4));
}
template<int interior> static inline const Cached *cachedIndex(int i){
    Cached &out=transformed[i];
    if(out.frame!=stamp){
        const LightPoint &v=route.point[i];
        if(pathFlags&X87)camera87(v.world,out.p);else out.p=camera(v.world);
        out.shade=(pathFlags&LIGHTING)?sharedLight(i):v.ambient+.13f*(v.cosZ*flickerC-v.sinZ*flickerS);
        unsigned char c=interior?BYTE(0):pointClip(out.p);
        out.clip=c;
        if(!c){
            Point q;q.p=out.p;q.u=0.0f;q.v=0.0f;
            C3D_VTCF pv;
            if(pathFlags&PULSE)insideProjection(pv,out.p,1.f/out.p.z);else project(pv,out.p,1.0f/out.p.z,q);
            out.sx=pv.x;out.sy=pv.y;out.sz=pv.z;out.hw=pv.w;
            out.alpha=255.0f*(1.0f-.74f*clamp((out.p.z-12.0f)*(1.0f/55.0f)));
        }
        out.frame=stamp;
    }
    return &out;
}
// Gather only this view. Boundary-only points are handled by the clipper.
static void transformBatch(int first,int last){
    static int seen[16384];
    static WORD ids[16384];int n=0;
    for(int j=first;j<last;j++){
        WORD code=route.step[j];if(!(code&INSIDE))continue;
        const Surface &f=route.face[code&FACE_ID];
        for(int k=0;k<4;k++){
            WORD id=f.index[k];
            if(seen[id]!=stamp){ids[n++]=id;seen[id]=stamp;}
        }
    }
    for(int i=0;i<n;i++)cachedIndex<1>(ids[i]);
}
static inline V cachedPoint(int k){
    return cachedIndex<0>(batchFace->index[k])->p;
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
    if(pathFlags&COMPACT){
        double start=nowMS();
        if(!compactRoute())return error("compact route capacity",route.steps);
        note("COMPACT commands=%d setup_ms=%.3f",compactStart[1][710]-route.steps,nowMS()-start);
    }
    if(pathFlags&EXPERIMENTS)initSeven();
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
