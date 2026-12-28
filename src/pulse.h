// Live preparation only. Reuse Veil's visibility data unchanged.
enum { PULSE=1<<27 };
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
