// Compare the same 16-bit backbuffer with and without the fine masks.
// Keep these reads and all verification renders outside measured trials.
static int checkPixels,selfCheck;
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
    if(!Vault::render(c,time)||!endRender())return 0;
    saved+=pass?-Vault::tris:Vault::tris;
    DDSURFACEDESC d;if(!lockSurface(dev.back,&d))return 0;
    for(int y=0;y<height;y++){
        const WORD *line=(const WORD*)((BYTE*)d.lpSurface+y*d.lPitch);
        WORD *dst=ref+y*width;
        if(!pass)memcpy(dst,line,width*2);
        else if(memcmp(dst,line,width*2)){
            for(int x=0;x<width;x++)if(dst[x]!=line[x]){
                if(!changes)note("PIXEL_DIFF index=%d x=%d y=%d old=%04X new=%04X",index,x,y,dst[x],line[x]);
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
    int lean=path&Vault::SUBMISSION;
    int sprint=path&Vault::LIVE_TESTS;
    if(selfCheck)note("PIXEL_REFERENCE self");
    else if(againstTurbo)note("PIXEL_REFERENCE %s",lean?"lean":sprint?"sprint":"turbo");
    Vault::indexedPairs=Vault::nativeQuads=0;
    cacheStates=1;
    for(int i=0;i<frames+8&&pump();i++){
        int index=i>=frames?702+i-frames:frames==72?630+i:i;
        float time=i>=frames?(i-frames+.4f)/8.f:(float)i/(frames-1);
        int changes=0;
        Vault::pathFlags=selfCheck?path:lean?Vault::LEAN:sprint?Vault::SPRINT:againstTurbo?Vault::TURBO:0;
        Vault::visibility=(selfCheck||path)?mode:0;
        if(!checkView(c,index,time,ref,0,changes,saved))break;
        Vault::pathFlags=path;Vault::visibility=mode;
        if(!checkView(c,index,time,ref,1,changes,saved)||!present(c->blit))break;
        if(changes)note("PIXEL_COUNT index=%d changed=%d",index,changes);
        total+=changes;done++;
        if(!(done%32)){note("PIXEL_PROGRESS views=%d changed=%d",done,total);durable(logFile);}
    }
    free(ref);Vault::pathFlags=path;Vault::visibility=mode;
    if(againstTurbo)note("INDEXED pairs=%u native=%u",Vault::indexedPairs,Vault::nativeQuads);
    note("PIXEL_CHECK views=%d changed=%d triangles_saved=%d",done,total,saved);
    durable(logFile);
    if((path&Vault::QUADS)&&!Vault::nativeQuads)return error("no eligible native quads",0);
    return done==frames+8&&!total?1:error("pixel comparison",total);
}
