static void *refs[28][12288];
static inline void contiguous(int m,int first,int n){
    for(int i=0;i<n;i++)refs[m][first+i]=list[m]+first+i;
}
static int partialFan;
static C3D_VTCF fanStore[16384];
static int fanUsed;
static inline C3D_VTCF &vertex(int m,int i){return *(C3D_VTCF*)refs[m][i];}
static int fixedView;
struct Tint { float r,g,b,u,v; WORD color[4]; };
struct LitColor {int frame;float r,g,b;};
static LitColor litColors[4*INSIDE];
static Tint tints[INSIDE];
static WORD groupId[16384];
static float groupValue[16384];
static int groupStamp[16384];
static void initMaterials(){
    memset(groupStamp,0,sizeof(groupStamp));
    static int bucket[32768];
    memset(bucket,0,sizeof(bucket));
    for(int i=0;i<route.points;i++){
        const LightPoint &a=route.point[i];
        DWORD bits;memcpy(&bits,&a.world.z,4);
        unsigned h=((bits*2654435761u)>>17);
        while(bucket[h]&&memcmp(&a.ambient,&route.point[bucket[h]-1].ambient,3*sizeof(float)))
            h=(h+1)&32767;
        if(!bucket[h])bucket[h]=i+1;
        groupId[i]=WORD(bucket[h]-1);
    }
    // Share the rounded RGB result for identical light and tint pairs.
    // Allocate consecutive slots so neighboring faces touch the same lines.
    memset(bucket,0,sizeof(bucket));
    memset(litColors,0,sizeof(litColors));
    static unsigned keys[INSIDE*4];
    static WORD groups[INSIDE*4];
    int used=0;
    for(int j=0;j<route.faces;j++){
        const Surface &f=route.face[j];Tint &t=tints[j];
        t.r=float((f.tint>>16)&255);t.g=float((f.tint>>8)&255);t.b=float(f.tint&255);
        t.u=f.du+f.us;t.v=f.dv+f.vs;
        for(int corner=0;corner<4;corner++){
            WORD g=groupId[f.index[corner]];
            unsigned bin=((f.tint+g)*2654435761u)>>17;
            while(bucket[bin]&&(keys[bucket[bin]-1]!=f.tint||groups[bucket[bin]-1]!=g))
                bin=(bin+1)&32767;
            if(!bucket[bin]){
                keys[used]=f.tint;groups[used]=g;
                bucket[bin]=++used;
            }
            t.color[corner]=WORD(bucket[bin]-1);
        }
    }
}
static inline float sharedLight(int i){
    int g=groupId[i];
    if(groupStamp[g]!=stamp){
        const LightPoint &v=route.point[g];
        groupValue[g]=v.ambient+.13f*(v.cosZ*flickerC-v.sinZ*flickerS);
        groupStamp[g]=stamp;
    }
    return groupValue[g];
}

// Keep the subtraction rounded to float as in camera(). Each dot product
// adds X and Y before Z with the same x87 precision as the VC6 build.
static void camera87(const V &a,V &result){
    V delta=a-eye;
    __asm {
        mov eax,result
        fld dword ptr delta.x
        fmul dword ptr R.x
        fld dword ptr delta.y
        fmul dword ptr R.y
        fld dword ptr delta.x
        fmul dword ptr U.x
        fxch st(1)
        faddp st(2),st(0)
        fld dword ptr delta.y
        fmul dword ptr U.y
        fld dword ptr delta.z
        fmul dword ptr R.z
        fxch st(1)
        faddp st(2),st(0)
        faddp st(2),st(0)
        fld dword ptr delta.z
        fmul dword ptr U.z
        faddp st(1),st(0)
        fxch st(1)
        fstp dword ptr [eax]
        fstp dword ptr [eax+4]
        fld dword ptr delta.x
        fmul dword ptr F.x
        fld dword ptr delta.y
        fmul dword ptr F.y
        faddp st(1),st(0)
        fld dword ptr delta.z
        fmul dword ptr F.z
        faddp st(1),st(0)
        fstp dword ptr [eax+8]
    }
}
// IEEE single precision has ordered positive magnitudes on x86.
static inline int magnitude(float f){
    union { float f; int i; } bits;
    bits.f=f;return bits.i&0x7fffffff;
}
static inline int safeInterior(const V &p){
    // Strict inner frustum. Resolve all borderline cases with pointClip.
    // For positive normal floats a bit gap of d mantissa units
    // (one unit = 2^23) implies a ratio of at least 2/(2-d).
    // 11/32 and 3/4 give >382/320 and >382/240 respectively.
    union { float f;int i; } z;
    z.f=p.z;
    return z.i>0x3f100000 && magnitude(p.x)<z.i-0x2c0000 &&
           magnitude(p.y)<z.i-0x600000;
}
static void __fastcall insideProjection(C3D_VTCF &v,const V &p,float w){
    // The function boundary rounds the reciprocal to float like project().
    __asm { }
    float x=.5f+(382.f/640)*p.x*w,y=.5f-(382.f/480)*p.y*w;
    v.x=640.f*x;v.y=480.f*y;
    v.z=63500-34500*w;v.w=.5f*w;
}
static inline int emitFullQuad(int m,C3D_VTCF *v){
    float x=v[2].x-v[0].x,y=v[2].y-v[0].y;
    float a=(v[1].x-v[0].x)*y-(v[1].y-v[0].y)*x;
    float b=x*(v[3].y-v[0].y)-y*(v[3].x-v[0].x);
    if(magnitude(a)<magnitude(.46f)||magnitude(b)<magnitude(.46f))return 0;
    void **r=refs[m]+count[m];
    r[0]=r[3]=v;r[1]=v+1;r[2]=r[4]=v+2;r[5]=v+3;
    count[m]+=6;
    return 1;
}
