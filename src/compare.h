// Compare the same 16-bit backbuffer with and without the fine masks.
// Keep these reads and all verification renders outside measured trials.
static int checkPixels,selfCheck;
static double absoluteError;
static int peakError;
static void pixelError(WORD a,WORD b){
    int shift=dev.displayFormat==4?11:10,mask=(1<<(shift-5))-1;
    int r=abs((a>>shift)-(b>>shift))*255/31;
    int g=abs(((a>>5)&mask)-((b>>5)&mask))*255/mask;
    int blue=abs((a&31)-(b&31))*255/31;
    absoluteError+=r+g+blue;
    peakError=max(peakError,max(r,max(g,blue)));
}
static const char *visibilityNames[]={"base","geometry","particles","both",NULL};
static int checkView(const Test *c,int index,float time,WORD *ref,int pass,int &changes,int &saved){
    Vault::frameIndex=index;
    slot=0;
    if(Vault::pathFlags&Vault::PACKED){
        if(!restorePacked(index,time))return 0;
    }else if(!Vault::prepare(c,time))return 0;
    if(!clearColor(0x152739,0)||!bindTarget()||
       !depthClear(c->depth==2||useFill?2:1)||!baseState(c,pool)||!beginRender())return 0;
    if(!trimSetup()&&c->fog&&!val(C3D_ERS_FOG_EN,1))return 0;
    Vault::auditPass=fillCase?pass:-1;
    int ok=Vault::render(c,time);
    Vault::auditPass=-1;
    if(!ok||!endRender())return 0;
    if(fill==F_FENCETEST&&!completion())return 0;
    saved+=pass?-Vault::tris:Vault::tris;
    DDSURFACEDESC d;if(!lockSurface(dev.back,&d))return 0;
    for(int y=0;y<height;y++){
        const WORD *line=(const WORD*)((BYTE*)d.lpSurface+y*d.lPitch);
        WORD *dst=ref+y*width;
        if(!pass)memcpy(dst,line,width*2);
        else if(memcmp(dst,line,width*2)){
            for(int x=0;x<width;x++)if(dst[x]!=line[x]){
                if(!changes)note("PIXEL_DIFF index=%d x=%d y=%d old=%04X new=%04X",index,x,y,dst[x],line[x]);
                if(fillCase)pixelError(dst[x],line[x]);
                changes++;
            }
        }
    }
    return unlockSurface(dev.back);
}
static int compareViews(const Test *c){
    WORD *ref=(WORD*)malloc(width*height*2);
    if(!ref)return error("pixel reference",0);
    int path=Vault::pathFlags,mode=Vault::visibility,saved=0,total=0,done=0;
    int againstTurbo=path&Vault::EXPERIMENTS;
    int pulse=path&Vault::PULSE;
    int veil=path&Vault::VEIL;
    int dawn=path&Vault::SKY_SPANS;
    int lean=path&Vault::SUBMISSION;
    int sprint=path&Vault::LIVE_TESTS;
    Vault::areaSum[0]=Vault::areaSum[1]=0;
    Vault::fullRejects=Vault::splitWalls=Vault::childRejects=0;
    absoluteError=0;peakError=0;
    if(selfCheck)note("PIXEL_REFERENCE self");
    else if(pulse)note("PIXEL_REFERENCE veil");
    else if(veil)note("PIXEL_REFERENCE dawn");
    else if(fillCase||dawn)note("PIXEL_REFERENCE swift");
    else if(againstTurbo)note("PIXEL_REFERENCE %s",lean?"lean":sprint?"sprint":"turbo");
    Vault::indexedPairs=Vault::nativeQuads=0;
    cacheStates=1;
    for(int i=0;i<frames+8&&pump();i++){
        int index=i>=frames?702+i-frames:frames==72?630+i:i;
        float time=i>=frames?(i-frames+.4f)/8.f:(float)i/(frames-1);
        int changes=0;
        fill=selfCheck?fillCase:0;
        Vault::pathFlags=(selfCheck||fillCase)?path:pulse?(Vault::DAWN|Vault::VEIL):veil?Vault::DAWN:dawn?Vault::SWIFT:lean?Vault::LEAN:sprint?Vault::SPRINT:againstTurbo?Vault::TURBO:0;
        Vault::visibility=(selfCheck||path)?mode:0;
        if(!checkView(c,index,time,ref,0,changes,saved))break;
        fill=fillCase;Vault::pathFlags=path;Vault::visibility=mode;
        if(!checkView(c,index,time,ref,1,changes,saved)||!present(c->blit))break;
        if(changes)note("PIXEL_COUNT index=%d changed=%d",index,changes);
        total+=changes;done++;
        if(!(done%32)){note("PIXEL_PROGRESS views=%d changed=%d",done,total);durable(logFile);}
    }
    fill=fillCase;free(ref);Vault::pathFlags=path;Vault::visibility=mode;
    if(againstTurbo)note("INDEXED pairs=%u native=%u",Vault::indexedPairs,Vault::nativeQuads);
    note("PIXEL_CHECK views=%d changed=%d triangles_saved=%d",done,total,saved);
    if(fillCase&&done)note("FILL_AREA reference=%.6f candidate=%.6f rejected=%d split=%d children=%d",
        Vault::areaSum[0]/(width*height*done),Vault::areaSum[1]/(width*height*done),
        Vault::fullRejects,Vault::splitWalls,Vault::childRejects);
    if(fillCase&&done)note("FILL_ERROR mae=%.9f peak=%d",absoluteError/(3.0*width*height*done),peakError);
    durable(logFile);
    if(fillCase&&done==frames+8)return 1;
    if((path&Vault::QUADS)&&!Vault::nativeQuads)return error("no eligible native quads",0);
    return done==frames+8&&!total?1:error("pixel comparison",total);
}
