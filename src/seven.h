// Experiments share Turbo's fixed visibility data. No projected frame cache.
enum SevenFlags {
    POINTERS=512, TRANSFORM=1024, LIGHTING=2048, TOPOLOGY=4096,
    MATERIALS=8192, X87=16384, QUADS=32768,
    DIRECT_LIST=65536,
    EXPERIMENTS=POINTERS|TRANSFORM|LIGHTING|TOPOLOGY|MATERIALS|X87|QUADS
};

// A set bit denotes the first of two triangles stored as four vertices.
// Keep the six logical slots to preserve offsets used by the detail pass.
// Sprint writes CIF pointers at emission, so the draw loop can submit
// directly. The logical triangle positions still address six slots.
static void *refs[28][12288];
static inline void contiguous(int m,int first,int n){
    for(int i=0;i<n;i++)refs[m][first+i]=list[m]+first+i;
}
static DWORD pairs[28][128];
static int partialFan;
static inline int paired(int m,int tri){
    return (pairs[m][tri>>5]>>(tri&31))&1;
}
static inline C3D_VTCF *logicalVertex(int m,int j){
    if(pathFlags&DIRECT_LIST)return (C3D_VTCF*)refs[m][j];
    int tri=j/3;
    if((pathFlags&POINTERS)&&tri&&paired(m,tri-1)){
        static const int corner[3]={0,2,3};
        return list[m]+3*(tri-1)+corner[j%3];
    }
    return list[m]+j;
}

// Each item is either a retained vertex or an intersection ending at i.
// This table is a function of polygon size and vertex signs only.
struct ClipPlan { BYTE size,op[16]; };
static ClipPlan plans[512];
static void makePlans(){
    for(int n=3;n<=8;n++)for(int mask=0;mask<(1<<n);mask++){
        ClipPlan &plan=plans[(1<<n)|mask];plan.size=0;
        for(int i=0;i<n;i++){
            int j=i?i-1:n-1;
            if(((mask>>j)^(mask>>i))&1)plan.op[plan.size++]=BYTE(16+i);
            if(mask&(1<<i))plan.op[plan.size++]=BYTE(i);
        }
    }
}
static int cutPolygon(Point *dst,const Point *q,int n,const float *d){
    int mask=1<<n;
    for(int i=0;i<n;i++)if(d[i]>=0)mask|=1<<i;
    const ClipPlan &p=plans[mask];
    for(int k=0;k<p.size;k++){
        int a=p.op[k];
        if(a<16){dst[k]=q[a];continue;}
        a-=16;int j=a?a-1:n-1;
        float f=d[j]/(d[j]-d[a]);
        dst[k].p=q[j].p+(q[a].p-q[j].p)*f;
        dst[k].u=q[j].u+(q[a].u-q[j].u)*f;
        dst[k].v=q[j].v+(q[a].v-q[j].v)*f;
    }
    return p.size;
}

// Compile invariant material data and group identical lighting expressions.
// Only the current frame's flicker value is retained per group.
struct Tint { float r,g,b,u,v; };
static Tint tints[INSIDE];
static WORD groupId[16384];
static float groupValue[16384];
static int groupStamp[16384];
static void initSeven(){
    makePlans();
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
    for(int j=0;j<route.faces;j++){
        const Surface &f=route.face[j];Tint &t=tints[j];
        t.r=float((f.tint>>16)&255);t.g=float((f.tint>>8)&255);t.b=float(f.tint&255);
        t.u=f.du+f.us;t.v=f.dv+f.vs;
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
