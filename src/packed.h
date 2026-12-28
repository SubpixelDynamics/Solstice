// Lossless fan restart stream. Each bit describes one triangle. A set bit
// reuses vertices 0 and 2 of the immediately preceding triangle. All other
// vertices are copied verbatim, including floating-point UVs and alpha.
struct PackedFrame {
    int size[28],culled;
    BYTE *stream;
};
static PackedFrame packedFrames[710];
static unsigned rawBytes,packedBytes;
static int packView(int index){
    PackedFrame &f=packedFrames[index];
    f.culled=Vault::culled;
    unsigned n=0,raw=0;
    int m,i;
    for(m=0;m<28;m++){
        int count=f.size[m]=Vault::count[m];
        raw+=count*sizeof(C3D_VTCF);
        n+=((count/3+31)/32)*sizeof(DWORD);
    }
    if(f.stream)return error("duplicate packed view",index);
    BYTE *tmp=(BYTE*)malloc(n+raw+4);
    if(!tmp)return error("packing workspace",raw);
    BYTE *dst=tmp;
    for(m=0;m<28;m++){
        DWORD *mask=NULL;
        for(i=0;i<f.size[m];i+=3){
            int bit=(i/3)&31;
            if(!bit){mask=(DWORD*)dst;*mask=0;dst+=sizeof(DWORD);}
            C3D_VTCF *v=Vault::list[m]+i;
            if(i&&!memcmp(v,v-3,sizeof(*v))&&!memcmp(v+1,v-1,sizeof(*v))){
                *mask|=1u<<bit;
                memcpy(dst,v+2,sizeof(*v));dst+=sizeof(*v);
            }else{
                memcpy(dst,v,3*sizeof(*v));dst+=3*sizeof(*v);
            }
        }
    }
    unsigned bytes=(unsigned)(dst-tmp);
    if(packedBytes+bytes>112u*1024*1024){free(tmp);return error("112 MiB packed limit",packedBytes+bytes);}
    f.stream=(BYTE*)malloc(bytes+1);
    if(!f.stream){free(tmp);return error("packed frame memory",bytes);}
    memcpy(f.stream,tmp,bytes);free(tmp);
    packedBytes+=bytes;rawBytes+=raw;
    return 1;
}
static const BYTE *unpackList(const BYTE *src,C3D_VTCF *dst,int n){
    DWORD mask=0;
    for(int i=0;i<n;i+=3,dst+=3){
        if(!(i%96)){mask=*(const DWORD*)src;src+=sizeof(DWORD);}
        if(mask&1){
            dst[0]=dst[-3];dst[1]=dst[-1];memcpy(dst+2,src,sizeof(*dst));src+=sizeof(*dst);
        }else{
            memcpy(dst,src,3*sizeof(*dst));src+=3*sizeof(*dst);
        }
        mask>>=1;
    }
    return src;
}
static int restorePacked(int index,float time){
    const PackedFrame &f=packedFrames[index];
    if(!f.stream)return error("missing packed view",index);
    Vault::frameIndex=index;Vault::clockT=time;Vault::travel();
    Vault::tris=0;Vault::culled=f.culled;
    const BYTE *src=f.stream;
    for(int m=0;m<28;m++){
        Vault::count[m]=f.size[m];
        src=unpackList(src,Vault::list[m],f.size[m]);
    }
    return 1;
}
static int buildPacked(const Test *c){
    static C3D_VTCF check[12288];
    double start=nowMS();
    rawBytes=packedBytes=0;
    for(int i=0;i<frames+8;i++){
        if(!pump())return 0;
        int k=i>=frames?702+i-frames:frames==72?630+i:i;
        float t=i>=frames?(i-frames+.4f)/8.f:(float)i/(frames-1);
        Vault::frameIndex=k;
        if(!Vault::prepare(c,t)||!packView(k))return 0;
        const BYTE *src=packedFrames[k].stream;
        for(int m=0;m<28;m++){
            src=unpackList(src,check,Vault::count[m]);
            if(memcmp(check,Vault::list[m],Vault::count[m]*sizeof(*check)))return error("packed roundtrip",k);
        }
    }
    double ms=nowMS()-start;
    note("PACKED views=%d raw_bytes=%u packed_bytes=%u setup_ms=%.3f roundtrip=ok",frames+8,rawBytes,packedBytes,ms);
    fprintf(summaryFile,"Precomputed playback, %u bytes from %u, %.2f ms setup excluded from FPS.\n",packedBytes,rawBytes,ms);
    return 1;
}
static const char *pathNames[]={"base","triangles","reflections","rings","sprites","live","packed","interior","mirror","edges","compact","turbo",
    "indexed","batch","light","topology","materials","x87","quads","six","seven","sprint",
    "core","thin","rim","fan","dense","lean","rush","trim","weld","swift","dawn","stone","tide","veil","pulse",NULL};
static const int pathModes[]={0,Vault::PARTIAL,Vault::MIRROR_MASK,Vault::RINGS,Vault::SPRITES,Vault::ALL_LIVE,Vault::ALL_LIVE|Vault::PACKED,Vault::ALL_LIVE|Vault::INTERIOR,Vault::ALL_LIVE|Vault::EMPTY_MIRROR,Vault::ALL_LIVE|Vault::INTERIOR|Vault::EDGE_PLANES,Vault::ALL_LIVE|Vault::COMPACT,Vault::TURBO,
    Vault::TURBO|Vault::POINTERS,Vault::TURBO|Vault::TRANSFORM,Vault::TURBO|Vault::LIGHTING,
    Vault::TURBO|Vault::TOPOLOGY,Vault::TURBO|Vault::MATERIALS,Vault::TURBO|Vault::X87,
    Vault::TURBO|Vault::POINTERS|Vault::QUADS,Vault::TURBO|(Vault::EXPERIMENTS&~Vault::QUADS),
    Vault::TURBO|Vault::EXPERIMENTS,
    Vault::SPRINT,
    Vault::SPRINT|Vault::CORE,Vault::SPRINT|Vault::THIN,Vault::SPRINT|Vault::RIM,
    Vault::SPRINT|Vault::FAN,Vault::SPRINT|Vault::DENSE,Vault::SPRINT|Vault::RIM|Vault::FAN|Vault::DENSE,
    Vault::SPRINT|Vault::LIVE_TESTS,
    Vault::LEAN|Vault::TRIM,Vault::LEAN|Vault::WELD,Vault::SWIFT,Vault::DAWN,
    Vault::DAWN|Vault::STONE,Vault::DAWN|Vault::TIDE,Vault::DAWN|Vault::VEIL,Vault::DAWN|Vault::VEIL|Vault::PULSE};
static int pathIndex;
