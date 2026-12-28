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
// A range is usable only if its material count and projected positions match.
// Indexing by view avoids a per-frame search. Never persist vertex data.
struct HiddenRun {WORD first,length;unsigned signature;};
// Indexed by the compact command ordinal, mirror face or queued halo.
// Only the exact full-effect preset consumes these additional masks.
struct Early {
    BYTE face[512],reflection[32],sprite[128];
    WORD halos,removed;
    unsigned sky[15];
    BYTE sun,waterWrites,reverseCount,groupEnd; // use the two alignment bytes
};
// Hardware scissor bounds for a contiguous run of surviving triangles.
// Values 30 and 31 identify depth-independent additive and water spans.
// Secondary slots with zero length and nonzero first encode a disjoint
// move (destination + 1, signature of intervening vertices).
struct Window { WORD first,length,n,left,top,right,bottom,material;unsigned signature; };
// One insertion slot per clipped wall span, guarded by the entire wall list.
// Triangle ordinals refer to the current CPU list, never stored vertices.
enum { WALL_LIMIT=80 };
struct WallOrder { unsigned signature,order; BYTE slot[8],triangle[WALL_LIMIT]; };
enum { MAX_RUNS=65536-35500-4260-1420, MAX_WINDOWS=16, SKY_WINDOW=14, SUN_WINDOW=15 };
// Late opaque flags index the surviving triangle list before clip moves.
enum { TRIM_LIMIT=1024 };
struct TrimGroup { WORD count,late; BYTE mask[TRIM_LIMIT/8]; };
// Deferred groups run in reverse material priority, with trim last.
enum { GROUPS=4 };
struct SplitPlan { BYTE material[GROUPS]; TrimGroup batch[GROUPS]; };
// Triangle ordinals and scissor runs only. No transformed vertices.
enum { MAX_PACK=2048, MAX_SPANS=32, TRACE_LIMIT=512 };
struct SpanClip { WORD first,length,slot; };
struct Gather {
    WORD order[MAX_PACK],offset[29];
    BYTE spans[30];
    SpanClip clip[MAX_SPANS];
};
struct Visibility {
    Early early[2][710];
    int offset[711];
    WORD vertices[710][28],runs[710][28];
    HiddenRun hidden[MAX_RUNS];
    Window windows[710][MAX_WINDOWS*2];
    BYTE ring[2][710][24];
    WallOrder walls[710];
    SplitPlan split[710];
    Gather gather[710];
    BYTE merges[2][710][TRACE_LIMIT/2];
};
struct Route {
    Visibility visibility;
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
    WORD step[3400000];
};
static Route route;
static const Early *early;
static inline int omitted(const BYTE *mask,int i){
    return mask[i>>3]&(1<<(i&7));
}
#ifdef COMPUTE_VISIBILITY
// Capture source ranges during compilation only. No vertex data is saved.
struct Span {int material,first,end;};
static Span sources[4][4096];
struct SourceRange {
    Span *out;
    SourceRange(int kind,int ordinal,int m){
        out=NULL;
        if(m>=28||ordinal<0||ordinal>=(kind==0?4096:kind==1?256:kind==2?1024:192))return;
        out=&sources[kind][ordinal];out->material=m;out->first=count[m];
    }
    ~SourceRange(){if(out)out->end=count[out->material];}
};
#endif
// Host RAM only. Index intervals by the material that will submit them.
// Two special interval kinds share the water and glow draw lists.
struct WindowIndex { BYTE first[28],next[SKY_WINDOW]; unsigned direct; };
static WindowIndex windowIndex[710];
static int checkVisibility(){
    const Visibility &v=route.visibility;
    int at=0;
    for(int k=0;k<710;k++){
        for(int range=0;range<2;range++){
            const Early &e=v.early[range][k];
            if(e.reverseCount>e.groupEnd||e.groupEnd>7)return 0;
        }
        if(v.offset[k]!=at||v.early[0][k].halos>1024||v.early[1][k].halos>1024)return 0;
        for(int d=0;d<2;d++)for(int j=0;j<MAX_WINDOWS;j++){
            const Window &w=v.windows[k][j+d*MAX_WINDOWS];
            if(!w.length)continue;
            if(d){
                const Window &first=v.windows[k][j];
                if(j>=SKY_WINDOW||w.material>=28||w.material!=first.material||
                   w.first!=first.first||
                   w.length!=first.length||w.length>48)return 0;
                if(w.n==first.n){if(w.signature!=first.signature)return 0;}
                else if(w.n%3!=1||w.n-1+w.length>first.n)return 0;
                if((w.material==5||w.material==6)&&w.left<=first.right&&w.top<=first.bottom)return 0;
            }
            if(w.material>31||w.left>=w.right||w.top>=w.bottom||w.right>640||w.bottom>480)return 0;
            if(w.first%3||w.length%3||(!d&&w.first+w.length>w.n)||w.n>12288)return 0;
            if(j<SKY_WINDOW?(w.material>=28&&w.material<30):w.material!=28+j-SKY_WINDOW)return 0;
        }
        WindowIndex &index=windowIndex[k];
        memset(&index,SKY_WINDOW,sizeof(index));index.direct=0;
        for(int i=SKY_WINDOW-1;i>=0;--i){
            const Window &c=v.windows[k][i];
            if(!c.length)continue;
            int mat=c.material==30?6:c.material==31?5:c.material;
            int next=index.first[mat];
            if(next<SKY_WINDOW&&c.first+c.length>v.windows[k][next].first)return 0;
            index.next[i]=BYTE(next);index.first[mat]=BYTE(i);
        }
        const Gather &pack=v.gather[k];
        if(pack.offset[0]||pack.spans[0])return 0;
        for(int matID=0;matID<28;matID++){
            int start=pack.offset[matID],stop=pack.offset[matID+1],size=stop-start;
            if(stop<start||stop>MAX_PACK||pack.spans[matID+1]<pack.spans[matID]||pack.spans[matID+1]>MAX_SPANS)return 0;
            if(!size&&pack.spans[matID+1]==pack.spans[matID])continue;
            BYTE ids[MAX_PACK]={0};int direct=1;
            for(int h=start;h<stop;h++){
                int t=pack.order[h];
                if(t>=size||ids[t])return 0;
                ids[t]=1;
                if(t!=h-start)direct=0;
            }
            if(direct)index.direct|=1u<<matID;
            int end=0;
            for(int c=pack.spans[matID];c<pack.spans[matID+1];c++){
                const SpanClip &sp=pack.clip[c];
                if(!sp.length||sp.first<end||sp.first+sp.length>size||sp.slot>SKY_WINDOW)return 0;
                if(sp.slot==SKY_WINDOW){if(matID!=5&&matID!=6)return 0;}
                else{
                    const Window &w=v.windows[k][sp.slot];
                    if(w.material!=matID||w.length!=3*sp.length)return 0;
                    for(int q=0;q<sp.length;q++){
                        int j=3*pack.order[start+sp.first+q];
                        if(j<w.first||j>=w.first+w.length)return 0;
                    }
                }
                end=sp.first+sp.length;
            }
        }
        int priority=28;
        for(int g=0;g<GROUPS;g++){
        const TrimGroup &group=v.split[k].batch[g];
        int mat=v.split[k].material[g];
        if(!mat){if(group.count||group.late)return 0;continue;}
        if(mat>=priority||mat==5||mat==6||(mat>11&&mat!=24&&mat!=27)||!group.late)return 0;
        priority=mat;
        if(group.count>TRIM_LIMIT||group.late>group.count)return 0;
        int first=pack.offset[mat],last=pack.offset[mat+1];
        if(last!=first){
            if(last-first!=group.count)return 0;
            for(int z=first;z<last;z++)
                if(!!omitted(group.mask,pack.order[z])!=(z>=last-group.late))return 0;
        }
        int selected=0;
        for(int t=0;t<group.count;t++)selected+=!!omitted(group.mask,t);
        if(selected!=group.late||selected>256||(selected&&selected==group.count))return 0;
        for(int a=0;a<SKY_WINDOW;a++){
            const Window &clip=v.windows[k][a];
            if(!selected||clip.material!=mat||!clip.length)continue;
            if(clip.n!=3*group.count)return 0;
            for(int b=clip.first;b<clip.first+clip.length;b+=3)
                if(omitted(group.mask,b/3))return 0;
        }
        }
        const WallOrder &walls=v.walls[k];
        if(walls.signature){
            int j=index.first[9],nr=0,slot=0;
            if(j==SKY_WINDOW)return 0;
            int n=v.windows[k][j].n,remaining=n;
            for(;j<SKY_WINDOW;j=index.next[j]){
                const Window &w=v.windows[k][j];
                if(nr>=8||w.n!=n||walls.slot[nr]<slot)return 0;
                slot=walls.slot[nr++];remaining-=w.length;
            }
            if(slot*3>remaining||n>3*WALL_LIMIT)return 0;
            BYTE used[WALL_LIMIT]={0};
            for(int a=0;a<n/3;a++){
                int id=walls.triangle[a];
                if(id>=n/3||used[id])return 0;
                used[id]=1;
            }
            unsigned seen=0;
            for(int r=0;r<nr;r++)seen|=1u<<((walls.order>>(3*r))&7);
            if(seen!=(1u<<nr)-1)return 0;
        }
        for(int m=0;m<28;m++){
            int n=v.vertices[k][m],last=0;
            if(n>12288||n%3||v.runs[k][m]>MAX_RUNS-at)return 0;
            for(int j=0;j<v.runs[k][m];j++){
                const HiddenRun &r=v.hidden[at++];
                if(r.first<last||r.first%3||!r.length||r.length%3)return 0;
                last=r.first+r.length;
                if(last>n)return 0;
            }
        }
    }
    return at==v.offset[710]&&at>0;
}
static int mirrorOrdinal,activePlanes;
static int compactStart[2][711],visibleStart[2][711];
static int compactRoute(){
    int end=route.steps;
    for(int r=0;r<2;r++){
        for(int k=0;k<710;k++){
            compactStart[r][k]=end;
            for(int j=route.start[r][k];j<route.start[r][k+1];j++){
                WORD command=route.step[j];
                if(command&0xc000)continue;
                if(end>=3000000)return 0;
                int ordinal=end-compactStart[r][k];
                if(ordinal<4096&&omitted(route.visibility.early[r][k].face,ordinal))command|=32768;
                route.step[end++]=command;
            }
        }
        compactStart[r][710]=end;
    }
#ifndef COMPUTE_VISIBILITY
    // Fold hidden commands at load time. A skip token advances the two
    // variable-length side streams only when a boundary was omitted.
    for(r=0;r<2;r++){
        for(int k=0;k<710;k++){
            visibleStart[r][k]=end;
            int planes=0,partial=0;
            for(int j=compactStart[r][k];j<compactStart[r][k+1];j++){
                WORD code=route.step[j];
                if(code&32768){
                    planes+=!(code&INSIDE);partial+=!!(code&8192);
                    continue;
                }
                if(end+1>=3400000||planes>255||partial>127)return 0;
                if(planes||partial){
                    route.step[end++]=WORD(32768|(partial<<8)|planes);
                    planes=partial=0;
                }
                if((code&(INSIDE|8192))==INSIDE&&route.face[code&FACE_ID].material<=9)code|=16384;
                route.step[end++]=code;
            }
        }
        visibleStart[r][710]=end;
    }
#endif
    return 1;
}
static const BYTE *mirrorMask,*emptyMask;
#ifdef ROUTE_COMPILER
static int bakingMirror,recordedPlanes;
static void bakeReflection(int,V,V,V,V,unsigned,float,float,float,float);
#endif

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
#include "projection.h"
static inline unsigned char pointClip(const V &p){
    if(safeInterior(p))return 0;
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
        camera87(v.world,out.p);
        out.shade=sharedLight(i);
        unsigned char c=interior?BYTE(0):pointClip(out.p);
        out.clip=c;
        if(!c){
            Point q;q.p=out.p;q.u=0.0f;q.v=0.0f;
            C3D_VTCF pv;
            if(fixedView)insideProjection(pv,out.p,1.f/out.p.z);
            else project(pv,out.p,1.0f/out.p.z,q);
            out.sx=pv.x;out.sy=pv.y;out.sz=pv.z;out.hw=pv.w;
            out.alpha=255.0f*(1.0f-.74f*clamp((out.p.z-12.0f)*(1.0f/55.0f)));
        }
        out.frame=stamp;
    }
    return &out;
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
    if(h!=ROUTE_HASH||!checkVisibility()||extra!=EOF||route.steps<1||route.steps>3000000||
       n!=sizeof(route)-sizeof(route.step)+route.steps*2)return error("route integrity",h);
    {
        double start=nowMS();
        if(!compactRoute())return error("compact route capacity",route.steps);
        note("COMPACT commands=%d setup_ms=%.3f",compactStart[1][710]-route.steps,nowMS()-start);
    }
    initMaterials();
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
