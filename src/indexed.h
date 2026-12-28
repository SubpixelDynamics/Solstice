// Emit the triangle list directly from four stored corners. Preserve the
// diagonal, winding and material order. Native quads are an opt-in test.
static unsigned indexedPairs,nativeQuads;
// General textured quads failed the backbuffer check in all 24 orders.
// Only consider additive sprites sampling the constant atlas texel. The
// driver uses a different diagonal from the triangle-list convention.
static inline int constantSprite(const C3D_VTCF *v){
    for(int i=0;i<4;i++){
        float t=.25f*v[i].w;
        if(v[i].s!=t||v[i].t!=t)return 0;
    }
    return 1;
}
static int indexedDraw(int m,int n){
    int used=0,isQuad=0;
    for(int i=0;i<n;){
        int pair=paired(m,i/3);
        int native=pair&&(pathFlags&QUADS)&&m==6&&constantSprite(list[m]+i);
        int need=native?4:pair?6:3;
        if(used&&(native!=isQuad||used+need>batchSize)){
            if(!submit(0,used))return 0;
            used=0;
        }
        if(native!=isQuad){
            if(!val(C3D_ERS_PRIM_TYPE,native?C3D_EPRIM_QUAD:C3D_EPRIM_TRI))return 0;
            isQuad=native;
        }
        C3D_VTCF *v=list[m]+i;
        void **p=vertexPointers+used;
        p[0]=v;p[1]=v+1;p[2]=v+2;
        if(native){
            p[0]=v+1;p[1]=v;p[2]=v+3;p[3]=v+2;
            nativeQuads++;
        }
        else if(pair){p[3]=v;p[4]=v+2;p[5]=v+3;indexedPairs++;}
        used+=need;i+=pair?6:3;
    }
    if(used&&!submit(0,used))return 0;
    return !isQuad||val(C3D_ERS_PRIM_TYPE,C3D_EPRIM_TRI);
}
