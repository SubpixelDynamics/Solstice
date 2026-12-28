// All caches here are reset per view. No recorded projections or depth maps.
enum LiveExperiment {
    SPRINT=TURBO|POINTERS|MATERIALS|X87|DIRECT_LIST,
    CORE=1<<17, THIN=1<<18, RIM=1<<19, FAN=1<<20, DENSE=1<<21,
    LIVE_TESTS=CORE|THIN|RIM|FAN|DENSE,
    LEAN=SPRINT|RIM|FAN|DENSE,
    TRIM=1<<22, WELD=1<<23,
    SUBMISSION=TRIM|WELD, SWIFT=LEAN|SUBMISSION, SKY_SPANS=1<<24,
    DAWN=SWIFT|SKY_SPANS, STONE=1<<25, TIDE=1<<26, VEIL=STONE|TIDE
};
struct CrystalBound { float x,y,r2,z; };
static CrystalBound core;
static void crystalBound(){
    // The opaque octagonal bipyramid has an inscribed sphere of radius
    // 1.16. Its camera-facing central disk projects inside its silhouette.
    // Keep a two-pixel inset and require the candidate behind the disk.
    V c=camera(V(0,5.1f+.36f*S(clockT*12),32));
    core.r2=0;
    if(c.z<4)return;
    float r=382.f/c.z;
    core.x=320.f+c.x*r;core.y=240.f-c.y*r;
    core.z=63500.f-34500.f/c.z+32;
    core.r2=(r-2)*(r-2);
}
static inline int insideCore(const C3D_VTCF &v){
    if(v.z<=core.z)return 0;
    float x=v.x-core.x,y=v.y-core.y;
    return x*x+y*y<core.r2;
}
static int behindCore(const C3D_VTCF *p,int n){
    if(core.r2<=0)return 0;
    for(int k=0;k<n;k++)if(!insideCore(p[k]))return 0;
    return 1;
}
// For positive screen coordinates, reject only when an axis misses
// integer samples and pixel centers under both quarter-pixel setups.
static inline int noSample(float a,float b,float c){
    float lo=min(a,min(b,c)),hi=max(a,max(b,c));
    if(hi-lo>=.374f)return 0;
    int band=int(lo*2);
    float start=band*.5f;
    // At a half-integer the lower edge may snap down onto a center.
    return lo>start+((band&1)?.251f:.001f)&&hi<start+.374f;
}
static int subpixel(const C3D_VTCF &a,const C3D_VTCF &b,const C3D_VTCF &c){
    return noSample(a.x,b.x,c.x)||noSample(a.y,b.y,c.y);
}
static C3D_VTCF fanStore[16384];
static int fanUsed;
