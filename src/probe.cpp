#define WIN32_LEAN_AND_MEAN
#define CINTERFACE
#define DIRECTDRAW_VERSION 0x0500
#include <windows.h>
#include <winver.h>
#include <ddraw.h>
#pragma warning(push)
#pragma warning(disable:4201) /* Original SDK anonymous structs. */
#include <ati3dcif.h>
#pragma warning(pop)
#pragma warning(disable:4127) /* do/while(0) check macro. */
#include <errno.h>
#include <io.h>
#include <stdarg.h>
#include <float.h>
#include "model.h"

#define VERSION "solbench-1.11"
#include "../build/identity.h"
#ifdef PROBE_MOCK
#define ATI_DLL "probemock.dll"
#define DD_DLL "probemock.dll"
#else
#define ATI_DLL "ati3dcif.dll"
#define DD_DLL "ddraw.dll"
#endif
static FILE *logFile,*csv,*summaryFile;
static char runDir[MAX_PATH],phase[100]="startup";
static int currentID,aborted,fatal,failures,skipped,verified,unverified;
static int width=640,height=480,frames=630,repeats=1,captureAll,holdMS,presentAll;

static HWND window;
static LARGE_INTEGER frequency;
static DWORD lastTick;
static const char *stateNames[37]={"FG_CLR","VERTEX_TYPE","PRIM_TYPE","SOLID_CLR","SHADE_MODE","TMAP_EN","TMAP_SELECT","TMAP_LIGHT","TMAP_PERSP_COR","TMAP_FILTER","TMAP_TEXOP","ALPHA_SRC","ALPHA_DST","SURF_DRAW_PTR","SURF_DRAW_PITCH","SURF_DRAW_PF","SURF_VPORT","FOG_EN","DITHER_EN","Z_CMP_FNC","Z_MODE","SURF_Z_PTR","SURF_Z_PITCH","SURF_SCISSOR","COMPOSITE_EN","COMPOSITE_SELECT","COMPOSITE_FNC","COMPOSITE_FACTOR","COMPOSITE_FILTER","COMPOSITE_FACTOR_ALPHA","LOD_BIAS_LEVEL","ALPHA_DST_TEST_ENABLE","ALPHA_DST_TEST_FNC","ALPHA_DST_WRITE_SELECT","ALPHA_DST_REFERENCE","SPECULAR_EN","ENHANCED_COLOR_RANGE_EN"};
static void durable(FILE *f) {if(f && (fflush(f)!=0 || _commit(_fileno(f))!=0)){fatal=1;fputs("Cannot commit log/checkpoint; stopping.\n",stderr);}}
static void note(const char *fmt,...)
{
    va_list a;va_start(a,fmt);if(logFile){vfprintf(logFile,fmt,a);fputc('\n',logFile);fflush(logFile);}va_end(a);
}
static void checkpoint(const char *s)
{
    FILE *f;strncpy(phase,s,sizeof(phase)-1);phase[sizeof(phase)-1]=0;
    f=fopen("CURRENT.TXT","w");if(!f){fatal=1;note("ERROR cannot write checkpoint");return;}
    fprintf(f,"%d %s\n%s\n",currentID,phase,runDir);durable(f);fclose(f);
    note("CHECKPOINT id=%d phase=%s",currentID,phase);durable(logFile);
}
static double nowMS(void)
{
    LARGE_INTEGER n;if(frequency.QuadPart && QueryPerformanceCounter(&n))return (double)n.QuadPart*1000.0/(double)frequency.QuadPart;
    return (double)GetTickCount();
}
// Independent host-side stage intervals. No mid-frame driver flushes.
struct StageRow {double ms[12];int calls,states,culled,hidden,uncertain,triangles[5];double pixels[5];};
static StageRow stageRows[10000],*recording;
static double stageStart;
static void markStage(int stage){
    if(recording){
        double t=nowMS();
        recording->ms[stage]+=t-stageStart;stageStart=t;
    }
}
#include "diagnostics.h"
static LONG lastError;
static int error(const char *where,LONG code)
{
    lastError=code;note("ERROR id=%d phase=%s op=%s code=0x%08lX",currentID,phase,where,code);return 0;
}
static int pump(void)
{
    MSG m;while(PeekMessageA(&m,NULL,0,0,PM_REMOVE)) {
        if(m.message==WM_QUIT)aborted=1;TranslateMessage(&m);DispatchMessageA(&m);
    }
    if(GetAsyncKeyState(VK_ESCAPE)&0x8000)aborted=1;
    #ifndef PROBE_MOCK
    if(window && GetForegroundWindow()!=window) {note("ABORT focus lost; restart after returning to desktop");aborted=1;}
    #endif
    return !aborted && !fatal;
}
static LRESULT CALLBACK events(HWND w,UINT m,WPARAM p,LPARAM l)
{
    if(m==WM_CLOSE || (m==WM_KEYDOWN && p==VK_ESCAPE)) {aborted=1;return 0;}
    return DefWindowProcA(w,m,p,l);
}
struct API {
    HMODULE dll,drawDLL;
#define FIELD(n) ATI3DCIF_##n##_t n;
    FIELD(Init) FIELD(Term) FIELD(GetInfo) FIELD(TextureReg) FIELD(TextureUnreg)
    FIELD(TexturePaletteCreate) FIELD(TexturePaletteDestroy) FIELD(TexturePaletteAnimate)
    FIELD(LoadObject) FIELD(ContextCreate) FIELD(ContextDestroy) FIELD(ContextSetState)
    FIELD(RenderBegin) FIELD(RenderEnd) FIELD(RenderSwitch) FIELD(RenderPrimStrip)
    FIELD(RenderPrimList) FIELD(RenderPrimMesh)
#undef FIELD
} api;
static FARPROC resolve(const char *name,int bytes)
{
    FARPROC f;char decorated[96],style[32]="direct";
    f=GetProcAddress(api.dll,name);
    if(!f){sprintf(decorated,"_%s@%d",name,bytes);f=GetProcAddress(api.dll,decorated);strcpy(style,"stdcall");}
    if(!f){sprintf(decorated,"%s_lib",name);f=GetProcAddress(api.dll,decorated);if(f)f=*(FARPROC*)f;strcpy(style,"function_pointer_data");}
    note("EXPORT %s %s %s",name,f?"PRESENT":"MISSING",f?style:"");return f;
}
static void dllVersion(HMODULE module,const char *label)
{
    char path[MAX_PATH];DWORD bytes,dummy;void *data;VS_FIXEDFILEINFO *info;UINT length;
    if(!GetModuleFileNameA(module,path,sizeof(path)))return;note("DLL %s path=%s",label,path);
    bytes=GetFileVersionInfoSizeA(path,&dummy);if(!bytes){note("DLL %s version=unknown",label);return;}
    data=malloc(bytes);if(!data)return;
    if(GetFileVersionInfoA(path,0,bytes,data)&&VerQueryValueA(data,"\\",(void**)&info,&length)&&length>=sizeof(*info))
        note("DLL %s version=%u.%u.%u.%u",label,HIWORD(info->dwFileVersionMS),LOWORD(info->dwFileVersionMS),HIWORD(info->dwFileVersionLS),LOWORD(info->dwFileVersionLS));
    free(data);
}
static int loadAPI(void)
{
    api.dll=LoadLibraryA(ATI_DLL);if(!api.dll)return error("LoadLibrary CIF",GetLastError());dllVersion(api.dll,"CIF");
#define LOAD(n,b) api.n=(ATI3DCIF_##n##_t)resolve("ATI3DCIF_" #n,b)
    LOAD(Init,0);LOAD(Term,0);LOAD(GetInfo,4);LOAD(TextureReg,8);LOAD(TextureUnreg,4);
    LOAD(TexturePaletteCreate,12);LOAD(TexturePaletteDestroy,4);LOAD(TexturePaletteAnimate,16);
    LOAD(LoadObject,12);LOAD(ContextCreate,0);LOAD(ContextDestroy,4);LOAD(ContextSetState,12);
    LOAD(RenderBegin,4);LOAD(RenderEnd,0);LOAD(RenderSwitch,4);LOAD(RenderPrimStrip,8);LOAD(RenderPrimList,8);LOAD(RenderPrimMesh,12);
#undef LOAD
    if(!api.Init||!api.Term||!api.GetInfo||!api.ContextCreate||!api.ContextDestroy||!api.ContextSetState||!api.RenderBegin||!api.RenderEnd||!api.RenderPrimList||!api.TextureReg||!api.TextureUnreg)return error("required CIF export",ERROR_PROC_NOT_FOUND);
    api.drawDLL=LoadLibraryA(DD_DLL);if(!api.drawDLL)return error("LoadLibrary DirectDraw",GetLastError());dllVersion(api.drawDLL,"DirectDraw");return 1;
}
struct Device {
    LPDIRECTDRAW dd;LPDIRECTDRAWSURFACE front,back,z;
    C3D_HRC context;C3D_3DCIFINFO info;int exclusive,mode,initialized,active,zAttached,zVerified;
    int displayFormat;unsigned pitch,zPitch;void *drawPtr,*zPtr;
    unsigned char stateValid[37];
    unsigned stateBits[37][4];
} dev;
static int cacheStates;
static __inline int stateBytes(C3D_ERSID id)
{
    if(id==C3D_ERS_SURF_VPORT||id==C3D_ERS_SURF_SCISSOR)return (int)sizeof(C3D_RECT);
    if(id==C3D_ERS_TMAP_SELECT||id==C3D_ERS_SURF_DRAW_PTR||id==C3D_ERS_SURF_Z_PTR||id==C3D_ERS_COMPOSITE_SELECT)return (int)sizeof(void*);
    return 4;
}
static int state(C3D_ERSID id,void *data)
{
    int n=stateBytes(id);
    if(cacheStates&&id>=0&&id<37&&dev.stateValid[id]){
        if(n==4){
            unsigned bits;memcpy(&bits,data,4);
            if(dev.stateBits[id][0]==bits)return 1;
        }else if(!memcmp(dev.stateBits[id],data,(size_t)n))return 1;
    }
    if(recording)recording->states++;
    int measure=recording&&diagnostic==MATERIALS;
    double before=measure?nowMS():0.;
    C3D_EC ec=api.ContextSetState(dev.context,id,data);
    if(measure){
        double elapsed=nowMS()-before;
        stateRows[id].calls++;stateRows[id].elapsed+=elapsed;
        if(currentMaterial&&id==C3D_ERS_TMAP_SELECT){
            if(binding)binding->data.select+=elapsed;
            currentMaterial->selections++;currentMaterial->select+=elapsed;
        }
    }
    if(ec)return error(stateNames[id],ec);
    if(id>=0&&id<37){memcpy(dev.stateBits[id],data,(size_t)n);dev.stateValid[id]=1;}
    return 1;
}
static int val(C3D_ERSID id,unsigned v) {
    if(diagnostic==NO_Z&&id==C3D_ERS_Z_MODE)v=C3D_EZMODE_OFF;
    if(cacheStates&&id>=0&&id<37&&dev.stateValid[id]&&dev.stateBits[id][0]==v)return 1;
    return state(id,&v);
}
static int endRender(void)
{
    if(!dev.active)return 1;dev.active=0;C3D_EC ec=api.RenderEnd();return ec?error("RenderEnd",ec):1;
}
static int resetContext(void)
{
    if(!endRender())return 0;
    memset(dev.stateValid,0,sizeof(dev.stateValid));
    if(dev.context){C3D_EC ec=api.ContextDestroy(dev.context);if(ec){fatal=1;return error("ContextDestroy",ec);}dev.context=NULL;}
    dev.context=api.ContextCreate();return dev.context!=NULL?1:error("ContextCreate",0);
}
static void cleanupStatus(const char *op,LONG code)
{
    if(code){fatal=1;error(op,code);}
}
static void closeDevice(void)
{
    if(!endRender())fatal=1;if(dev.context){cleanupStatus("ContextDestroy",api.ContextDestroy(dev.context));dev.context=NULL;}
    if(dev.initialized){cleanupStatus("Term",api.Term());dev.initialized=0;}
    if(dev.z){if(dev.zAttached)cleanupStatus("detach Z",dev.back->lpVtbl->DeleteAttachedSurface(dev.back,0,dev.z));dev.z->lpVtbl->Release(dev.z);}
    if(dev.back)dev.back->lpVtbl->Release(dev.back);if(dev.front)dev.front->lpVtbl->Release(dev.front);
    if(dev.mode)cleanupStatus("RestoreDisplayMode",dev.dd->lpVtbl->RestoreDisplayMode(dev.dd));
    if(dev.exclusive)cleanupStatus("normal cooperative",dev.dd->lpVtbl->SetCooperativeLevel(dev.dd,window,DDSCL_NORMAL));
    if(dev.dd)dev.dd->lpVtbl->Release(dev.dd);memset(&dev,0,sizeof(dev));
    if(api.drawDLL)FreeLibrary(api.drawDLL);if(api.dll)FreeLibrary(api.dll);memset(&api,0,sizeof(api));
}
static HRESULT WINAPI enumMode(LPDDSURFACEDESC d,LPVOID)
{
    note("MODE %lux%lu bpp=%lu pitch=%ld refresh=%lu",d->dwWidth,d->dwHeight,d->ddpfPixelFormat.dwRGBBitCount,d->lPitch,d->dwRefreshRate);return DDENUMRET_OK;
}
static BOOL WINAPI enumDriver(GUID *guid,LPSTR description,LPSTR driver,LPVOID)
{
    note("DDRAW_ADAPTER default=%d description=%s driver=%s",guid==NULL,description,driver);return TRUE;
}
#define DD(call) do {HRESULT hr=(call);if(hr!=DD_OK)return error(#call,hr);} while(0)
static int openDevice(void)
{
    typedef HRESULT (WINAPI *CreateDD)(GUID*,LPDIRECTDRAW*,IUnknown*);
    typedef HRESULT (WINAPI *EnumDD)(LPDDENUMCALLBACKA,LPVOID);
    CreateDD create;EnumDD enumerate;DDSURFACEDESC d;DDSCAPS caps;DDPIXELFORMAT pf;DDCAPS hw,sw;
    if(!loadAPI())return 0;
    create=(CreateDD)GetProcAddress(api.drawDLL,"DirectDrawCreate");if(!create)return error("DirectDrawCreate export",GetLastError());
    enumerate=(EnumDD)GetProcAddress(api.drawDLL,"DirectDrawEnumerateA");if(enumerate)enumerate(enumDriver,NULL);
    DD(create(NULL,&dev.dd,NULL));memset(&hw,0,sizeof(hw));memset(&sw,0,sizeof(sw));hw.dwSize=sizeof(hw);sw.dwSize=sizeof(sw);
    if(dev.dd->lpVtbl->GetCaps(dev.dd,&hw,&sw)==DD_OK)note("DDCAPS caps=%08lX caps2=%08lX video_total=%lu video_free=%lu",hw.dwCaps,hw.dwCaps2,hw.dwVidMemTotal,hw.dwVidMemFree);
    dev.dd->lpVtbl->EnumDisplayModes(dev.dd,0,NULL,NULL,enumMode);
    DD(dev.dd->lpVtbl->SetCooperativeLevel(dev.dd,window,DDSCL_FULLSCREEN|DDSCL_EXCLUSIVE));dev.exclusive=1;
    DD(dev.dd->lpVtbl->SetDisplayMode(dev.dd,(DWORD)width,(DWORD)height,16));dev.mode=1;
    memset(&d,0,sizeof(d));d.dwSize=sizeof(d);
    DD(dev.dd->lpVtbl->GetDisplayMode(dev.dd,&d));note("ACTUAL_MODE %lux%lu bpp=%lu pitch=%ld",d.dwWidth,d.dwHeight,d.ddpfPixelFormat.dwRGBBitCount,d.lPitch);
    if(d.dwWidth!=(DWORD)width||d.dwHeight!=(DWORD)height||d.ddpfPixelFormat.dwRGBBitCount!=16)return error("actual mode differs",0);
    memset(&d,0,sizeof(d));d.dwSize=sizeof(d);d.dwFlags=DDSD_CAPS|DDSD_BACKBUFFERCOUNT;d.dwBackBufferCount=1;
    d.ddsCaps.dwCaps=DDSCAPS_PRIMARYSURFACE|DDSCAPS_FLIP|DDSCAPS_COMPLEX|DDSCAPS_VIDEOMEMORY;
    DD(dev.dd->lpVtbl->CreateSurface(dev.dd,&d,&dev.front,NULL));caps.dwCaps=DDSCAPS_BACKBUFFER;
    DD(dev.front->lpVtbl->GetAttachedSurface(dev.front,&caps,&dev.back));memset(&pf,0,sizeof(pf));pf.dwSize=sizeof(pf);
    DD(dev.back->lpVtbl->GetPixelFormat(dev.back,&pf));note("DISPLAY_MASKS R=%08lX G=%08lX B=%08lX",pf.dwRBitMask,pf.dwGBitMask,pf.dwBBitMask);
    if(pf.dwRGBBitCount!=16 || pf.dwBBitMask!=31 || !((pf.dwRBitMask==0xf800&&pf.dwGBitMask==0x7e0)||(pf.dwRBitMask==0x7c00&&pf.dwGBitMask==0x3e0)))return error("unsupported display masks",0);
    dev.displayFormat=pf.dwRBitMask==0xf800?4:3;
    C3D_EC ec=api.Init();if(ec)return error("CIF Init",ec);dev.initialized=1;
    memset(&dev.info,0,sizeof(dev.info));dev.info.u32Size=sizeof(dev.info);ec=api.GetInfo(&dev.info);if(ec)return error("GetInfo",ec);
    note("CIF asic=%08X revision=%u total_ram=%u offscreen_bytes=%u",dev.info.u32ASICID,dev.info.u32ASICRevision,dev.info.u32TotalRAM,dev.info.u32OffScreenSize);
    note("CIF caps1=%08X caps2=%08X caps3=%08X caps4=%08X caps5=%08X",dev.info.u32CIFCaps1,dev.info.u32CIFCaps2,dev.info.u32CIFCaps3,dev.info.u32CIFCaps4,dev.info.u32CIFCaps5);
    if(!resetContext())return 0;return 1;
}
static int lockSurface(LPDIRECTDRAWSURFACE s,DDSURFACEDESC *d)
{
    memset(d,0,sizeof(*d));d->dwSize=sizeof(*d);DD(s->lpVtbl->Lock(s,NULL,d,DDLOCK_WAIT,NULL));
    if(!d->lpSurface || d->lPitch<=0 || (d->lPitch&1)){s->lpVtbl->Unlock(s,NULL);return error("invalid lock address/pitch",d->lPitch);}return 1;
}
static int unlockSurface(LPDIRECTDRAWSURFACE s) {DD(s->lpVtbl->Unlock(s,NULL));return 1;}
static int bindTarget(void)
{
    DDSURFACEDESC d;C3D_RECT r;
    if(!lockSurface(dev.back,&d))return 0;
    dev.pitch=(unsigned)d.lPitch/2;dev.drawPtr=d.lpSurface;
    if(!unlockSurface(dev.back))return 0;
    if(dev.pitch<(unsigned)width || (d.lPitch&15))return error("draw pitch alignment",d.lPitch);
    r.left=r.top=0;r.right=width;r.bottom=height;
    return state(C3D_ERS_SURF_DRAW_PTR,&dev.drawPtr)&&val(C3D_ERS_SURF_DRAW_PITCH,dev.pitch)&&val(C3D_ERS_SURF_DRAW_PF,dev.displayFormat)&&state(C3D_ERS_SURF_VPORT,&r);
}
static int useFill,syncZClear;
static int cpuClears,lockedClears,asyncClears;
static int depthClear(int method)
{
    DDSURFACEDESC d;HRESULT hr;unsigned bytes;
    // DirectDraw reads only the fill value for DEPTHFILL. Use the same
    // descriptor on each frame and keep the first-fill verification.
    static DDBLTFX fx;
    if(!dev.z){
        memset(&d,0,sizeof(d));d.dwSize=sizeof(d);d.dwFlags=DDSD_CAPS|DDSD_WIDTH|DDSD_HEIGHT|DDSD_ZBUFFERBITDEPTH;
        d.dwWidth=width;d.dwHeight=height;d.dwZBufferBitDepth=16;d.ddsCaps.dwCaps=DDSCAPS_ZBUFFER|DDSCAPS_VIDEOMEMORY;
        DD(dev.dd->lpVtbl->CreateSurface(dev.dd,&d,&dev.z,NULL));
        DD(dev.back->lpVtbl->AddAttachedSurface(dev.back,dev.z));dev.zAttached=1;
    }
    if(method==2){
        fx.dwSize=sizeof(fx);fx.dwFillDepth=65535;
        hr=dev.z->lpVtbl->Blt(dev.z,NULL,NULL,NULL,DDBLT_DEPTHFILL|DDBLT_WAIT,&fx);
        if(hr!=DD_OK)return error("depth DDraw fill (no fallback)",hr);
        if(!syncZClear&&dev.zVerified&&dev.zPitch==dev.pitch){
            asyncClears++;
            return state(C3D_ERS_SURF_Z_PTR,&dev.zPtr)&&val(C3D_ERS_SURF_Z_PITCH,dev.pitch);
        }
        lockedClears++;
    }else cpuClears++;
    if(!lockSurface(dev.z,&d))return 0;
    bytes=((height-1)*dev.pitch+width)*2;
    if((unsigned)d.lPitch<dev.pitch*2 || (unsigned)d.lPitch*(unsigned)height<bytes || ((DWORD)d.lpSurface&7)){
        unlockSurface(dev.z);return error("depth extent/alignment",d.lPitch);
    }
    if(method!=2)memset(d.lpSurface,255,bytes);
    else {
        unsigned stride=(unsigned)d.lPitch/2,at,gap=stride-width,limit=bytes/2;
        WORD *z=(WORD*)d.lpSurface;
        if(z[0]!=65535 || z[(height-1)*stride+width-1]!=65535){unlockSurface(dev.z);return error("depth fill readback mismatch",0);}
        if(stride!=dev.pitch)for(at=width;at<limit;at+=stride)memset(z+at,255,2*((limit-at<gap)?limit-at:gap));
        else dev.zVerified=1;
    }
    dev.zPtr=d.lpSurface;dev.zPitch=(unsigned)d.lPitch/2;if(!unlockSurface(dev.z))return 0;
    return state(C3D_ERS_SURF_Z_PTR,&dev.zPtr)&&val(C3D_ERS_SURF_Z_PITCH,dev.pitch);
}
static unsigned short packed(unsigned rgb)
{
    unsigned short c=(unsigned short)(((rgb>>8)&0xf800)|((rgb>>5)&0x7e0)|((rgb>>3)&31));return dev.displayFormat==3?convert565(c,3):c;
}
static int clearColor(unsigned rgb,int cpu)
{
    if(cpu){DDSURFACEDESC d;int y,x;WORD c=packed(rgb);if(!lockSurface(dev.back,&d))return 0;
        for(y=0;y<height;++y){WORD *row=(WORD*)((BYTE*)d.lpSurface+y*d.lPitch);for(x=0;x<width;++x)row[x]=c;}return unlockSurface(dev.back);}
    DDBLTFX fx;memset(&fx,0,sizeof(fx));fx.dwSize=sizeof(fx);fx.dwFillColor=packed(rgb);
    DD(dev.back->lpVtbl->Blt(dev.back,NULL,NULL,NULL,DDBLT_COLORFILL|DDBLT_WAIT,&fx));return 1;
}
static unsigned blitCount,flipCount;
static int present(int blit)
{
    if(blit){DD(dev.front->lpVtbl->Blt(dev.front,NULL,dev.back,NULL,DDBLT_WAIT,NULL));++blitCount;}
    else {DD(dev.front->lpVtbl->Flip(dev.front,NULL,DDFLIP_WAIT));++flipCount;}return 1;
}
static int completion(void)
{
    DDSURFACEDESC d;if(!lockSurface(dev.back,&d))return 0;
    volatile WORD sample=*(WORD*)d.lpSurface;(void)sample;return unlockSurface(dev.back);
}
struct Texture {
    LPDIRECTDRAWSURFACE surface[11];C3D_HTX handle;C3D_HTXPAL palette;
    C3D_TMAP map;C3D_CODEBOOKENTRY book[256];unsigned bytes,levels,allocated;const BYTE *expected;
    Texture(){memset(this,0,sizeof(*this));}
};
static int releaseTexture(Texture *t)
{
    unsigned i;
    if(t->handle){C3D_EC ec=api.TextureUnreg(t->handle);if(ec){fatal=1;return error("TextureUnreg (VRAM retained until Term)",ec);}t->handle=NULL;}
    if(t->palette){C3D_EC ec=api.TexturePaletteDestroy(t->palette);if(ec){fatal=1;return error("PaletteDestroy",ec);}t->palette=NULL;}
    for(i=0;i<11;++i)if(t->surface[i]){t->surface[i]->lpVtbl->Release(t->surface[i]);t->surface[i]=NULL;}return 1;
}
#include "options.h"
static int loadBank(void)
{
    static int loaded;char path[MAX_PATH];unsigned hash=2166136261u,i;
    if(loaded)return 1;
    if(!GetModuleFileNameA(NULL,path,sizeof(path))||!strrchr(path,'\\')||strlen(path)>MAX_PATH-14)return 0;
    strcpy(strrchr(path,'\\')+1,city==4?"JUNGLE.DAT":city?"CITY.DAT":"QUALITY.DAT");
    FILE *f=fopen(path,"rb");if(!f)return error("texture bank open",errno);
    size_t n=fread(bank,1,sizeof(bank),f);int extra=fgetc(f);fclose(f);
    if(city==2||city==3){
        const int *slots=city==2?SKYslots:DEEPslots;
        strcpy(strrchr(path,'\\')+1,city==2?"SKY.DAT":"DEEP.DAT");
        FILE *patch=fopen(path,"rb");
        if(!patch)return error("flight artwork open",errno);
        int ok=1;
        for(int j=0;slots[j]>=0;j++){
            int m=slots[j];
            for(int k=0;k<2;k++){
                const int *offset=k?rgbOffset:vqOffset;
                size_t size=offset[m+1]-offset[m];
                if(fread(bank+offset[m],1,size,patch)!=size)ok=0;
            }
        }
        if(fgetc(patch)!=EOF)ok=0;
        fclose(patch);
        if(!ok)return error("flight artwork size",0);
    }
    for(i=0;i<n;++i){hash^=bank[i];hash*=16777619u;}
    if(n!=sizeof(bank)||extra!=EOF||hash!=(city==4?JUNGLEHASH:city==3?DEEPHASH:city==2?SKYHASH:city?CITYHASH:BANKHASH))return error("texture bank integrity",hash);
    if(sunVault()){
        strcpy(strrchr(path,'\\')+1,"PRELIT.DAT");
        FILE *lit=fopen(path,"rb");if(!lit)return error("prelit bank open",errno);
        n=fread(prelit,1,sizeof(prelit),lit);extra=fgetc(lit);fclose(lit);
        hash=2166136261u;
        for(i=0;i<n;i++){hash^=prelit[i];hash*=16777619u;}
        if(n!=sizeof(prelit)||extra!=EOF||hash!=PRELIT_HASH)return error("prelit bank integrity",hash);
        strcpy(strrchr(path,'\\')+1,"VAULT17.DAT");
        FILE *art=fopen(path,"rb");if(!art)return error("vault art open",errno);
        n=fread(vaultArt,1,sizeof(vaultArt),art);extra=fgetc(art);fclose(art);
        hash=2166136261u;
        for(i=0;i<n;++i){hash^=vaultArt[i];hash*=16777619u;}
        if(n!=sizeof(vaultArt)||extra!=EOF||hash!=VAULT_HASH)return error("vault art integrity",hash);
    }
    loaded=1;return 1;
}
// Build the RGB565 sun before timing and retain
// the source bytes for the same residency readback as the original bank.
static BYTE sunPixels[175000];
static const WORD *rgbLevel(int m,int size){
    const BYTE *p=bank+rgbOffset[m];
    for(int n=original[m];n>size;n/=2)p+=levelBytes(n,0);
    return (const WORD*)p;
}
static int sat(int x,int limit){return x<limit?x:limit;}
static const BYTE *makeSun(int size,int levels){
    BYTE *dest=sunPixels;
    for(int l=0;l<levels;l++,size/=2){
        const WORD *a=rgbLevel(6,size);
        WORD *out=(WORD*)dest;
        for(int j=0;j<size*size;j++){
            int r=a[j]>>11,g=(a[j]>>5)&63,blue=a[j]&31;
            // Bake the wide halo and five inner additive disks in one sky sprite.
            int ix=((j%size)*2+1-size)*368+size*136;
            int iy=((j/size)*2+1-size)*368+size*136;
            WORD core=0;
            if(ix>=0&&iy>=0&&ix<272*size&&iy<272*size)core=a[(iy/272)*size+ix/272];
            r+=5*(core>>11);g=g*180/255+5*((core>>5)&63);
            blue=blue*65/255+5*(core&31)*172/255;
            out[j]=(WORD)((sat(r,31)<<11)|(sat(g,63)<<5)|sat(blue,31));
        }
        dest+=levelBytes(size,0);
    }
    return sunPixels;
}
static int makeTexture(Texture *t,const Test *c)
{
    unsigned w=c->size,h=c->size,l,offsets[11],sizes[11],total=0,i;DDSURFACEDESC d;
    unsigned char *data,*linear;C3D_EC ec;
    t->map.u32Size=sizeof(t->map);t->map.eTexFormat=(C3D_ETEXFMT)c->format;t->map.u32MaxMapXSizeLg2=logtwo(w);t->map.u32MaxMapYSizeLg2=logtwo(h);
    t->map.bMipMap=c->mips;t->map.bClampS=t->map.bClampT=c->clamp;t->map.bAlphaBlend=c->texop==2;
    t->map.eTexTiling=c->tiled?C3D_ETEXTILE_ON:C3D_ETEXTILE_DEFAULT;
    t->levels=c->mips?logtwo(w)+1:1;
    for(l=0;l<t->levels;++l){unsigned lw=w>>l,lh=h>>l;if(!lw)lw=1;if(!lh)lh=1;
        offsets[l]=total;sizes[l]=c->format==20?((lw+1)/2)*((lh+1)/2):lw*lh*2;
        total+=(sizes[l]+7)&~7u;
    }
    data=(unsigned char*)calloc(total,1);linear=(unsigned char*)malloc(w*h*2);
    if(!data||!linear){free(data);free(linear);return error("CPU texture allocation",total);}
    if(!loadBank()){free(data);free(linear);return 0;}
    int index=c->pattern,vq=c->format==20;
    const BYTE *p;
    if(index>=27){
        if(index!=27||vq||total>sizeof(sunPixels)){free(data);free(linear);return error("derived texture extent",total);}
        p=makeSun(w,t->levels);
    }else{
    if(extraTile(index)||bakedMap(index)){
        int atlas=extraTile(index);
        unsigned off=atlas?vaultOffset[index]:lightOffset[index];
        unsigned capacity=atlas?sizeof(vaultArt):sizeof(prelit);
        unsigned native=atlas||index!=9?256:128;
        unsigned skip=0,extent=0;
        for(unsigned n=native;n>w;n/=2)skip+=levelBytes(n,1);
        for(unsigned level=0;level<t->levels;level++)extent+=levelBytes(w>>level,1);
        if(w>native||off+2048+skip+extent>capacity){free(data);free(linear);return error("lit texture extent",total);}
        const BYTE *book=(atlas?vaultArt:prelit)+off;
        p=book+2048+skip;
        if(vq)memcpy(t->book,book,2048);
        else{
            // Use the same baked texels for RGB565. Keep the source alive for readback.
            static BYTE decoded[7][175000];
            int id=atlas?6:index==8?4:index==9?5:index-2;
            if(id<0||id>=7||total>sizeof(decoded[0])){free(data);free(linear);return error("lit RGB extent",total);}
            BYTE *dst=decoded[id];
            for(level=0;level<t->levels;level++){
                unsigned side=w>>level;
                WORD *pixels=(WORD*)dst;
                for(unsigned y=0;y<side;y++)for(unsigned x=0;x<side;x++){
                    unsigned code=p[(y/2)*((side+1)/2)+x/2];
                    pixels[y*side+x]=((const WORD*)book)[4*code+2*(y&1)+(x&1)];
                }
                p+=levelBytes(side,1);dst+=levelBytes(side,0);
            }
            p=decoded[id];
        }
    }else{
    p=bank+(vq?vqOffset[index]:rgbOffset[index]);
    if(vq){memcpy(t->book,p,2048);p+=2048;}
    for(int n=original[index];n>c->size;n/=2)p+=levelBytes(n,vq);
    if(p+total>bank+sizeof(bank)){free(data);free(linear);return error("bank extent",total);}
    }
    }
    memcpy(data,p,total);t->expected=p;
    free(linear);
    for(l=0;l<(c->placed?t->levels:1);++l){
        memset(&d,0,sizeof(d));d.dwSize=sizeof(d);d.dwFlags=DDSD_CAPS|DDSD_WIDTH|DDSD_HEIGHT;
        if(c->placed){
            unsigned iw=(w>>l)/2,ih=(h>>l)/2;if(iw<2)iw=2;if(ih<2)ih=2;
            d.dwWidth=iw;d.dwHeight=ih;d.dwFlags|=DDSD_PIXELFORMAT;d.ddsCaps.dwCaps=DDSCAPS_TEXTURE|DDSCAPS_VIDEOMEMORY|DDSCAPS_LOCALVIDMEM;
            d.ddpfPixelFormat.dwSize=sizeof(d.ddpfPixelFormat);d.ddpfPixelFormat.dwFlags=DDPF_RGB;d.ddpfPixelFormat.dwRGBBitCount=8;
            d.ddpfPixelFormat.dwRBitMask=0xf800;d.ddpfPixelFormat.dwGBitMask=0x7e0;d.ddpfPixelFormat.dwBBitMask=31;
        }else {d.dwWidth=total>524288?512:256;d.dwHeight=(total+2*d.dwWidth-1)/(2*d.dwWidth);d.ddsCaps.dwCaps=DDSCAPS_OFFSCREENPLAIN|DDSCAPS_VIDEOMEMORY|DDSCAPS_LOCALVIDMEM;}
        HRESULT hr=dev.dd->lpVtbl->CreateSurface(dev.dd,&d,&t->surface[l],NULL);
        if(hr!=DD_OK){free(data);return error("texture CreateSurface (no fallback)",hr);}
        if(!lockSurface(t->surface[l],&d)){free(data);return 0;}
        unsigned need=c->placed?sizes[l]:total,extent=(unsigned)d.lPitch*d.dwHeight;
        if(need>extent || ((DWORD)d.lpSurface&7)) {unlockSurface(t->surface[l]);free(data);return error("texture capacity/alignment",need);}
        memcpy(d.lpSurface,data+(c->placed?offsets[l]:0),need);t->allocated+=extent;
        if(c->placed)t->map.apvLevels[l]=d.lpSurface;
        else for(i=0;i<t->levels;++i)t->map.apvLevels[i]=(BYTE*)d.lpSurface+offsets[i];
        if(!unlockSurface(t->surface[l])){free(data);return 0;}
        note("TEXTURE level=%u bytes=%u pitch=%ld allocation=%u placement=%s",l,need,d.lPitch,extent,c->placed?"texture8":"arena16");
    }
    free(data);t->bytes=total;
    if(c->format==20){
        if(!api.TexturePaletteCreate || !api.TexturePaletteDestroy)return error("VQ palette exports missing",ERROR_PROC_NOT_FOUND);
        ec=api.TexturePaletteCreate(C3D_ECI_TMAP_VQ,t->book,&t->palette);note("PALETTE_CREATE ec=%u",ec);
        if(ec||!t->palette)return error("VQ palette create",ec);t->map.htxpalTexPalette=t->palette;
        /* Match the renderer's experimental chain recipe for sub-2x2 tail indices. */
        if(c->mips)for(i=t->levels-2;i<11;++i)t->map.apvLevels[i]=t->map.apvLevels[t->levels-3];
        else for(i=1;i<11;++i)t->map.apvLevels[i]=t->map.apvLevels[0];
    }
    ec=api.TextureReg(&t->map,&t->handle);note("TEXTURE_REG format=%d size=%d mip=%d tiled=%d placed=%d bytes=%u allocated=%u ec=%u handle=%d",c->format,c->size,c->mips,c->tiled,c->placed,t->bytes,t->allocated,ec,t->handle!=NULL);
    return ec||!t->handle?error("TextureReg",ec):1;
}
static C3D_VTCF vertices[6144];
static void *vertexPointers[6144];
static unsigned meshIndices[6144];
static int vertexCount;
static void quad(C3D_VTCF *v,float x,float y,float right,float bottom,float z,unsigned rgb,float alpha,float uv,float perspective)
{
    int i;for(i=0;i<4;++i){float u=(i==1||i==2)?uv:0.0f,t=i>=2?uv:0.0f;
        v[i].x=u?right:x;v[i].y=t?bottom:y;v[i].z=z;v[i].w=(i==1||i==2)?perspective:1.0f;
        v[i].s=u*v[i].w;v[i].t=t*v[i].w;v[i].r=(float)((rgb>>16)&255);v[i].g=(float)((rgb>>8)&255);v[i].b=(float)(rgb&255);v[i].a=alpha;
    }v[5]=v[3];v[4]=v[2];v[3]=v[0];
}
static int baseState(const Test *c,Texture *t)
{
    C3D_COLOR fog;SET_CIF_COLOR(fog,32,64,192,c->id==459||c->id==617?255:c->id==458||c->id==190?128:0);
    if(!val(C3D_ERS_VERTEX_TYPE,(diagnostic==TL_MODE||(c->id>=630&&c->id<=638))?C3D_EV_TLVERTEX:C3D_EV_VTCF)||!val(C3D_ERS_PRIM_TYPE,C3D_EPRIM_TRI)||!val(C3D_ERS_SHADE_MODE,C3D_ESH_SMOOTH)||
       !val(C3D_ERS_TMAP_EN,t!=NULL)||!val(C3D_ERS_ALPHA_SRC,C3D_EASRC_ONE)||!val(C3D_ERS_ALPHA_DST,C3D_EADST_ZERO)||
       !val(C3D_ERS_Z_MODE,c->depth?C3D_EZMODE_TESTON_WRITEZ:C3D_EZMODE_OFF))return 0;
    if(c->depth && !val(C3D_ERS_Z_CMP_FNC,C3D_EZCMP_LEQUAL))return 0;
    // Vault binds its own fog and first texture before any scene draw.
    int sceneState=c->scene==2&&lateSky();
    if(!sceneState&&(dev.info.u32CIFCaps1&C3D_CAPS1_FOG)){if(!state(C3D_ERS_FG_CLR,&fog)||!val(C3D_ERS_FOG_EN,c->id==616||c->id==617))return 0;}
    if(c->dither>=0 && !val(C3D_ERS_DITHER_EN,c->dither))return 0;
    if(t && ((!sceneState&&!state(C3D_ERS_TMAP_SELECT,&t->handle))||!val(C3D_ERS_TMAP_FILTER,c->filter)||!val(C3D_ERS_TMAP_LIGHT,c->light)||
       !val(C3D_ERS_TMAP_TEXOP,c->texop)||!val(C3D_ERS_TMAP_PERSP_COR,c->perspective)))return 0;
    if(c->blend){unsigned src=1,dst=1;
        if(c->blend==1){src=4;dst=5;}if(c->blend==2){src=2;dst=0;}if(c->blend==4)src=4;
        if(!val(C3D_ERS_ALPHA_SRC,src)||!val(C3D_ERS_ALPHA_DST,dst))return 0;
    }return 1;
}
static int beginRender(void)
{
    C3D_EC ec=api.RenderBegin(dev.context);if(ec)return error("RenderBegin",ec);dev.active=1;return 1;
}
static C3D_TLVERTEX packedTL[1536];
static int submit(int offset,int count,int drawAPI=0,void **source=NULL)
{
    if(source&&diagnostic==TL_MODE){
        if(count>1536)return error("TL batch overflow",count);
        memcpy(vertexPointers,source,count*sizeof(void*));source=NULL;
    }
    void **batch=source?source:vertexPointers+offset;
    if(recording)recording->calls++;
    double stamp=currentMaterial?nowMS():0.;
    C3D_EC ec;
    if(diagnostic==TL_MODE){
        if(count>1536)return error("TL batch overflow",count);
        for(int j=0;j<count;j++){
            C3D_VTCF &v=*(C3D_VTCF*)vertexPointers[offset+j];
            C3D_TLVERTEX &b=packedTL[j];
            b.x=v.x;b.y=v.y;b.z=v.z/65535.f;b.w=v.w;
            b.tu=v.w?v.s/v.w:0;b.tv=v.w?v.t/v.w:0;
            b.r=(BYTE)v.r;b.g=(BYTE)v.g;b.b=(BYTE)v.b;b.a=(BYTE)v.a;b.spec_a=b.a;
            vertexPointers[offset+j]=&b;
        }
    }
    if(diagnostic==MESH_MODE){
        if(!api.RenderPrimMesh)return error("RenderPrimMesh unavailable",0);
        drawAPI=2;
    }
    if(drawAPI==1 && api.RenderPrimStrip)ec=api.RenderPrimStrip(vertices+offset,count);
    else if(drawAPI==2 && api.RenderPrimMesh)ec=api.RenderPrimMesh(batch,meshIndices,count);
    else ec=api.RenderPrimList(batch,count);
    if(currentMaterial)measureDraw(batch,count,nowMS()-stamp);
    return ec?error("RenderPrim",ec):1;
}
static void geometry(const Test *c,int validation)
{
    int i;vertexCount=c->triangles*3;if(validation||c->id==618||c->id==619)vertexCount=6;
    for(i=0;i<vertexCount;i+=6){float x=16,y=16,r=(float)width-16,b=(float)height-16;
        unsigned color=c->kind==TEXTURE||c->kind==UPLOAD?0xffffff:0xc04020;float alpha=c->fog?128.0f:255.0f;
        if(c->light)color=0x808080;if(c->blend)alpha=128;
        if(!validation && c->api==2 && c->kind==TEXTURE && !c->residents && i>=vertexCount*3/4)alpha=112;
        if(!validation && c->api==1 && (c->kind==DRAW||c->kind==TEXTURE)){x=(float)(16+(i/6*7)%(width-40));y=(float)(16+(i/6*11)%(height-40));r=x+2;b=y+2;}
        if(!validation && c->api==2){int col=i/6%8,row=i/48%6;x=16+col*(width-32)/8.0f;y=16+row*(height-32)/6.0f;r=x+(width-32)/7.0f;b=y+(height-32)/5.0f;}
        quad(vertices+i,x,y,r,b,30000,color,alpha,c->clamp?2.0f:c->mips?16.0f:1.0f,validation?1.0f:(c->perspective?0.3f:1.0f));
    }
    for(i=0;i<6144;++i){vertexPointers[i]=vertices+i;meshIndices[i]=(unsigned)i;}
}
static unsigned hashPixels(const DDSURFACEDESC *d)
{
    unsigned hash=2166136261u;int x,y;for(y=0;y<height;++y){const WORD *row=(const WORD*)((const BYTE*)d->lpSurface+y*d->lPitch);
        for(x=0;x<width;++x){hash^=row[x];hash*=16777619u;}}return hash;
}
static int savePPM(const DDSURFACEDESC *d,int phaseID=-1)
{
    char path[MAX_PATH];FILE *f;int x,y;unsigned char rgb[4800];sprintf(path,"%s\\T%03d.PPM",runDir,currentID);
    if(phaseID>=0)sprintf(path,"%s\\T%03dP%d.PPM",runDir,currentID,phaseID);
    f=fopen(path,"wb");if(!f)return error("capture open",errno);fprintf(f,"P6\n%d %d\n255\n",width,height);
    for(y=0;y<height;++y){const WORD *row=(const WORD*)((const BYTE*)d->lpSurface+y*d->lPitch);
        for(x=0;x<width;++x){unsigned c=expandWord(row[x],dev.displayFormat);rgb[3*x]=(BYTE)(c>>16);rgb[3*x+1]=(BYTE)(c>>8);rgb[3*x+2]=(BYTE)c;}if(fwrite(rgb,3,width,f)!=(size_t)width){fclose(f);return error("capture row",errno);}}
    int bad=ferror(f);if(fclose(f)||bad)return error("capture write",errno);note("CAPTURE %s",path);return 1;
}
static int colorNear(unsigned actual,unsigned expected,int tolerance)
{
    int r=(int)((actual>>16)&255)-(int)((expected>>16)&255),g=(int)((actual>>8)&255)-(int)((expected>>8)&255),b=(int)(actual&255)-(int)(expected&255);
    return abs(r)<=tolerance && abs(g)<=tolerance && abs(b)<=tolerance;
}
static unsigned blendExpected(unsigned s,unsigned d,int blend)
{
    unsigned result=0;int k;for(k=0;k<3;++k){unsigned sc=(s>>(k*8))&255,dc=(d>>(k*8))&255,v=sc;
        if(blend==1)v=(sc*128+dc*127)/255;if(blend==2)v=sc*dc/255;if(blend==3)v=sc+dc;if(blend==4)v=sc*128/255+dc;
        if(v>255)v=255;result|=v<<(k*8);}return result;
}
/* Returns 1 verified, 2 rendered but no analytic oracle, 0 failure. */
static int validate(const Test *c,Texture *t)
{
    DDSURFACEDESC d;int analytic=1,bad=0,samples=0,i,j;unsigned expected=0xc04020;
    Test reference=*c;reference.triangles=2;
    if(!clearColor(0x202020,c->kind==CLEARTEST&&c->api)||!bindTarget())return 0;
    if(c->depth && !depthClear(c->depth==2?2:1))return 0;
    if(!baseState(&reference,t))return 0;
    geometry(&reference,1);if(!beginRender())return 0;
    if(c->fog&&!val(C3D_ERS_FOG_EN,1)){endRender();return 0;}
    if(c->kind!=CLEARTEST && !submit(0,6)){endRender();return 0;}
    if(c->kind==CLEARTEST)expected=0x202020;
    if(c->depth){
        quad(vertices,16,16,(float)width-16,(float)height-16,50000,0x20c040,255,1,1);
        if(c->depth==3){if(!val(C3D_ERS_Z_MODE,C3D_EZMODE_TESTON)||!val(C3D_ERS_Z_CMP_FNC,C3D_EZCMP_EQUAL)){endRender();return 0;}
            quad(vertices,16,16,(float)width-16,(float)height-16,30000,0x20c040,255,1,1);expected=0x20c040;}
        if(!submit(0,6)){endRender();return 0;}
    }
    if(!endRender())return 0;
    if(!lockSurface(dev.back,&d))return 0;note("READBACK hash=%08X pitch=%ld",hashPixels(&d),d.lPitch);
    if(t && (c->filter!=0||c->mips||c->light==2||c->texop>1||c->clamp||c->depth))analytic=0;
    if(c->fog)analytic=0; /* fog alpha convention varies: capture for manual review */
    if(analytic)for(j=0;j<4;++j)for(i=0;i<4;++i){
        int x=16+(int)((i+0.375)*(width-32)/4.0),y=16+(int)((j+0.375)*(height-32)/4.0);
        WORD word=*(WORD*)((BYTE*)d.lpSurface+y*d.lPitch+x*2);unsigned actual=expandWord(word,dev.displayFormat),want=expected;
        if(t){unsigned tx=(unsigned)((x+0.5-16)*c->size/(width-32)),ty=(unsigned)((y+0.5-16)*c->size/(height-32));
            WORD src=bookColor(patternIndex(tx/2,ty/2,c->size/2,c->size/2));want=expandWord(convert565(src,c->format==20?4:c->format),c->format==20?4:c->format);
            if(c->light==1)want=blendExpected(want,0x808080,2);
            if(c->texop==1&&!src)want=0x202020;
        }
        if(c->blend)want=blendExpected(want,0x202020,c->blend);
        if(!colorNear(actual,want,12)){++bad;note("PIXEL_FAIL x=%d y=%d actual=%06X expected=%06X",x,y,actual,want);}++samples;
    }
    note("PIXELS analytic=%d samples=%d bad=%d tolerance=12",analytic,samples,bad);
    if((captureAll||bad||!analytic)&&!savePPM(&d)){unlockSurface(dev.back);return 0;}
    if(!unlockSurface(dev.back))return 0;
    if(!present(c->blit))return 0;
    if(holdMS){DWORD start=GetTickCount();while(pump() && GetTickCount()-start<(DWORD)holdMS)Sleep(10);}
    return bad?0:analytic?1:2;
}
struct Timing {int triSum;double clear,setup,begin,submit,end,sync,present,upload,wall;int frames;};
static Timing trialTimes[20];
static int trialCount;
static double completedTime(const Timing *t) {return t->clear+t->setup+t->begin+t->submit+t->end+t->sync+t->upload;}
static double median(double *v,int n)
{
    int i,j;for(i=1;i<n;++i){double item=v[i];j=i;while(j>0&&v[j-1]>item){v[j]=v[j-1];--j;}v[j]=item;}
    return n%2?v[n/2]:(v[n/2-1]+v[n/2])/2;
}
static void summarize(const Test *c,const char *status)
{
    int i;double comp[20],sub[20],ends[20],syncs[20],presents[20],cp=0,sp=0,ep=0,sy=0,pp=0,mn=0,mx=0;
    for(i=0;i<trialCount;++i){const Timing *t=trialTimes+i;double n=(double)t->frames;
        comp[i]=completedTime(t)/n;sub[i]=t->submit/n;ends[i]=t->end/n;syncs[i]=t->sync/n;presents[i]=t->present/n;}
    if(trialCount){cp=median(comp,trialCount);sp=median(sub,trialCount);ep=median(ends,trialCount);sy=median(syncs,trialCount);pp=median(presents,trialCount);mn=comp[0];mx=comp[trialCount-1];}
    fprintf(summaryFile,"T%03d %-36s %s trials=%d\n",c->id,c->name,status,trialCount);
    if(trialCount)fprintf(summaryFile,"  median completed %.4f ms/frame (min %.4f max %.4f), submit %.4f end %.4f sync %.4f present %.4f; completed CPU frames/s %.2f (variable triangles, see FRAMES.CSV)\n",cp,mn,mx,sp,ep,sy,pp,cp>0?1000/cp:0);
    if(trialCount && (c->id==222||c->id==223))fprintf(summaryFile,"  nominal full-quad Mpixels/s %.3f (estimated covered area / completed CPU time)\n",cp>0?(width-32)*(height-32)*(c->triangles/2)/cp/1000.0:0);
    durable(summaryFile);
}
static void result(const Test *c,const char *status,int trial,const Timing *t)
{
    Timing zero;double completed;memset(&zero,0,sizeof(zero));if(!t)t=&zero;
    completed=completedTime(t);
    if(trial>0 && t->frames>0 && (!strcmp(status,"VERIFIED_SAMPLES") || !strcmp(status,"API_OK_UNVERIFIED"))) {if(trialCount<20)trialTimes[trialCount++]=*t;}
    if(trial==0)summarize(c,status);
    fprintf(csv,"%d,%s,%s,%d,%d,%d,%d,%d,%d,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",c->id,c->name,status,trial,width,height,t->frames,t->frames?(t->triSum+t->frames/2)/t->frames:0,c->scene==2?batchSize:c->batch,t->clear,t->setup,t->begin,t->submit,t->end,t->sync,t->present,t->upload,completed,t->wall);
    durable(csv);note("RESULT id=%d status=%s trial=%d frames=%d completed_ms=%.3f submit_ms=%.3f end_ms=%.3f sync_ms=%.3f present_ms=%.3f",c->id,status,trial,t->frames,completed,t->submit,t->end,t->sync,t->present);durable(logFile);
}
#include "lab.h"
#pragma warning(push)
#pragma warning(disable:4710) /* VC6 inlining heuristic */
#include <math.h>
namespace Vault {
const float pi=3.14159265f;
static float S(float a){return (float)sin(a);}
static float C(float a){return (float)cos(a);}
struct V{
    float x,y,z;
    V(float a=0,float b=0,float c=0):x(a),y(b),z(c){}
    V operator+(V b)const{return V(x+b.x,y+b.y,z+b.z);}
    V operator-(V b)const{return V(x-b.x,y-b.y,z-b.z);}
    V operator*(float f)const{return V(x*f,y*f,z*f);}
};
static V eye,R,U,F;
static float clockT,angle;
static int mirror,rich,count[28],overflow,tris;
static C3D_VTCF list[28][12288];
static double spans[10000];
static int loads[10000];
struct Point{V p;float u,v;};
static inline float plane(const V &p,int side){
    switch(side){case 0:return p.z-.55f;case 1:return p.z*320-p.x*382;
    case 2:return p.z*320+p.x*382;case 3:return p.z*240-p.y*382;default:return p.z*240+p.y*382;}
}
static V camera(V a){
    if(mirror)a.y=-a.y;
    V p=a-eye;
    return V(R.x*p.x+R.y*p.y+R.z*p.z,U.x*p.x+U.y*p.y+U.z*p.z,F.x*p.x+F.y*p.y+F.z*p.z);
}
#ifdef ROUTE_COMPILER
static float clamp(float a){return a<0?0:a>1?1:a;}
#else
static inline float clamp(float a){return a<0?0:a>1?1:a;}
#endif
// Distances for ornaments use the entire group, not the individual triangles.
static inline float reach(float distance,float start,float end){
    float v=clamp((end-distance)/(end-start));
    return v*v*(3-2*v);
}
static inline unsigned dimRGB(unsigned col,float amount){
    if(amount>=1)return col;
    return ((unsigned)(((col>>16)&255)*amount)<<16)|
           ((unsigned)(((col>>8)&255)*amount)<<8)|(unsigned)((col&255)*amount);
}
// A conservative bounding sphere rejects only groups wholly outside the
// camera frustum. The same test also works in the reflected coordinate system.
static int inView(V center,float radius){
    V p=camera(center);
    return p.z+radius>=.55f && fabs(p.x)*382<=320*p.z+500*radius &&
        fabs(p.y)*382<=240*p.z+452*radius;
}
static int culled;
static void project(C3D_VTCF &v,V p,float w,const Point &q){
        v.x=width*clamp(.5f+(382.0f/640)*p.x*w);v.y=height*clamp(.5f-(382.0f/480)*p.y*w);
        v.z=63500-34500*w;v.w=.5f*w;v.s=q.u*v.w;v.t=q.v*v.w;
}
#include "route.h"
static float emission=1;
#ifdef ROUTE_COMPILER
enum { buildingRoute=1 };
#else
enum { buildingRoute=0 };
#endif
static int fastFaces,fallbackFaces;
static inline void expandQuad(int m,C3D_VTCF *projFast){
    if(fixedView&&!partialFan){
        if(emitFullQuad(m,projFast))return;
    }
    float eps=.45f*(width*height/307200.0f);
    int mask=0;
    for(int h=2;h<4;++h){
        float area=(projFast[h-1].x-projFast[0].x)*(projFast[h].y-projFast[0].y)-(projFast[h-1].y-projFast[0].y)*(projFast[h].x-projFast[0].x);
        if(area<=-eps||area>=eps){
            mask|=1<<(h-2);
        }
    }
    // Expand the projected quad in place, after both area tests.
    if(mask==3){
        if(!partialFan&&!buildingRoute){
            void **p=refs[m]+count[m];
            p[0]=p[3]=projFast;p[1]=projFast+1;
            p[2]=p[4]=projFast+2;p[5]=projFast+3;
            count[m]+=6;return;
        }
        contiguous(m,count[m],6);
        projFast[5]=projFast[3];projFast[4]=projFast[2];projFast[3]=projFast[0];
        count[m]+=6;
    }else if(mask){
        contiguous(m,count[m],3);
        if(mask==2){projFast[1]=projFast[2];projFast[2]=projFast[3];}
        count[m]+=3;
    }
}
static inline void materialQuad(const Surface &f,const Cached **cv,C3D_VTCF *out){
    const Tint &t=tints[&f-route.face];
    for(int h=0;h<4;h++){
        const Cached &s=*cv[h];C3D_VTCF &v=out[h];
        v.x=s.sx;v.y=s.sy;v.z=s.sz;v.w=s.hw;
        v.s=(h==1||h==2?t.u:f.du)*v.w;v.t=(h>=2?t.v:f.dv)*v.w;
        v.r=t.r;v.g=t.g;v.b=t.b;v.a=s.alpha;
    }
}
static void litQuad(const Surface &f,const Cached **cv,C3D_VTCF *out){
    materialQuad(f,cv,out);
    for(int h=0;h<4;h++){
        float sh=cv[h]->shade;C3D_VTCF &v=out[h];
        v.r*=sh;v.g*=sh*.96f;v.b*=.62f+sh*.38f;
    }
}
template<int interior> static int emitCachedFace(const Surface &f){
    if(cpu)cpuPart(CPU_CACHE);
    const Cached *cv0,*cv1,*cv2,*cv3;
    {
        cv0=cachedIndex<interior>(f.index[0]);cv1=cachedIndex<interior>(f.index[1]);
        cv2=cachedIndex<interior>(f.index[2]);cv3=cachedIndex<interior>(f.index[3]);
    }
    if(cpu)cpuPart(2);
    if(!interior){
        unsigned char cAnd=(unsigned char)(cv0->clip&cv1->clip&cv2->clip&cv3->clip);
        if(cAnd){if(cpu){cpu->faces++;cpuPart(0);}fastFaces++;return 1;}
        if(cv0->clip|cv1->clip|cv2->clip|cv3->clip){if(cpu)cpuPart(0);fallbackFaces++;return 0;}
    }
    int m=f.material;
    if(count[m]+6>12288){overflow=1;if(cpu){cpu->faces++;cpuPart(0);}fastFaces++;return 1;}
    const Cached *cv[4]={cv0,cv1,cv2,cv3};
    if(cpu){cpu->faces++;cpuPart(3);}
    C3D_VTCF *dst=list[m]+count[m];
    if(m==6||m==7||m==10||m==5||m==13||m==26||m==24||m==27)materialQuad(f,cv,dst);
    else litQuad(f,cv,dst);
    expandQuad(m,dst);fastFaces++;
    if(cpu)cpuPart(0);
    return 1;
}
#include "ring.h"
struct RingQuad {V a,b,c,d;unsigned color;};
static RingQuad *ringWrite;
static int smallSprite(const V&,const V&,const V&,const V&,float,unsigned,float);
static Point spriteView[4];
static unsigned char spriteClip;
static void face(int m,V a,V b,V c,V d,unsigned col=0xffffff,float us=1,float vs=1,float du=0,float dv=0){
#ifdef ROUTE_COMPILER
    if(compiling){recordFace(m,a,b,c,d,col,us,vs,du,dv);return;}
    if(bakingMirror){bakeReflection(m,a,b,c,d,col,us,vs,du,dv);return;}
#else
    int projectedSprite=m==6&&fixedView&&emission==1;
    if(projectedSprite&&smallSprite(a,b,c,d,us,col,du))return;
    if(ringWrite){
        ringWrite->a=a;ringWrite->b=b;ringWrite->c=c;ringWrite->d=d;
        ringWrite->color=col;ringWrite++;
    }
#ifdef COMPUTE_VISIBILITY
    SourceRange reflected(1,mirror?mirrorOrdinal:-1,m);
#endif
    if(mirrorMask||emptyMask){
        if(early&&mirrorOrdinal<256&&omitted(early->reflection,mirrorOrdinal)){mirrorOrdinal++;culled++;return;}
        int ordinal=mirrorOrdinal++;
        if(ordinal<256&&(((mirrorMask?mirrorMask[ordinal>>3]:0)|
                          (emptyMask?emptyMask[ordinal>>3]:0))&(1<<(ordinal&7)))){culled++;return;}
    }
#endif
    FaceClock timer(batchFace!=NULL);
    if(sunVault()&&mirror){
        // The compiler calls this same test before setting emptyMask.
        // A surviving indexed reflection has already passed the test.
#ifdef ROUTE_COMPILER
        {
#else
        if(!emptyMask||mirrorOrdinal>256){
#endif
            int outside=outsideWater(a);
            if(outside)outside&=outsideWater(b);
            if(outside)outside&=outsideWater(c);
            if(outside&&(outside&outsideWater(d))){culled++;return;}
        }
    }
    if(sunVault()&&(m==6||m==26)){
        du=.03125f+(m==26?.5f:0)+du*.4375f;dv=.03125f+dv*.4375f;
        us*=.4375f;vs*=.4375f;m=6;
    }
    if(extended&&(m==6||m==13||m==26)&&emission<1){
        col=dimRGB(col,emission);if(!col)return;
    }
    Point tmp[2][16],*q=tmp[0];int n=4,i;
    int reuse=sharing&&(m==24||m==1);
    unsigned char clipOr=31;
    if(batchFace){
        unsigned char clipAnd=31;
        clipOr=0;
        for(i=0;i<4;i++){
            const Cached *cv=cachedIndex<0>(batchFace->index[i]);
            q[i].p=cv->p;clipAnd=(unsigned char)(clipAnd&cv->clip);clipOr=(unsigned char)(clipOr|cv->clip);
        }
        if(clipAnd)return;
    }
#ifndef ROUTE_COMPILER
    else if(projectedSprite&&(fixedView)){
        for(i=0;i<4;i++)q[i].p=spriteView[i].p;
    }
#endif
    else if(reuse){
        sharedRing(m,a,b,c,d,q);
        if(m==24&&fixedView&&frontRing(col))return;
        if(m==1&&(fixedView)&&sideRing())return;
    }
    else{
        if(fixedView){
            if(mirror){a.y=-a.y;b.y=-b.y;c.y=-c.y;d.y=-d.y;}
            camera87(a,q[0].p);camera87(b,q[1].p);camera87(c,q[2].p);camera87(d,q[3].p);
        }else{
            q[0].p=camera(a);q[1].p=camera(b);q[2].p=camera(c);q[3].p=camera(d);
        }
    }
    if(cpu)cpuPart(2);
    if(q[0].p.z<.55f&&q[1].p.z<.55f&&q[2].p.z<.55f&&q[3].p.z<.55f)return;
    q[0].u=q[3].u=du;q[1].u=q[2].u=du+us;
    q[0].v=q[1].v=dv;q[2].v=q[3].v=dv+vs;
    // Clip large billboards as octagons. Interpolate UVs on the original
    // edges so the central highlight stays the same size.
    if(sunVault()&&m==6&&us<.4375f&&q[0].p.z>.55f&&(q[1].p.x-q[0].p.x)>q[0].p.z*.12f){
        for(i=0;i<8;i++){
            Point &left=q[i/2],&right=q[(i/2+1)%4],&o=tmp[1][i];
            float f=(i&1)?.74f:.26f;
            o.p=left.p+(right.p-left.p)*f;
            o.u=left.u+(right.u-left.u)*f;o.v=left.v+(right.v-left.v)*f;
        }
        q=tmp[1];n=8;clipOr=31;
        if(fixedView){
            // A convex combination stays inside the outer frustum.
            for(int j=0;j<4&&safeInterior(tmp[0][j].p);j++){}
            if(j==4)clipOr=0;
        }
    }
    // The lily-pad fan uses a repeated fourth vertex.
    if(extended&&city==4&&m==3&&a.x==d.x&&a.y==d.y&&a.z==d.z)n=3;
#ifndef ROUTE_COMPILER
    if(projectedSprite&&n==4)clipOr=spriteClip;
    else
#endif
    if(!batchFace&&n<=4){
        unsigned char clipAnd=31;
        clipOr=0;
        for(i=0;i<n;++i){
            unsigned char cp=reuse?BYTE(corners[i]->clipped):pointClip(q[i].p);
            clipAnd=(unsigned char)(clipAnd&cp);clipOr=(unsigned char)(clipOr|cp);
        }
        if(clipAnd)return;
    }
    int intact=1;
    if(clipOr){
        for(int s=0;s<5;++s){
            // Once clipped, recheck generated vertices for roundoff at corners.
            // A compiled mask includes every plane that clipped a generated
            // corner, in the same order as the complete five-plane walk.
            if(activePlanes?!(activePlanes&(1<<s)):(intact&&!(clipOr&(1<<s))))continue;
            float distances[16];int inside=0;
            for(i=0;i<n;++i){distances[i]=plane(q[i].p,s);if(distances[i]>=0)inside++;}
            if(!inside)return;if(inside==n)continue;
#ifdef ROUTE_COMPILER
            recordedPlanes|=1<<s;
#endif
            intact=0;
            Point *dst=q==tmp[0]?tmp[1]:tmp[0];int k=0;
            for(i=0;i<n;++i){
                int j=i?i-1:n-1;
                if((distances[i]>=0)!=(distances[j]>=0)){
                    float f=distances[j]/(distances[j]-distances[i]);
                    dst[k].p=q[j].p+(q[i].p-q[j].p)*f;
                    dst[k].u=q[j].u+(q[i].u-q[j].u)*f;dst[k].v=q[j].v+(q[i].v-q[j].v)*f;k++;
                }
                if(distances[i]>=0)dst[k++]=q[i];
            }
            n=k;q=dst;if(n<3)return;
        }
    }
    if(cpu)cpuPart(5);
    // Sun Vault already contains lighting. Other scenes share the same
    // submission loop and supply a separate lightmap for walls and floors.
    int lm=0;
    if(city&&!mirror&&lightCount&&(m==9||m==3))
        lm=15+((int)fabs(a.z*.1f)+int(a.x>0)*3)%9;
    if(count[m]+3*(n-2)>12288){overflow=1;return;}
    if(lm&&count[lm]+3*(n-2)>12288){overflow=1;return;}
    C3D_VTCF scratch[16];
    int direct=!buildingRoute&&sunVault()&&n==4&&!lm&&count[m]+6<=12288;
    // Project clipped fans straight into their final shared storage.
    int fan=!direct&&fixedView&&!lm&&!partialFan&&n>3&&fanUsed+n<=16384;
    C3D_VTCF *proj=direct?list[m]+count[m]:fan?fanStore+fanUsed:scratch;
    if(cpu){
        cpuPart(3);
        for(int h=0;h<n;h++)project(proj[h],q[h].p,1/q[h].p.z,q[h]);
        cpuPart(4);
    }
    float red=((col>>16)&255)*(mirror?.47f:1.0f),green=((col>>8)&255)*(mirror?.65f:1.0f),blue=(col&255)*(mirror?.81f:1.0f);
    int lit=!city&&m!=6&&m!=7&&m!=10&&m!=5&&m!=13&&m!=26&&m!=24&&m!=27;
    float cachedZ0=-1e30f,cachedZ1=-1e30f,cachedS0=0.0f,cachedS1=0.0f;
    float invUs=lm?1.0f/us:0.0f,invVs=lm?1.0f/vs:0.0f;
    for(i=0;i<n;++i){
        C3D_VTCF &v=proj[i];V p=q[i].p;float w=1.0f/p.z;
        int weld=reuse&&intact&&m==1&&fixedView;
        if(reuse&&intact){
            const Endpoint &e=*corners[i];
            v.x=e.x;v.y=e.y;v.z=e.z;v.w=e.w;v.s=q[i].u*e.w;v.t=q[i].v*e.w;
            // Side faces share one tint. Reuse only a matching unclipped
            // endpoint after the original x87 colour stores have rounded.
            if(weld&&e.shaded){
                v.r=e.red;v.g=e.green;v.b=e.blue;v.a=e.alpha;
                continue;
            }
        }else if(fixedView&&intact){
            insideProjection(v,p,w);
            v.s=q[i].u*v.w;v.t=q[i].v*v.w;
        }else if(!cpu)project(v,p,w,q[i]);
        float fade=.74f*clamp((p.z-12.0f)*(1.0f/55.0f));
        v.r=red;v.g=green;v.b=blue;
        if(lit){
            float shade;
            if(batchFace&&q==tmp[0]&&n==4&&intact){
                shade=transformed[batchFace->index[i]].shade;
            }else{
            float nearZ=eye.z+F.z*p.z+R.z*p.x+U.z*p.y;
            if(nearZ==cachedZ0)shade=cachedS0;
            else if(nearZ==cachedZ1)shade=cachedS1;
            else{
                float sunlit=clamp((nearZ-7.0f)*.18f);
                shade=.42f+.43f*sunlit+.13f*C(nearZ*1.35f+clockT*7.0f);
                cachedZ1=cachedZ0;cachedS1=cachedS0;
                cachedZ0=nearZ;cachedS0=shade;
            }
            }
            v.r*=shade;v.g*=shade*.96f;v.b*=.62f+shade*.38f;
        }
        if(city){
            fade=city==4?.8f*clamp((p.z-9.0f)*(1.0f/56.0f)):city==3?.96f*clamp((p.z-5.0f)*(1.0f/40.0f)):.87f*clamp((p.z-9.0f)*(1.0f/64.0f));
            if(extended){
                if(city==4)fade=.80f*clamp((p.z-11.0f)*(1.0f/75.0f));
                else if(city==3)fade=.96f*clamp((p.z-7.0f)*(1.0f/54.0f));
                else fade=.87f*clamp((p.z-11.0f)*(city==2?(1.0f/108.0f):(1.0f/84.0f)));
            }
            if(city==4&&m!=5&&m!=6&&m!=13&&m!=26){
                float z0=eye.z+F.z*p.z+R.z*p.x+U.z*p.y;
                float shade=.83f+.15f*C(z0*1.51f+p.x*.91f);
                v.r*=shade;v.g*=.26f+.74f*shade;v.b*=.85f;
            }
            if(mirror){v.r*=1.6f;v.g*=.99f;v.b*=.85f;}
        }
        v.a=m==5?(choice[REFLECT]?(city==4?126.f:city?144.f:126.0f):232.0f):m==13?(city?205.f:78.0f):255.0f*(1.0f-fade);
        if(weld){
            Endpoint &e=*corners[i];
            e.red=v.r;e.green=v.g;e.blue=v.b;e.alpha=v.a;e.shaded=1;
        }
    }
    if(cpu)cpuPart(5);
#ifdef ROUTE_COMPILER
    if(!mirror&&m!=6&&occluded(proj,n))return;
#endif
    if(direct){expandQuad(m,proj);return;}
    C3D_VTCF *fanBase=proj;
    if(fan)fanUsed+=n;
    for(i=2;i<n;++i){
        float area=(proj[i-1].x-proj[0].x)*(proj[i].y-proj[0].y)-(proj[i-1].y-proj[0].y)*(proj[i].x-proj[0].x);
        float epsilon=sunVault()?.45f*(width*height/307200.f):.45f;
        if(area>-epsilon&&area<epsilon)continue;
        if(fan){
            void **ptr=refs[m]+count[m];C3D_VTCF *base=fanBase;
            ptr[0]=base;ptr[1]=base+i-1;ptr[2]=base+i;count[m]+=3;
            continue;
        }
        contiguous(m,count[m],3);
        C3D_VTCF *v=list[m]+count[m];v[0]=proj[0];v[1]=proj[i-1];v[2]=proj[i];count[m]+=3;
        if(lm){
            contiguous(lm,count[lm],3);
            C3D_VTCF *out=list[lm]+count[lm];
            for(int h=0;h<3;++h){
                out[h]=v[h];
                out[h].s=(v[h].s-du*v[h].w)*invUs;
                out[h].t=(v[h].t-dv*v[h].w)*invVs;
                out[h].r=out[h].g=out[h].b=out[h].a=255.0f;
            }
            count[lm]+=3;
        }

    }
}
static void wall(int m,V a,V b,float h,unsigned tint=0xffffff,float u=1,float v=1){
    V up(0,h,0);face(m,a+up,b+up,b,a,tint,u,v);
}
static void slab(int m,float x,float y,float z,float w,float h,float d,unsigned tint=0xffffff){
    V a(x-w,y,z-d),b(x+w,y,z-d),c(x+w,y,z+d),e(x-w,y,z+d);
    if(eye.z<=z-d)wall(m,a,b,h,tint);
    if(eye.z>=z+d)wall(m,c,e,h,0xb5b2da);
    if(eye.x>=x+w)wall(m,b,c,h,0xffc989);
    if(eye.x<=x-w)wall(m,e,a,h,0x989acc);
    V up(0,h,0);
    if(eye.y>y+h&&!mirror)face(m,a+up,b+up,c+up,e+up,tint);
    if(eye.y<y||mirror)face(m,e,c,b,a,0x9583ab);
}
// Fuse coincident additive sprites before clipping and rasterization.
struct Halo{V p;float w,h;unsigned col;};
static Halo halos[1024];
static int haloCount,firstParticle,mergeOrdinal;
static BYTE *mergeTrace;
// Keep the original operation order for camera rounding, atlas UVs and fog.
// Fall back to the polygon path for clipped or borderline sprites.
// VC6 otherwise adds the unrounded atlas offsets in x87 registers.
static float atlasEnd(float lo,float span){
    float result;
    __asm {
        fld lo
        fadd span
        fstp result
    }
    return result;
}
static int smallSprite(const V &a0,const V &a1,const V &a2,const V &a3,float uv,unsigned col,float offset){
    Point *q=spriteView;
    {
        camera87(a0,q[0].p);camera87(a1,q[1].p);
        camera87(a2,q[2].p);camera87(a3,q[3].p);
    }
    unsigned char c0=pointClip(q[0].p),c1=pointClip(q[1].p);
    unsigned char c2=pointClip(q[2].p),c3=pointClip(q[3].p);
    if(c0&c1&c2&c3)return 1;
    spriteClip=BYTE(c0|c1|c2|c3);
    if(spriteClip)return 0;
    int octagon=q[1].p.x-q[0].p.x>q[0].p.z*.12f;
    if(octagon&&(uv>=1||partialFan||fanUsed+8>16384||
        !safeInterior(q[0].p)||!safeInterior(q[1].p)||!safeInterior(q[2].p)||!safeInterior(q[3].p)))return 0;
    int i;
    if(count[6]+(octagon?18:6)>12288){overflow=1;return 1;}
    float lo=.03125f+offset*.4375f,scale=uv*.4375f;
    q[0].u=q[3].u=q[0].v=q[1].v=lo;
    q[1].u=q[2].u=q[2].v=q[3].v=atlasEnd(lo,scale);
    // Large unclipped glow. Keep the same eight edge interpolations
    // and fan origin, without re-entering the general material loop.
    Point cut[8];
    if(octagon){
        for(i=0;i<8;i++){
            const Point &a=q[i/2],&b=q[(i/2+1)&3];
            float t=(i&1)?.74f:.26f;
            cut[i].p=a.p+(b.p-a.p)*t;
            cut[i].u=a.u+(b.u-a.u)*t;
            cut[i].v=a.v+(b.v-a.v)*t;
        }
        q=cut;
    }
    int cornersUsed=octagon?8:4;
    C3D_VTCF *out=octagon?fanStore+fanUsed:list[6]+count[6];
    const float red=float((col>>16)&255),green=float((col>>8)&255),blue=float(col&255);
    for(i=0;i<cornersUsed;i++){
        C3D_VTCF &v=out[i];V a=q[i].p;
        {
            insideProjection(v,a,1.f/a.z);
            v.s=q[i].u*v.w;v.t=q[i].v*v.w;
        }
        v.r=red;v.g=green;v.b=blue;
        v.a=.74f*clamp((a.z-12.f)*(1.f/55.f));
    }
    // Match face()'s float store before x87 alpha conversion.
    for(i=0;i<cornersUsed;i++)out[i].a=255.f*(1.f-out[i].a);
    if(octagon){
        for(i=2;i<8;i++){
            float area=(out[i-1].x-out[0].x)*(out[i].y-out[0].y)-(out[i-1].y-out[0].y)*(out[i].x-out[0].x);
            if(area>-.45f&&area<.45f)continue;
            void **r=refs[6]+count[6];
            r[0]=out;r[1]=out+i-1;r[2]=out+i;count[6]+=3;
        }
        fanUsed+=8;
        return 1;
    }
    expandQuad(6,out);
    return 1;
}
static void sprite(V p,float w,float h,unsigned col){
    if(!rich||mirror)return;
    // Match the reference x87 evaluation. Height stays at 53 bits
    // until projection onto U. Width and both axes round to floats.
    double vertical=h;
    float uv=1;
    if(sunVault()){
        float z=camera(p).z;
        if(z<.55f||w<z*.0015f)return;
        float scale=.44f*z/(w>h?w:h);
        if(scale<1){w*=scale;vertical*=scale;}
        // A small hot core is sufficient for distant lamps.
        uv=.43f+.23f*reach(z,16,24);w*=uv;vertical*=uv;
        // Tiny distant motes use a constant hot texel and vertex colour.
        if(z>20&&w<z*.004f){uv=0;col=dimRGB(col,.48f);}
    }
    volatile float rx=R.x*w,ry=R.y*w,rz=R.z*w;
    volatile float ux=float(U.x*vertical),uy=float(U.y*vertical),uz=float(U.z*vertical);
    volatile float lx=p.x-rx,ly=p.y-ry,lz=p.z-rz;
    volatile float hx=p.x+rx,hy=p.y+ry,hz=p.z+rz;
    V a(lx+ux,ly+uy,lz+uz),b(hx+ux,hy+uy,hz+uz);
    V c(float(double(p.x)+rx-ux),hy-uy,hz-uz),d(float(double(p.x)-rx-ux),ly-uy,lz-uz);
    face(6,a,b,c,d,col,uv,uv,(1-uv)*.5f,(1-uv)*.5f);
}
static void glow(V p,float w,float h,unsigned col){
#ifdef ROUTE_COMPILER
    if(compiling){recordFace(50,p,V(w,h,0),V(),V(),col,1,1,0,0);return;}
#endif
    if(!sunVault()){sprite(p,w,h,col);return;}
    if(!rich||mirror)return;
    // On the qualified route each nibble is zero for an append, or
    // a backward distance to the original halo. Colour stays dynamic.
    int seq=mergeOrdinal++,back=-1;
#ifndef COMPUTE_VISIBILITY
    if(mergeTrace&&seq<TRACE_LIMIT){
        back=(mergeTrace[seq>>1]>>((seq&1)*4))&15;
        if(back>12||back>haloCount)back=-1;
    }
#endif
    // A merge requires |dz| <= .2*w. Leave slack for rounding.
    float gap=.25f*w;
    for(int j=back>=0?haloCount-back:haloCount-1;back&&j>=0&&j>=haloCount-12;j--){
        Halo &b=halos[j];
        if(back<0){
        if(magnitude(b.p.z-p.z)>magnitude(gap))continue;
        if(fabs(b.w-w)>.28f*w||fabs(b.h-h)>.28f*h)continue;
        V delta=p-b.p;
        if(delta.x*delta.x+delta.y*delta.y+delta.z*delta.z>.04f*w*w)continue;
        }
#ifdef COMPUTE_VISIBILITY
        if(mergeTrace&&seq<TRACE_LIMIT)mergeTrace[seq>>1]|=BYTE((haloCount-j)<<((seq&1)*4));
#endif
        b.col=(sat((b.col>>16)+(col>>16),255)<<16)|
              (sat(((b.col>>8)&255)+((col>>8)&255),255)<<8)|sat((b.col&255)+(col&255),255);
        return;
    }
    if(haloCount>=1024){overflow=1;return;}
    Halo &b=halos[haloCount++];b.p=p;b.w=w;b.h=h;b.col=col;
}
static void pillar(float x,float z,float h){
    slab(3,x,0,z,.94f,.66f,.94f);
    slab(1,x,.66f,z,.77f,.48f,.77f);
    slab(2,x,1.14f,z,.61f,h-2,.61f);
    slab(1,x,h-.86f,z,.82f,.86f,.82f);
    if(!mirror){
        if(choice[GEOM]>=2)slab(1,x,2,z,.65f,.18f,.65f);
        if(choice[GEOM]>=2)slab(1,x,h-1.6f,z,.65f,.15f,.65f);
        float sx=x<0?1.0f:-1.0f;
        V a(x+sx*.76f,3.35f,z);
        slab(7,a.x,a.y-.52f,z,.17f,1.04f,.23f);
        glow(a+V(.28f*sx,0,0),1.7f,2.3f,0xff9d37);
    }
}
static V arc(float r,float t,float z){return V(r*C(t),5.8f+r*S(t),z);}
static void arch(float z){
    static const int steps[]={5,9,14,28};
    static const float radii[]={5.9f,4.52f,4.75f,4.5f};
    static int initArch;
    static float archX[4][4][29],archY[4][4][29];
    if(!initArch){
        V (*arcFn)(float,float,float)=arc;
        int g,ri,k;
        for(g=0;g<4;++g){
            int n=steps[g];
            for(k=0;k<=n;++k){
                float t=k*pi/n;
                for(ri=0;ri<4;++ri){
                    V p=arcFn(radii[ri],t,0.0f);
                    archX[g][ri][k]=p.x;archY[g][ri][k]=p.y;
                }
            }
        }
        initArch=1;
    }
    int gi=choice[GEOM];
    if(fabs(z-eye.z)>19&&gi>1)gi=1;
    int slices=steps[gi];
    float z0=z-.44f,z1=z+.44f,z2=z-.47f;
    for(int i=0;i<slices;++i){
        face(3,V(archX[gi][0][i],archY[gi][0][i],z0),V(archX[gi][0][i+1],archY[gi][0][i+1],z0),
               V(archX[gi][1][i+1],archY[gi][1][i+1],z0),V(archX[gi][1][i],archY[gi][1][i],z0));
        face(4,V(archX[gi][1][i],archY[gi][1][i],z0),V(archX[gi][1][i+1],archY[gi][1][i+1],z0),
               V(archX[gi][1][i+1],archY[gi][1][i+1],z1),V(archX[gi][1][i],archY[gi][1][i],z1));
        face(1,V(archX[gi][2][i],archY[gi][2][i],z2),V(archX[gi][2][i+1],archY[gi][2][i+1],z2),
               V(archX[gi][3][i+1],archY[gi][3][i+1],z2),V(archX[gi][3][i],archY[gi][3][i],z2));
    }
}
#ifndef ROUTE_COMPILER
static int spireReady;
static float hexC[7],hexS[7],quadC[5],quadS[5];
static void buildSpire(){
    int k;
    for(k=0;k<=6;++k){hexC[k]=C(pi*k/3);hexS[k]=S(pi*k/3);}
    for(k=0;k<=4;++k){quadC[k]=C(pi*k/2);quadS[k]=S(pi*k/2);}
    spireReady=1;
}
#endif
static void tower(float x,float z,float h,float w){
    if(!inView(V(x,h*.5f+4,z),h*.5f+8))return;
    slab(9,x,0,z,w,h,w,0xdca8ca);slab(1,x,h,z,w*1.15f,.65f,w*1.15f);
    slab(7,x,h+.65f,z,w*.75f,1.8f,w*.75f);
    int sides=(camera(V(x,h,z)).z>33)?4:6;
#ifdef ROUTE_COMPILER
    for(int i=0;i<sides;++i){
        float a=sides==6?pi*i/3:pi*i/2,b=sides==6?pi*(i+1)/3:pi*(i+1)/2;
        V p(x,h+2.45f,z),top=p+V(0,w*3,0);
        face(1,top,top,p+V(w*C(a),0,w*S(a)),p+V(w*C(b),0,w*S(b)),i%2?0xffd086:0xbe789a);
    }
#else
    if(!spireReady)buildSpire();
    const float *tc=sides==6?hexC:quadC,*ts=sides==6?hexS:quadS;
    V p(x,h+2.45f,z),top=p+V(0,w*3,0);
    for(int i=0;i<sides;++i){
        face(1,top,top,p+V(w*tc[i],0,w*ts[i]),p+V(w*tc[i+1],0,w*ts[i+1]),i%2?0xffd086:0xbe789a);
    }
#endif
}
static void starburst(V p,float size,unsigned col){
    if(mirror)return;
    V x=R*size,y=U*size;
    face(26,p-x+y,p+x+y,p+x-y,p-x-y,col);
}
// Cache the rounded world-space arguments before mirror rejection. The two
// passes have separate transforms and may select different ring resolutions.
// The fixed high-geometry preset has at most 32 segments per ring.
// Keep generating highlights even when both supporting faces are hidden.
static inline void ringPanel(int index,int m,const RingQuad &panel){
#ifdef COMPUTE_VISIBILITY
    SourceRange source(3,index,m);
#endif
    if(early&&omitted(route.visibility.ring[extended][frameIndex],index)){culled++;return;}
    face(m,panel.a,panel.b,panel.c,panel.d,panel.color);
}
struct RingCache {
    RingQuad faces[2*96];
    float spec[96];
    int segments;
};
static RingCache ringCache[3];
static void engine(){
#ifdef ROUTE_COMPILER
    if(compiling){recordFace(52,V(),V(),V(),V(),0,1,1,0,0);return;}
#endif
    static int initRing;
    static float ringC[4][97],ringS[4][97],ringC3[4][97],ringS3[4][97];
    const int segments[]={8,16,32,96};
    if(!initRing){
        int g,k;
        for(g=0;g<4;++g){
            int n=segments[g];
            for(k=0;k<=n;++k){
                float a=pi*k*2/n;
                ringC[g][k]=C(a);ringS[g][k]=S(a);
                ringC3[g][k]=C(3.0f*a);ringS3[g][k]=S(3.0f*a);
            }
        }
        initRing=1;
    }
    V o(0,5.1f+.36f*S(clockT*12),32);
    slab(2,0,0,32,2.6f,1.2f,2.6f);slab(1,0,1.2f,32,2.8f,.45f,2.8f);
    if(!mirror)face(27,V(-2.8f,1.66f,29.2f),V(2.8f,1.66f,29.2f),V(2.8f,1.66f,34.8f),V(-2.8f,1.66f,34.8f));
    float distO=camera(o).z;
    sharing=fixedView&&!mirror;
    if(sharing){
        bank=0;
        for(int side=0;side<2;side++)for(int k=0;k<3;k++)rim[side][k].valid=0;
    }
    for(int l=0;l<3;++l){
        int gi=choice[GEOM];
        if(distO>13.0f&&gi>1)gi=1;
        if(distO>28.0f&&gi>0)gi=0;
        int rings=segments[gi];
        RingCache &cache=ringCache[l];
        if(fixedView&&!mirror&&cache.segments==rings){
            for(int j=0;j<rings;j++){
                const RingQuad &front=cache.faces[2*j],&side=cache.faces[2*j+1];
                float spec=cache.spec[j];
                ringPanel(l*64+2*j,24,front);
                if(j%(rings/4)==0&&spec>.6f)starburst(front.a+U*.025f,(spec-.6f)*3.6f,0xffecb4);
                ringPanel(l*64+2*j+1,1,side);
                if(j%(rings/8)==0)glow(front.a,.36f+.32f*spec,.36f+.32f*spec,0xffc13c);
            }
            continue;
        }
        if(fixedView&&mirror){cache.segments=rings;ringWrite=cache.faces;}
        float t=clockT*(l+1)*3.6f+l*1.9f,tilt=.6f+l*.38f;
        V ex(C(t),0,S(t)),ey(-S(t)*C(tilt),S(tilt),C(t)*C(tilt));
        V thick(-S(t)*S(tilt)*.14f,-C(tilt)*.14f,C(t)*S(tilt)*.14f);
        float r=2.35f+l*.68f,rin=r-.22f;
        float spPhase=clockT*15.0f+l*1.6f+angle,cPh=C(spPhase),sPh=S(spPhase);
        const float *rc=ringC[gi],*rs=ringS[gi],*rc3=ringC3[gi],*rs3=ringS3[gi];
        for(int i=0;i<rings;++i){
            float ca=rc[i],sa=rs[i],cb=rc[i+1],sb=rs[i+1];
            V p=o+ex*(r*ca)+ey*(r*sa),q=o+ex*(r*cb)+ey*(r*sb);
            float spec=.5f+.5f*(rc3[i]*cPh-rs3[i]*sPh);
            unsigned gold=(unsigned)(118+137*spec);
            face(24,p,q,o+ex*(rin*cb)+ey*(rin*sb),o+ex*(rin*ca)+ey*(rin*sa),gold*65793u);
            if(ringWrite)cache.spec[i]=spec;
            if(i%(rings/4)==0&&spec>.6f)starburst(p+U*.025f,(spec-.6f)*3.6f,0xffecb4);
            face(1,p,q,q+thick,p+thick,0xffbd6c);
            if(i%(rings/8)==0)glow(p,.36f+.32f*spec,.36f+.32f*spec,0xffc13c);
        }
        ringWrite=NULL;
    }
    sharing=0;
    float a0=clockT*8.0f,ca8=C(a0),sa8=S(a0);
    for(int j=0;j<8;++j){
        float b=(j+1)*pi*.25f+a0,cb8=C(b),sb8=S(b);
        V p=o+V(ca8*1.4f,0,sa8*1.4f),q=o+V(cb8*1.4f,0,sb8*1.4f);
        for(int k=-1;k<=1;k+=2){
            V apex=o+V(0,k*2.68f,0);
            face(10,apex,apex,p,q,j%2?0x7affff:0x4778ee);
            if(!j){glow(apex,1.04f,1.04f,0x38ffff);starburst(apex,1.64f,0xc5ffff);}
        }
        glow(p,1.1f,1.1f,0x36faff);
        ca8=cb8;sa8=sb8;
    }
    if(rich&&!mirror&&choice[PARTICLES]){
        for(int k=0;k<3;++k)for(int a=0;a<14;++a){
            float u=clockT*19+k*2*pi/3-a*.063f;
            float f=1-a*(1.0f/15.0f),cu=C(u),su=S(u);
            V pt=o+V(cu*3.23f,3.5f*su*cu,su*3.23f);
            glow(pt,.58f*f,.58f*f,0xffb04f);
            if(!a){glow(pt,1.35f,1.35f,0xffb15a);starburst(pt,1.18f,0xffdd85);}
        }
    }
    glow(o+V(0,0,-1.6f),4,4,0x10737f);
}
static void silk(float x,float z,float w,float h){
#ifdef ROUTE_COMPILER
    if(compiling){recordFace(51,V(x,z,w),V(h,0,0),V(),V(),0,1,1,0,0);return;}
#endif
    V a(x,3+h,z),b(x+.18f*S(z+clockT*17),3,z);
    const int folds[]={1,3,5,14};int nf=folds[choice[GEOM]];float step=1.f/nf;
    for(int i=0;i<nf;i++){
        float f=(i+1)*step;
        float phase=z+f*6-clockT*18;
        float sp=S(phase),cp=C(phase);
        V c(x,3+h,z+w*f),d(x+.24f*sp,3+.085f*cp,z+w*f);
        unsigned shade=(unsigned)(222+31*cp);
        face(8,a,c,d,b,shade*65793u,step,1,i*step,0);
        a=c;b=d;
    }
}
static void waterTile(float z){
#ifdef ROUTE_COMPILER
    if(compiling){recordFace(53,V(z,0,0),V(),V(),V(),0,1,1,0,0);return;}
#endif
    float shift=.012f*S(clockT*34+z);
    face(5,V(-3.2f,0,z),V(3.2f,0,z),V(3.2f,0,z+4),V(-3.2f,0,z+4),0xc4faff,1,1,shift,clockT*.19f);
}
static void motesFX(){
    firstParticle=haloCount;
    enum { MAX_MOTES = 448 };
    static int initMotes;
    static float s1[MAX_MOTES],c1[MAX_MOTES],s2[MAX_MOTES],c2[MAX_MOTES];
    int i;
    if(!initMotes){
        for(i=0;i<MAX_MOTES;++i){
            s1[i]=S(i*1.44f);c1[i]=C(i*1.44f);
            s2[i]=S(i*1.115f);c2[i]=C(i*1.115f);
        }
        initMotes=1;
    }
    int motes=112*atoi(value(PARTICLES))/100;
#ifndef ROUTE_COMPILER
    const BYTE *mask=sunVault()&&frameIndex>=0&&width==640&&height==480&&
        diagnostic!=LIVE&&diagnostic!=NO_PVS&&diagnostic!=NO_Z?
        route.moteSkip[extended][frameIndex]:NULL;
    int firstMote=haloCount;
#endif
    if(rich&&motes>0){
        float ct=C(clockT),st=S(clockT),c7=C(clockT*7.0f),s7=S(clockT*7.0f);
        for(i=0;i<motes;++i){
#ifndef ROUTE_COMPILER
            // Once the last twelve halos are all motes, none can fuse.
            // Their integer z values repeat only after 53 positions and
            // their merge radius is below 0.04 world units.
            int separate=mask&&haloCount-firstMote>=12;
            if(separate&&(mask[i>>3]&(1<<(i&7))))continue;
#ifndef COMPUTE_VISIBILITY
            // Nothing can merge into these tail motes. Account for the
            // ordinal without computing animation for an invisible sprite.
            if(separate&&mergeTrace&&haloCount<early->halos&&omitted(early->sprite,haloCount)){
                haloCount++;continue;
            }
#endif
#endif
            float si1=i<MAX_MOTES?s1[i]:S(i*1.44f),ci1=i<MAX_MOTES?c1[i]:C(i*1.44f);
            float si2=i<MAX_MOTES?s2[i]:S(i*1.115f),ci2=i<MAX_MOTES?c2[i]:C(i*1.115f);
            float sx=si1*ct+ci1*st;
            float ch=ci2*c7-si2*s7,sh=si2*c7+ci2*s7;
            V p(7.0f*sx,3.7f+3.5f*ch,-6.0f+(float)((i*137)%53));
            float size=.05f+.11f*(.5f+sh*ch);
#ifdef ROUTE_COMPILER
            bakeMote(i,p,size);
#else
            if(separate){
                if(haloCount>=1024){overflow=1;return;}
                Halo &b=halos[haloCount++];b.p=p;b.w=size;b.h=size*1.6f;b.col=0xffcd6a;
            }else glow(p,size,size*1.6f,0xffcd6a);
#endif
        }
    }
}
static void cachedWorld(){
    ++stamp;flickerC=C(clockT*7);flickerS=S(clockT*7);
    int reject=diagnostic==NO_PVS?0:32768;
    if(reject&&width==640&&height==480&&diagnostic!=NO_Z)reject|=16384;
    int *index=route.start[extended];
    if(reject==0xc000){
        int *shorter=compactStart[extended];
#ifndef COMPUTE_VISIBILITY
        if(early)shorter=visibleStart[extended];
#endif
        culled+=(index[frameIndex+1]-index[frameIndex])-(shorter[frameIndex+1]-shorter[frameIndex]);
        index=shorter;reject=0;
    }
    const BYTE *planes=route.planes[extended][frameIndex];
    const BYTE *partial=route.partial[extended][frameIndex];
    int compact=index!=route.start[extended];
    int tagged=index==visibleStart[extended];
    int limit=index[frameIndex+1];
    for(int i=index[frameIndex];i<limit;i++){
        int code=route.step[i];
        if(tagged){
            if(code&32768){planes+=code&255;partial+=(code>>8)&127;culled++;continue;}
            if(code&16384){
                if(cpu){cpu->faces++;cpuPart(CPU_CACHE);}
                interiorQuad(code&FACE_ID);
                if(cpu)cpuPart(0);
                continue;
            }
        }
        if(code&reject){culled++;continue;}
        const Surface &f=route.face[code&FACE_ID];
        const V &a=route.point[f.index[0]].world,&b=route.point[f.index[1]].world;
#ifdef COMPUTE_VISIBILITY
        SourceRange command(0,i-index[frameIndex],f.material);
#endif
        if(!tagged&&early&&(code&32768)){
            if(!(code&INSIDE))planes++;
            if(code&8192)partial++;
            culled++;continue;
        }
        if(fixedView&&(code&INSIDE)&&!(code&8192)&&f.material<=9){
            if(cpu){cpu->faces++;cpuPart(CPU_CACHE);}
            interiorQuad(code&FACE_ID);
            if(cpu)cpuPart(0);
            continue;
        }
        switch(f.material){
            case 50:glow(a,b.x,b.y,f.tint);break;
            case 51:silk(a.x,a.y,a.z,b.x);break;
            case 52:engine();break;
            case 53:waterTile(a.x);break;
            default:{
                int mask=0,m=f.material,start=0;
                if((code&8192)&&reject==0&&compact){
                    mask=*partial++;
                    start=count[m];
                }
                partialFan=mask;
                // Interior commands never need plane tests. Send boundary
                // faces directly to the clipper to avoid a second cache walk.
                if(compact?(!(code&INSIDE)||!emitCachedFace<1>(f)):!emitCachedFace<0>(f)){
                    if(compact){activePlanes=*planes++;fallbackFaces++;}
                    batchFace=&f;
                    face(f.material,a,b,route.point[f.index[2]].world,route.point[f.index[3]].world,
                         f.tint,f.us,f.vs,f.du,f.dv);
                    batchFace=NULL;activePlanes=0;
                }
                partialFan=0;
                if(mask&&count[m]-start==3*(mask>>4)){
                    int dst=start;
                    for(int src=start;src<count[m];src+=3,mask>>=1){
                        if(mask&1)continue;
                        if(dst!=src)memcpy(list[m]+dst,list[m]+src,3*sizeof(C3D_VTCF));
                        dst+=3;
                    }
                    count[m]=dst;
                }
            }
        }
    }
    motesFX();
}
static void world(){
    int i,j;
    for(i=0;i<=5;++i){
        float z=-12+i*5.0f;
        if(extended?!inView(V(0,5.8f,z+2.5f),10):(z-eye.z)*F.z-eye.x*F.x+13+6*F.y<0)continue;
        for(j=-1;j<=1;j+=2){
            pillar(j*5.2f,z,5.8f);
            if(i<5){
                float x=j*5.94f;
                if(i%2==0)wall(7,V(x,.1f,z),V(x,.1f,z+5),5.7f,0xffd8b6);
                wall(2,V(x,5.8f,z),V(x,5.8f,z+5),5.8f);
                if(!mirror){
                    float xx=j*4.43f;
                    silk(xx,z+1.3f,2.4f,5.1f);
                }
            }
        }
        if(!mirror||i==5)arch(z);
        if(i<5)face(4,V(-6,11,z),V(6,11,z),V(6,11,z+5),V(-6,11,z+5),0xc7bcff,2,1);
    }
    for(i=0;i<11;++i){
        float z=15+i*4.0f;
        for(j=-1;j<=1;j+=2){
            if(i%2==0&&(extended?inView(V(j*11.f,4,z+3),8):(z-eye.z)*F.z+(j*11-eye.x)*F.x+12>0)){
                pillar(j*11.0f,z,7.8f);
                if(i<10)slab(1,j*11.0f,7.8f,z+4,.95f,.9f,4);
                if(!mirror)silk(j*10.2f,z+1,2,5);
            }
            if(!mirror&&(extended||(z-eye.z)*F.z+(j*18-eye.x)*F.x+16>0))tower(j*(15.0f+(i*7)%8),z+2,7.0f+(i*13)%11,1.5f+(i%3)*.44f);
        }
    }
    if(!mirror&&choice[GEOM])for(i=-7;i<=7;++i)tower(i*4.4f,57.0f+(i*i)%7,5.0f+(i*i*13)%14,1.6f);
    if(!mirror){
        for(i=-4;i<=4;++i)if(i<-1||i>1)tower(i*4.9f,9.0f,10.0f+(i*i)%7,2.2f);
        for(i=-5;i<=5;++i)if(i<-1||i>1)slab(9,i*4.8f,0,12,2.4f,7,1);
    }
    // Stone terraces below the towers. Keep the canal open down the centre.
    if(!mirror){
        for(i=0;i<7;++i){
            float z=5+i*8.0f;
            for(j=-1;j<=1;j+=2){
                float x=j*11.72f;
                wall(2,V(x,.05f,z),V(x,.05f,z+8),1.7f,0x808ac7,6,1);
                wall(1,V(x,1.75f,z),V(x,1.75f,z+8),.25f,0xffbf94,4,1);
                face(4,V(x,1.98f,z),V(j*31.0f,1.98f,z),V(j*31.0f,1.98f,z+8),V(x,1.98f,z+8),0x9c7c9c,5,2);
            }
        }
        for(j=-1;j<=1;j+=2){
            wall(9,V(j*31.0f,0,3),V(j*31.0f,0,61),7.5f,0xc594b3,8,1);
            wall(1,V(j*31.0f,7.5f,3),V(j*31.0f,7.5f,61),.72f,0xffbf94,12,1);
        }
        wall(9,V(-32,0,58),V(32,0,58),6,0xbc90af,12,1);
        wall(1,V(-32,6,58),V(32,6,58),.6f,0xffd5a5,16,1);
    }
    engine();
    if(mirror)return;
    for(i=0;i<18;++i){
        float z=-14+i*4.0f;
        if(extended?!inView(V(0,1,z+2),13):(z-eye.z)*F.z-eye.x*F.x+15<0)continue;
        for(j=-1;j<=1;j+=2){
            float a=3.2f*j,b=11.8f*j;
            face(3,V(a,.11f,z),V(b,.11f,z),V(b,.11f,z+4),V(a,.11f,z+4),0xd6b7b6,2,1);
            face(1,V(a,.14f,z),V(a+.44f*j,.14f,z),V(a+.44f*j,.14f,z+4),V(a,.14f,z+4),0xffffff,1,3);
            if(i<9){
                slab(2,a,.18f,z,.37f,.81f,.37f);
                slab(1,a,1,z,.41f,.19f,.41f);
                slab(7,a,1.2f,z,.26f,.45f,.26f);
                glow(V(a,1.56f,z-.3f),1.25f,1.35f,0xff9827);
            }
        }
        waterTile(z);
    }
#ifndef ROUTE_COMPILER
    motesFX();
#endif
}

static float curve(float a,float b,float c,float d,float f){
    return b+.5f*f*((c-a)+f*((2*a-5*b+4*c-d)+f*(3*(b-c)+d-a)));
}
static void travel(){
    static const float key[][6]={
      {0,2,-10,0,.08f,0},{0,2,-10,0,.08f,0},
      {-1.5f,1.45f,-5,.19f,.17f,-.04f},{1.5f,2.55f,.2f,-.18f,.34f,.07f},
      {1,3.85f,6,-.14f,.13f,.03f},{-.9f,2.2f,11,.1f,.03f,-.06f},
      {-1.65f,1.3f,16,.16f,.18f,-.03f},{1.9f,2.1f,20,-.21f,.26f,.065f},
      {4.8f,4.3f,24.5f,-.56f,.1f,.08f},{6.4f,6.4f,29.3f,-1.16f,-.22f,.04f},
      {5.8f,8.1f,34.5f,-1.975f,-.44f,-.03f},{0,10,40,-3.14f,-.54f,-.06f},
      {-8.4f,7,37,-4.18f,-.18f,.04f},{-9.0f,3,28,-5.14f,.22f,.06f},
      {-4.2f,3.7f,21,-5.92f,.12f,-.04f},{0,6.5f,16,-6.283f,-.09f,0},
      {0,6.5f,16,-6.283f,-.09f,0}};
    float k=clockT*14;int i=(int)k;if(i>13)i=13;
    float v[6];for(int j=0;j<6;++j)v[j]=curve(key[i][j],key[i+1][j],key[i+2][j],key[i+3][j],k-i);
    eye=V(v[0],v[1],v[2]);angle=v[3];
    float cp=C(v[4]),sp=S(v[4]),sn=S(angle),cs=C(angle);
    F=V(sn*cp,sp,cs*cp);
    V right(cs,0,-sn),up(-sp*sn,cp,-sp*cs);
    R=right*C(v[5])+up*S(v[5]);U=up*C(v[5])-right*S(v[5]);
}
#include "city.h"
#include "flights.h"
#include "jungle.h"
// Hardware scissoring preserves the original setup, vertex order and
// interpolants. Restrict it to masks certified for this exact view.
static int scissored[30],missedWindows,depthBypass,waterBypass,repeated,readOnlyWater;
static __inline int matchesWindow(const Window &w,int m){
    return w.material==m||(m==6&&w.material==30)||(m==5&&w.material==31);
}
static const Window *viewWindows(){
    if(!early||!(dev.info.u32CIFCaps1&C3D_CAPS1_SCISSOR))return NULL;
    return route.visibility.windows[frameIndex];
}
static int setWindow(const Window *w){
    C3D_RECT r;
    if(w){
        r.left=w->left;r.top=w->top;r.bottom=w->bottom;r.right=w->right;
    }else{
        r.left=r.top=0;r.bottom=height;r.right=width;
    }
    if(!state(C3D_ERS_SURF_SCISSOR,&r))return 0;
    if(w)scissored[w->material]++;
    return 1;
}
static int page(int m,float x,float y,float w,float h,float s,float t,float u,float v,unsigned rgb){
    if(sunVault()&&m==6){s=.03125f;t=.03125f;u=v=.4375f;}
    quad(vertices,x,y,x+w,y+h,64000,rgb,255,1,1);
    for(int j=0;j<6;++j){
        C3D_VTCF &p=vertices[j];float xx=p.x,yy=p.y;
        p.x=640*clamp(xx/640);p.y=480*clamp(yy/480);
        p.s=s+u*((p.x-x)/w);p.t=t+v*((p.y-y)/h);p.x*=width/640.f;p.y*=height/480.f;
        vertexPointers[j]=&p;
    }
    trackMaterial(m==11?6:0,m,m);
    int hidden=m==27&&early?early->sun:0;
    if(hidden==3)return 1;
    int n=hidden?3:6;
    const Window *ws=m==27?viewWindows():NULL;
    const Window *clip=ws&&ws[SUN_WINDOW].length?ws+SUN_WINDOW:NULL;
    if(clip&&!setWindow(clip))return 0;
    tris+=n/3;
    int ok=state(C3D_ERS_TMAP_SELECT,&pool[bankIndex(m)].handle)&&submit(hidden==1?3:0,n);
    return (!clip||setWindow(NULL))&&ok;
}
static void reflectedWorld(){
        engine();
        // One reflected silhouette per nearby pier, no mirrored trim or lamps.
        for(int k=0;k<6;k++)for(int side=-1;side<=1;side+=2){
            V foot(5.2f*side,0,-12.f+k*5);
            if(!inView(foot+V(0,3,0),4))continue;
            V half(.7f,0,.7f*side);
            wall(2,foot-half,foot+half,5.8f,0xa69dba);
        }
}

#include "visibility.h"
// A split uses its redundant second count for a move, otherwise the
// unused second rectangle stores the move. Guard the crossed gap too.
static int placeWindow(int m,const Window &w,int submitted){
    const Window &gap=(&w)[MAX_WINDOWS];
    int first=w.first,n=w.length;
    int move=gap.length?(gap.n%3==1?gap.n:0):gap.first;
    if(!move||n>96)return first;
    int dest=move-1;
    if(dest<submitted||dest+n>w.n||dest%3||dest==first)return first;
    int crossed=abs(dest-first),start=dest<first?dest:first+n;
    if(crossed+n>192||positionKey(m,start,crossed)!=gap.signature)return first;
    void *tmp[96];
    void **p=refs[m];
    memcpy(tmp,p+first,n*sizeof(void*));
    memmove(p+(dest<first?dest+n:first),p+start,crossed*sizeof(void*));
    memcpy(p+dest,tmp,n*sizeof(void*));
    return dest;
}

static int prepare(const Test *test,float time){
    culled=fastFaces=fallbackFaces=0;
    emission=1;clockT=time;rich=test->effects;
    switch(city){
        case 1:cityTravel();break;
        case 2:flyCamera();break;
        case 3:diveCamera();break;
        case 4:jungleTravel();break;
        default:travel();break;
    }
    tris=overflow=mirror=0;
    fanUsed=hiddenTriangles=retainedRuns=0;
    firstParticle=-1;
    int inspect=recording&&diagnostic==MATERIALS;
    fixedView=sunVault()&&width==640&&height==480&&frameIndex>=0&&diagnostic!=LIVE&&diagnostic!=NO_Z&&diagnostic!=NO_PVS;
    early=fixedView&&lateSky()&&choice[REFLECT]==1&&choice[PARTICLES]==4&&rich?
        route.visibility.early[extended]+frameIndex:NULL;
    mergeOrdinal=0;
    mergeTrace=early&&choice[GEOM]==2?route.visibility.merges[extended][frameIndex]:NULL;
    for(int l=0;l<3;l++)ringCache[l].segments=0;
    haloCount=0;memset(count,0,sizeof(count));
    if(choice[REFLECT]&&(sunVault()||city==1||city==4)){
        mirror=1;
        if(city==4)jungle();
        else if(city==1)metropolis();
        else{
            mirrorOrdinal=0;
            mirrorMask=fixedView?route.reflection[extended][frameIndex]:NULL;
            emptyMask=fixedView?route.emptyMirror[extended][frameIndex]:NULL;
            reflectedWorld();
            mirrorMask=emptyMask=NULL;
        }
        mirror=0;
    }
    if(inspect)memcpy(reflectedEnd,count,sizeof(count));
    // Each scene fills the same material lists. The route contains only
    // known camera positions. Custom views emit their geometry live.
    switch(city){
        case 1:metropolis();break;
        case 2:skyway();break;
        case 3:trench();break;
        case 4:jungle();break;
        default:
            if(frameIndex>=0&&diagnostic!=LIVE)cachedWorld();
            else world();
            break;
    }
    particleStart=-1;
    for(int j=0;j<haloCount;j++){
        if(j==firstParticle)particleStart=count[6];
#ifdef COMPUTE_VISIBILITY
        SourceRange halo(2,j,6);
#endif
        if(early&&haloCount==early->halos&&omitted(early->sprite,j))continue;
        Halo &b=halos[j];
        sprite(b.p,b.w,b.h,b.col);
    }
    if(overflow)return error("Solstice batch capacity",0);
    if(particleStart<0)particleStart=count[6];
#ifndef COMPUTE_VISIBILITY
    if(early){
        removeHidden(inspect);
        hiddenTriangles+=early->removed;
    }
#endif
    if(recording){
        recording->hidden=hiddenTriangles;
        recording->uncertain=retainedRuns;
        if(inspect)measureCoverage();
    }

    return 1;
}
// Coalesce adjacent rows sharing the same visible sky spans. Never mask
// a boundary tile unless the offline coverage test proved all cells opaque.
static int sky(float offset){
    float t=.31f-F.y*.44f;
    if(frameIndex<0||!lateSky())
        return page(0,0,0,640,480,offset,t,.26f,.48f,0xffffff);
    const unsigned *mask=route.sky[extended][frameIndex];
    int used=0;
    for(int top=0;top<15;){
        int end=top+1;
        // Preserve the original visible rectangle boundaries and UVs.
        const unsigned row=mask[top]&0xfffffu;
        unsigned skip=fixedView?mask[top]>>20:0;
        unsigned halves=early?early->sky[top]:0;
        while(end<15&&(mask[end]&0xfffffu)==row)end++;
        for(int x=0;x<20;){
            if(mask[top]&(1u<<x)){x++;continue;}
            int right=x+1;
            while(right<20&&!(mask[top]&(1u<<right)))right++;
            int hiddenSpan=skip&1;skip>>=1;
            int hidden=halves&3;halves>>=2;
            if(hiddenSpan||hidden==3){x=right;continue;}
            quad(vertices+used,x*32.f,top*32.f,right*32.f,end*32.f,64000,0xffffff,255,1,1);
            if(hidden==1)memcpy(vertices+used,vertices+used+3,3*sizeof(C3D_VTCF));
            for(int j=0;j<(hidden?3:6);j++){
                C3D_VTCF &p=vertices[used];p.s=offset+.26f*(p.x/640);p.t=t+.48f*(p.y/480);
                p.x*=width/640.f;p.y*=height/480.f;vertexPointers[used++]=&p;
            }
            x=right;
        }
        top=end;
    }
    if(!used)return 1;
    trackMaterial(0,0,0);tris+=used/3;
    if(!state(C3D_ERS_TMAP_SELECT,&pool[bankIndex(0)].handle))return 0;
    const Window *ws=viewWindows();
    const Window *w=ws&&ws[SKY_WINDOW].length?ws+SKY_WINDOW:NULL;
    if(w&&w->n!=used){missedWindows++;w=NULL;}
    // The sky strips have disjoint interiors and integer boundaries.
    // Submit the clipped middle once, then pack both outside ranges
    // together. Only overwrite pointers already consumed by CIF.
    if(w&&w->first&&w->first+w->length<used&&diagnostic!=TL_MODE){
        int a=w->first,b=a+w->length;
        if(!setWindow(w))return 0;
        for(int at=a;at<b;at+=batchSize)
            if(!submit(at,min(batchSize,b-at)))return 0;
        if(!setWindow(NULL))return 0;
        memmove(vertexPointers+a,vertexPointers+b,(used-b)*sizeof(void*));
        used-=w->length;w=NULL;
    }
    for(int first=0;first<used;){
        int end=used;
        if(w){
            if(first==w->first&&!setWindow(w))return 0;
            end=first<w->first?w->first:w->first+w->length;
        }
        int batch=min(batchSize,end-first);
        if(!submit(first,batch))return 0;
        first+=batch;
        if(w&&first==w->first+w->length){
            if(!setWindow(NULL))return 0;
            w=NULL;
        }
    }
    return 1;
}
static int background(){
    if(!val(C3D_ERS_Z_MODE,lateSky()?C3D_EZMODE_TESTON:C3D_EZMODE_OFF))return 0;
    float offset=2.4f+angle/(2*pi);
    if(!sky(offset))return 0;
    V sun(.39f,.3f,.88f);
    float sz=F.x*sun.x+F.y*sun.y+F.z*sun.z;
    if((city==1||city==2)&&choice[DETAIL]){
        // Celestial disc at infinity, drawn before opaque geometry.
        V moon(.025f,.29f,.957f);
        float front=F.x*moon.x+F.y*moon.y+F.z*moon.z;
        if(front>.45f){
            float x=320+382*(R.x*moon.x+R.y*moon.y+R.z*moon.z)/front;
            float y=240-382*(U.x*moon.x+U.y*moon.y+U.z*moon.z)/front;
            if(x>-120&&x<760&&y>-120&&y<600){
                if(!val(C3D_ERS_ALPHA_DST,1))return 0;
                if(!page(6,x-167,y-167,334,334,0,0,1,1,0xff3521))return 0;
                if(!page(14,x-77,y-77,154,154,0,0,1,1,0xffb452))return 0;
                if(!val(C3D_ERS_ALPHA_DST,0))return 0;
            }
        }
    }
    if((!city||city==4)&&sz>.4f){
        float sx=320+382*(R.x*sun.x+R.y*sun.y+R.z*sun.z)/sz;
        float sy=240-382*(U.x*sun.x+U.y*sun.y+U.z*sun.z)/sz;
        if(sx>-200&&sx<840&&sy>-200&&sy<680&&(!early||early->sun!=3)){
            if(!val(C3D_ERS_ALPHA_DST,1))return 0;
            if(sunVault()){
                if(!page(27,sx-184,sy-184,368,368,0,0,1,1,0xffffff))return 0;
            }else{
            if(!page(6,sx-184,sy-184,368,368,0,0,1,1,0xffb441))return 0;
            for(int b=0;b<5;++b)if(!page(6,sx-68,sy-68,136,136,0,0,1,1,0xffffac))return 0;
            }
            // The fixed late-sky pass goes straight into detail or water.
            // Both set their own blend factors before the next draw.
            if(!early&&!val(C3D_ERS_ALPHA_DST,0))return 0;
        }
    }
    return 1;
}
// Never lock a surface while a CIF render is active. Close the pass,
// wait on the backbuffer, then reopen the same context with state intact.
static int finishPass(int index){
    markStage(index);
    if(diagnostic!=SYNC_PASS)return 1;
    double a=nowMS();
    if(!endRender())return 0;
    double b=nowMS();
    if(!completion())return 0;
    double c=nowMS();
    if(!beginRender())return 0;
    double d=nowMS();
    if(waitFrame){
        WaitRow &w=waitFrame[index-4];w.end=b-a;w.lock=c-b;w.restart=d-c;
        stageStart=d;
    }
    return 1;
}
// The orrery plate sits 0.01 above the large gold cap. Drawing the plate
// early pays off only when its projected area is substantial.
static int largePlate(){
    if(!early||!count[27]||count[1]>6144||count[8]>6144||count[24]>6144||
       diagnostic==TL_MODE||diagnostic==MESH_MODE)return 0;
    float twiceArea=0;
    for(int j=0;j<count[27];j+=3){
        const C3D_VTCF &p=vertex(27,j),&q=vertex(27,j+1),&r=vertex(27,j+2);
        twiceArea+=float(fabs((q.x-p.x)*(r.y-p.y)-(q.y-p.y)*(r.x-p.x)));
    }
    return twiceArea>=8000.f;
}
// Reverse triangle priority but keep winding and every vertex unchanged.
// LESS gives equal-depth samples to the original last triangle. The plate
// retains its own LEQUAL order and wins ties with fabric, ring faces and trim.
static int reverseOpaque(int m,const Window *ws,int next,const WindowIndex &index,
                         int clipAvailable,const Window **clips,int *starts){
    int n=count[m],used=0;
    if(clipAvailable)while(next<SKY_WINDOW){
        const Window &w=ws[next];
        next=index.next[next];
        if(w.n!=n||w.signature!=positionKey(m,w.first,w.length)){missedWindows++;continue;}
        clips[used]=&w;
        starts[used++]=n-placeWindow(m,w,0)-w.length;
    }
    void **r=refs[m];
    for(int j=0;j<n;j+=3){
        void **dst=vertexPointers+n-3-j;
        dst[0]=r[j];dst[1]=r[j+1];dst[2]=r[j+2];
    }
    return used;
}
// Interleave entire clipped runs with the remaining triangles. Only
// the opaque pass uses this buffer. The detail list stays untouched.
static int packWalls(const Window *ws,int next,const WindowIndex &index,
                     const Window **clips,int *starts){
    const WallOrder &plan=route.visibility.walls[frameIndex];
    int n=count[9];
    if(!plan.signature||n>3*WALL_LIMIT||ws[next].n!=n||positionKey(9,0,n)!=plan.signature)return 0;
    int nr=0;
    const Window *runs[SKY_WINDOW];
    while(next<SKY_WINDOW){
        runs[nr++]=ws+next;
        next=index.next[next];
    }
    int clipped=0;
    for(int i=0;i<nr;i++){
        const Window &w=*runs[(plan.order>>(3*i))&7];
        clips[nr-1-i]=&w;
        starts[nr-1-i]=3*plan.slot[i]+clipped;
        clipped+=w.length;
    }
    for(int j=0;j<n;j+=3){
        void **p=refs[9]+3*plan.triangle[j/3];
        vertexPointers[j]=p[0];vertexPointers[j+1]=p[1];vertexPointers[j+2]=p[2];
    }
    return nr;
}
// Move one contiguous span forward. Reverse every earlier triangle
// with LESS so a depth tie keeps the original last submitted surface.
// The following materials resume their original order and LEQUAL.
static const int middleMaterials[]={1,24,8,2,3,4,7};
struct OpaqueSequence {
    int material[11],begin,end;
    void init(int plate){
        int p=plate?3:0,q=p;
        if(early&&early->reverseCount&&!retainedRuns&&
           diagnostic!=TL_MODE&&diagnostic!=MESH_MODE&&(!plate||early->reverseCount==3)){
            int valid=1;
            for(int k=0;k<early->reverseCount;k++)if(count[middleMaterials[k]]>6144)valid=0;
            if(valid){p=early->reverseCount;q=early->groupEnd;}
        }
        int n=0;
        material[n++]=10;
        if(plate)material[n++]=27;
        for(int i=p;i<q;i++)material[n++]=middleMaterials[i];
        begin=n;
        for(i=p-1;i>=0;i--)material[n++]=middleMaterials[i];
        end=n;
        for(i=q;i<7;i++)material[n++]=middleMaterials[i];
        material[n++]=9;material[n++]=11;
        if(!plate)material[n]=27;
    }
};
// Split only the opaque submission. Keep the original references intact
// for subsequent passes. Clip intervals are never split across the lists.
static void *lateOpaque[GROUPS][768];
static const SplitPlan *splitPlan(){
    if(!early||retainedRuns||diagnostic==TL_MODE||diagnostic==MESH_MODE)return NULL;
    const SplitPlan &plan=route.visibility.split[frameIndex];
    if(!plan.material[GROUPS-1])return NULL;
    for(int k=0;k<GROUPS;k++)if(plan.material[k]&&count[plan.material[k]]!=3*plan.batch[k].count)return NULL;
    return &plan;
}
static int groupIndex(const SplitPlan *plan,int m){
    if(plan&&m)for(int k=GROUPS-1;k>=0;k--)if(plan->material[k]==m)return k;
    return -1;
}
static int packGroup(int m,int slot,const TrimGroup &g,int reverse,const Window *ws,int next,
                    const WindowIndex &index,int clipAvailable,const Window **clips,int *starts){
    int retained=3*(g.count-g.late),dst=0,late=3*g.late,used=0;
    for(int j=0;j<count[m];j+=3){
        if(clipAvailable&&next<SKY_WINDOW&&j==ws[next].first){
            const Window &w=ws[next];
            if(w.n==count[m]&&positionKey(m,j,w.length)==w.signature){
                clips[used]=&w;
                starts[used++]=reverse?retained-dst-w.length:dst;
            }else missedWindows++;
            next=index.next[next];
        }
        void **out;
        if(omitted(g.mask,j/3)){
            late-=3;out=lateOpaque[slot]+late;
        }else{
            out=vertexPointers+(reverse?retained-dst-3:dst);dst+=3;
        }
        void **src=refs[m]+j;
        out[0]=src[0];out[1]=src[1];out[2]=src[2];
    }
    // The submission loop pops the clips in reverse array order.
    if(!reverse)for(int a=0;a<used/2;a++){
        int b=used-1-a;
        const Window *tmp=clips[a];clips[a]=clips[b];clips[b]=tmp;
        int pos=starts[a];starts[a]=starts[b];starts[b]=pos;
    }
    return used;
}
static int render(const Test *,float time){
    int solid=diagnostic==FLAT_ONLY||diagnostic==OPAQUE_ONLY;
    if(diagnostic==FLAT_ONLY&&!val(C3D_ERS_TMAP_EN,0))return 0;
    if(!solid&&!lateSky()){
        if(!background())return 0;
        if(!finishPass(4))return 0;
    }
    // Keep the crystal first and leave all blended layers in their original order.
    const int plate=largePlate();
    const int prioritize=early&&count[10];
    if(!val(C3D_ERS_LOD_BIAS_LEVEL,prioritize?choice[BIAS]/2:choice[BIAS]))return 0;

    if(!val(C3D_ERS_Z_MODE,C3D_EZMODE_TESTON_WRITEZ))return 0;
    C3D_COLOR haze;if(city==4){SET_CIF_COLOR(haze,135,185,139,0);}else if(city==3){SET_CIF_COLOR(haze,3,60,96,0);}else if(city==2){SET_CIF_COLOR(haze,174,75,127,0);}else if(city){SET_CIF_COLOR(haze,61,48,125,0);}else{SET_CIF_COLOR(haze,199,102,113,0);}
    if(!state(C3D_ERS_FG_CLR,&haze)||!val(C3D_ERS_FOG_EN,choice[FOG]))return 0;
    static const int order[]={1,2,3,4,7,8,9,10,11,24,27,5,13,6,26};
    OpaqueSequence solids;
    solids.init(plate);
    const SplitPlan *groups=splitPlan();
    int softBias=prioritize;
    const Window *ws=early?route.visibility.windows[frameIndex]:NULL;
    const WindowIndex *schedule=ws?windowIndex+frameIndex:NULL;
    const int clipAvailable=(dev.info.u32CIFCaps1&C3D_CAPS1_SCISSOR)!=0;
    for(int i=0;i<15;++i){
        if(i==11&&groups){
            // Reverse priority across groups as well as within them.
            // Reuse the comparison state until all late draws are done.
            if(!val(C3D_ERS_Z_CMP_FNC,C3D_EZCMP_LESS))return 0;
            for(int g=0;g<GROUPS;g++)if(groups->material[g]){
                int mat=groups->material[g],left=3*groups->batch[g].late;
                int tex=mat==27?23:mat;
                trackMaterial(1,mat,tex);
                if(!val(C3D_ERS_LOD_BIAS_LEVEL,mat>=7?choice[BIAS]/2:choice[BIAS]))return 0;
                if(diagnostic!=FLAT_ONLY&&!state(C3D_ERS_TMAP_SELECT,&pool[bankIndex(tex)].handle))return 0;
                for(int a=0;a<left;a+=batchSize)
                    if(!submit(0,min(batchSize,left-a),0,lateOpaque[g]+a))return 0;
                tris+=left/3;
            }
            if(!val(C3D_ERS_Z_CMP_FNC,C3D_EZCMP_LEQUAL))return 0;
        }
        int m=early&&i<11?solids.material[i]:order[i],n=count[m];
        if(i==solids.begin&&solids.begin!=solids.end&&!val(C3D_ERS_Z_CMP_FNC,C3D_EZCMP_LESS))return 0;
        if(i==solids.end&&solids.begin!=solids.end&&!val(C3D_ERS_Z_CMP_FNC,C3D_EZCMP_LEQUAL))return 0;
        if(city==4&&(m==24||m==5)){
            int leaves=m==24;
            if(!val(C3D_ERS_TMAP_TEXOP,leaves?1:0)||!val(C3D_ERS_TMAP_FILTER,leaves?(choice[MIPS]?3:0):(choice[MIPS]?5:2)))return 0;
        }
        if(m==5){
            if(!finishPass(5))return 0;
            if(solid)return 1;
            if(!val(C3D_ERS_LOD_BIAS_LEVEL,0))return 0;
            if(lateSky()){
                if(!val(C3D_ERS_FOG_EN,0)||!background())return 0;
                if(!finishPass(4))return 0;
            }
    if(sunVault()){
        if(!val(C3D_ERS_TMAP_FILTER,4))return 0;
    }
    {
    // Reuse the clipped vertices so the second pass hits identical depth samples.
    // With both color blend factors, half grey is neutral.
    int layerReady=0,pendingDetail=0;
    // Adjacent detail materials use the same texture and state. Keep the
    // tail of the first list until its partner arrives. Diagnostics keep
    // the original boundaries for per-material attribution.
    int combine=early&&diagnostic!=MATERIALS&&choice[DETAIL];
    static const int layers[][3]={{3,12,4},{9,12,3},{8,14,5},{2,14,3},{23,13,1},{15,15,1},{16,16,1},{17,17,1},{18,18,1},{19,19,1},{20,20,1},{21,21,1},{22,22,1}};
    for(int k=0;k<(sunVault()?4:13);k++){
        int base=layers[k][0],layer=layers[k][1],scale=layers[k][2];
        if(k<4&&(!choice[DETAIL]||(city==4?k==2:city&&k!=1)))continue;
        if(k>=4){if(!lightCount)continue;int which=(k-4)%lightCount;layer=which?14+which:13;}
        trackMaterial(k<4?2:3,base,layer);
        if(!count[base])continue;
        int bound=0;
        for(int first=0;first<count[base];first+=batchSize){
            int nb=count[base]-first;if(nb>batchSize)nb=batchSize;
            int used=pendingDetail;pendingDetail=0;
            if(k>=4){
                for(int a=0;a<nb;++a)vertexPointers[a]=refs[base][first+a];
                used=nb;
            }else{
                float cut=sunVault()?.075f:extended?.018f:.045f;
                void **previous=NULL;
                for(int j=0;j<nb;j+=3){
                    int index=first+j;
                    // Keep detail through the transition to its low-frequency mip levels.
                    if(vertex(base,index).w<cut && vertex(base,index+1).w<cut && vertex(base,index+2).w<cut)continue;
                    void **points=refs[base]+index;
                    int h=0;
                    if(previous&&previous[0]==points[0]&&previous[2]==points[1]){
                        vertexPointers[used]=vertexPointers[used-3];
                        vertexPointers[used+1]=vertexPointers[used-1];
                        used+=2;h=2;
                    }
                    previous=points;
                    for(;h<3;h++){
                        C3D_VTCF &v=vertices[used];v=*(C3D_VTCF*)points[h];
                        v.s*=scale;v.t*=scale;
                        v.r=v.g=v.b=v.a=255;
                        vertexPointers[used++]=&v;
                    }
                }
            }
            if(used&&combine&&!(k&1)&&first+nb==count[base]){
                int partner=layers[k+1][0];
                if(count[partner]&&used+min(count[partner],batchSize)<=batchSize){
                    pendingDetail=used;continue;
                }
            }
            if(used){
                if(!layerReady){
                    if(!val(C3D_ERS_FOG_EN,0)||!val(C3D_ERS_Z_MODE,C3D_EZMODE_TESTON)||
                       !val(C3D_ERS_Z_CMP_FNC,C3D_EZCMP_EQUAL)||!val(C3D_ERS_ALPHA_SRC,2)||!val(C3D_ERS_ALPHA_DST,2))return 0;
                    layerReady=1;
                }
                if(!bound){
                    if(!state(C3D_ERS_TMAP_SELECT,&pool[bankIndex(layer)].handle))return 0;
                    bound=1;
                }
                if(!submit(0,used))return 0;
                tris+=used/3;
            }
        }
    }
    if(pendingDetail)return error("detail batch not flushed",pendingDetail);
    // Only the fixed single-sheet water pass can reuse read-only depth.
    if(layerReady){
        if(!val(C3D_ERS_Z_CMP_FNC,C3D_EZCMP_LEQUAL))return 0;
        if((!early||early->waterWrites)&&!val(C3D_ERS_Z_MODE,C3D_EZMODE_TESTON_WRITEZ))return 0;
    }else if(lateSky()&&(!early||early->waterWrites)){
        if(!val(C3D_ERS_Z_MODE,C3D_EZMODE_TESTON_WRITEZ))return 0;
    }
    }
        }
        if(m==5&&early&&!early->waterWrites&&n)readOnlyWater++;
        if(m==5&&!finishPass(6))return 0;
        if(m==5&&(!early||n||count[13])&&(!val(C3D_ERS_FOG_EN,0)||!val(C3D_ERS_ALPHA_SRC,4)||!val(C3D_ERS_ALPHA_DST,5)))return 0;
        if(m==13&&(!val(C3D_ERS_ALPHA_DST,1)||!val(C3D_ERS_Z_MODE,C3D_EZMODE_TESTON)))return 0;
        if(m==6&&!val(C3D_ERS_ALPHA_SRC,1))return 0;
        if(!n)continue;
        if(sunVault()){
            if(i<11&&softBias!=(m>=7)){
                softBias=m>=7;
                if(!val(C3D_ERS_LOD_BIAS_LEVEL,softBias?choice[BIAS]/2:choice[BIAS]))return 0;
            }
        }
        int texture=m==13?25:m==27?23:m;
        trackMaterial(m==5?4:(m==13||m==6||m==26)?5:1,m,texture);
        if(diagnostic!=FLAT_ONLY&&!state(C3D_ERS_TMAP_SELECT,&pool[bankIndex(texture)].handle))return 0;
        const Window *w=NULL;
        int first=0,end=0;
        int next=schedule?schedule->first[m]:SKY_WINDOW,restore=0;
        const Window *back[MAX_SPANS];
        int startAt[MAX_SPANS],pending=0;
        void **points=refs[m];
        int deferredGroup=i<11?groupIndex(groups,m):-1;
        const Gather *pack=early&&clipAvailable&&!retainedRuns&&
            diagnostic!=TL_MODE&&diagnostic!=MESH_MODE?route.visibility.gather+frameIndex:NULL;
        if(pack&&(3*(pack->offset[m+1]-pack->offset[m])!=n||
            groupIndex(route.visibility.split+frameIndex,m)!=deferredGroup))pack=NULL;
        if(pack)for(int guard=next;guard<SKY_WINDOW;guard=schedule->next[guard]){
            const Window &c=ws[guard];
            if(c.n!=n||positionKey(m,c.first,c.length)!=c.signature){pack=NULL;break;}
        }
        if(pack){
            static Window independent[MAX_SPANS];
            const WORD *ordinal=pack->order+pack->offset[m];
            int late=deferredGroup<0?0:3*groups->batch[deferredGroup].late;
            n-=late;
            // Keep a direct list when only the clip or depth mode changes.
            int direct=!late&&(schedule->direct&(1u<<m));
            for(int part=0;!direct&&part<(late?2:1);part++){
                void **dest=part?lateOpaque[deferredGroup]:vertexPointers;
                int size=part?late:n;
                for(int t=0;t<size;t+=3){
                    void **p=refs[m]+3*(*ordinal++);
                    dest[t]=p[0];dest[t+1]=p[1];dest[t+2]=p[2];
                }
            }
            for(int h=pack->spans[m+1]-1;h>=pack->spans[m];h--){
                const SpanClip &span=pack->clip[h];
                if(span.slot==SKY_WINDOW){
                    Window &z=independent[h];
                    z.material=WORD(m==5?31:30);z.length=WORD(3*span.length);
                    back[pending]=&z;
                }else back[pending]=ws+span.slot;
                startAt[pending++]=3*span.first;
            }
            if(!direct)points=vertexPointers;
            next=SKY_WINDOW;
        }else{
            if(deferredGroup<0&&m==9&&next<SKY_WINDOW&&clipAvailable&&diagnostic!=TL_MODE&&diagnostic!=MESH_MODE){
                pending=packWalls(ws,next,*schedule,back,startAt);
                if(pending){points=vertexPointers;next=SKY_WINDOW;}
            }
            if(deferredGroup>=0){
                const TrimGroup *trim=groups->batch+deferredGroup;
                pending=packGroup(m,deferredGroup,*trim,i>=solids.begin&&i<solids.end,ws,next,*schedule,clipAvailable,back,startAt);
                points=vertexPointers;next=SKY_WINDOW;n-=3*trim->late;
            }else if(i>=solids.begin&&i<solids.end){
                pending=reverseOpaque(m,ws,next,*schedule,clipAvailable,back,startAt);
                points=vertexPointers;next=SKY_WINDOW;
            }
        }
        for(int j=0;j<n;){
            if(!w&&pending){
                w=back[--pending];first=startAt[pending];end=first+w->length;
            }
            while(!w&&next<SKY_WINDOW){
                const Window &candidate=ws[next];
                next=schedule->next[next];
                if(!clipAvailable&&candidate.material<30)continue;
                if(candidate.first>=j&&candidate.n==n&&candidate.signature==positionKey(m,candidate.first,candidate.length))
                {
                    w=&candidate;
                    first=placeWindow(m,candidate,j);
                    end=first+w->length;
                    // Consecutive depth-independent groups share one call
                    // and one mode change. Never bridge a failed guard.
                    while(w->material>=30&&next<SKY_WINDOW){
                        const Window &adj=ws[next],&gap=ws[next+MAX_WINDOWS];
                        if(adj.material!=w->material||adj.n!=n)break;
                        int dest=gap.first?gap.first-1:adj.first;
                        if(dest!=end||adj.first<end||positionKey(m,adj.first,adj.length)!=adj.signature)break;
                        if(placeWindow(m,adj,end)!=end)break;
                        end+=adj.length;next=schedule->next[next];
                    }
                }else missedWindows++;
            }
            // Adjacent clipped runs within a material can transition directly.
            if(restore&&(!w||j!=first||w->material>=30)&&!setWindow(NULL))return 0;
            restore=0;
            int batch=n-j>batchSize?batchSize:n-j;
            if(w){
                if(j==first){
                    if(w->material>=30){
                        if(!val(C3D_ERS_Z_MODE,C3D_EZMODE_OFF))return 0;
                        if(m==5)waterBypass+=(end-first)/3;else depthBypass+=(end-first)/3;
                    }else if(!setWindow(w))return 0;
                }
                batch=min(batch,(j<first?first:end)-j);
            }
            if(diagnostic==TL_MODE||diagnostic==MESH_MODE){
                if(!submit(0,batch,0,points+j))return 0;
            }else{
                if(recording)recording->calls++;
                double start=currentMaterial?nowMS():0.;
                C3D_EC ec=api.RenderPrimList(points+j,batch);
                if(currentMaterial)measureDraw(points+j,batch,nowMS()-start);
                if(ec)return error("RenderPrimList",ec);
            }
            j+=batch;
            if(w&&j==end){
                if(w->material>=30){
                    // A final additive span has no later depth-tested draw.
                    // Titles disable Z, and baseState resets it next frame.
                    if((m!=6||j!=n||count[26])&&!val(C3D_ERS_Z_MODE,C3D_EZMODE_TESTON))return 0;
                }else{
                    const Window &other=w[MAX_WINDOWS];
                    if(other.length){
                        if(!setWindow(&other)||!submit(0,other.length,0,points+first))return 0;
                        tris+=other.length/3;repeated+=other.length/3;
                    }
                    restore=1;
                }
                w=NULL;
            }
        }
        // Restore before binding another texture. Deferring this across
        // CIF material changes corrupts the following draw on Win98.
        if(restore&&!setWindow(NULL))return 0;
        tris+=n/3;
    }
    if(!finishPass(7))return 0;
    // Only the title samples another texture this frame. baseState
    // establishes the requested filter before the next scene begins.
    if(sunVault()&&(!early||time<.145f||time>.93f)&&!val(C3D_ERS_TMAP_FILTER,5))return 0;
    float title=clamp((.145f-time)*21)+clamp((time-.93f)*22);
    if(title>0){
        unsigned l=(unsigned)(title*255);
        if(!val(C3D_ERS_Z_MODE,C3D_EZMODE_OFF)||!val(C3D_ERS_ALPHA_SRC,0)||!val(C3D_ERS_ALPHA_DST,5))return 0;
        quad(vertices,0,130*height/480.f,(float)width,(float)height,1,0,255,1,1);
        for(int ii=0;ii<6;++ii){vertices[ii].a=vertices[ii].t*title*244;vertexPointers[ii]=vertices+ii;}
        trackMaterial(6,-1,-1);
        if(!submit(0,6)||!val(C3D_ERS_ALPHA_SRC,1)||!val(C3D_ERS_ALPHA_DST,1))return 0;
        tris+=2;
        if(!page(11,115,237,410,234,0,0,1,1,l*65793))return 0;
    }
    return 1;
}
static int trace(int id,int trial,int n){
    char path[MAX_PATH];sprintf(path,"%s\\FRAMES.CSV",runDir);
    FILE *f=fopen(path,"a");if(!f)return 0;
    for(int i=0;i<n;++i)fprintf(f,"%d,%d,%d,%.6f,%d\n",id,trial,i,spans[i],loads[i]);
    int ok=!ferror(f);durable(f);return fclose(f)==0&&ok;
}
}

#pragma warning(pop)

// Same projected corners at every level. Use an asymmetric gradient to
// avoid periodic checkerboard ambiguity. True affine controls use W=1.
static C3D_TLVERTEX tl[6];
static int diagnosticVertices(const Test *c,int capture)
{
    int id=c->id;
    if(id<600||id>648)return 1;
    if(id>=640){
        if(id>=643){vertices[2]=vertices[5];vertices[3]=vertices[1];}
        return 1;
    }
    if(id==613||id==614){
        if(!val(C3D_ERS_TMAP_PERSP_COR,id==613?9:0))return 0;
    }
    if(id==618||id==619){
        // Vary only the previous textured draw's alpha. Then cover it
        // completely with the same untextured diffuse-alpha ramp.
        for(int n=0;n<6;++n)vertices[n].a=id==618?0.0f:255.0f;
        if(!submit(0,6)||!val(C3D_ERS_TMAP_EN,0))return 0;
        fixture(c,0);
    }
    if(id==636&&!val(C3D_ERS_SPECULAR_EN,1))return 0;
    for(int j=0;j<6;++j){
        C3D_VTCF &v=vertices[j];
        float x=v.s,y=v.t;
        if(id<616){
            float scale=y?1.0f:0.0625f;
            v.x=width*0.5f+(x-0.5f)*(width-32)*scale;
            v.w=(id==610||id==611)?1.0f:scale;
            if(id==615)v.w*=0.5f;
            v.s=(0.1f+0.8f*x)*(id==612?1.0f:v.w);
            v.t=(0.1f+0.8f*y)*(id==612?1.0f:v.w);
        }else{
            v.a=x*255;
            if(id==622||id==626)v.a=0;
            if(id==623||id==627||id==629)v.a=255;
            if(id>=624&&id<=629)v.r=v.g=v.b=255;
            if(id>=630){
                C3D_TLVERTEX &b=tl[j];memset(&b,0,sizeof(b));
                b.x=v.x;b.y=v.y;b.z=0.5f;b.w=1;b.tu=x;b.tv=y;
                b.r=(BYTE)v.r;b.g=(BYTE)v.g;b.b=(BYTE)v.b;
                b.a=(BYTE)((id==635||id==637)?(BYTE)v.a:255);
                b.spec_a=(BYTE)(id==632?0:id==633?255:id==634?(BYTE)(255-v.a):id==635?128:id==637?0:(BYTE)v.a);
                if(id==638){b.a=0;b.spec_a=(BYTE)v.a;}
                vertexPointers[j]=&b;
                if(capture)note("TL j=%d diffuse=%08lX spec=%08lX",j,(DWORD)b.color,(DWORD)b.specular);
            }
        }
        if(capture)note("INPUT j=%d x=%.4f y=%.4f s=%.6f t=%.6f w=%.6f a=%.2f",j,v.x,v.y,v.s,v.t,v.w,v.a);
    }
    return 1;
}

#include "stats.h"
static int writeStages(int trial,int framesDone){
    char path[MAX_PATH];sprintf(path,"%s\\PROFILE.CSV",runDir);
    FILE *f=fopen(path,trial==1?"w":"a");if(!f)return error("profile open",errno);
    if(trial==1)fprintf(f,"trial,frame,prepare_ms,bind_ms,zclear_ms,state_begin_ms,sky_ms,opaque_ms,layers_ms,water_fx_ms,title_ms,end_ms,sync_ms,present_ms,draw_calls,state_calls,culled_faces,hidden_triangles,retained_runs\n");
    for(int i=0;i<framesDone;i++){
        StageRow &v=stageRows[i];fprintf(f,"%d,%d",trial,i);
        for(int j=0;j<12;j++)fprintf(f,",%.6f",v.ms[j]);
        fprintf(f,",%d,%d,%d,%d,%d\n",v.calls,v.states,v.culled,v.hidden,v.uncertain);
    }
    durable(f);int ok=!ferror(f);return fclose(f)==0&&ok;
}
// Replay is deliberately limited to one 72-frame diagnostic flight.
// All storage is in system RAM and all projection happens before the timer.
struct ReplayFrame {int n[28],culled;C3D_VTCF *v;};
static ReplayFrame replay[72];
static int buildReplay(const Test *c){
    unsigned bytes=0;
    for(int i=0;i<72;i++){
        if(!pump())return 0;
        Vault::frameIndex=630+i;
        if(!Vault::prepare(c,i/71.f))return 0;
        ReplayFrame &r=replay[i];int total=0,j;
        for(j=0;j<28;j++){r.n[j]=Vault::count[j];total+=r.n[j];}
        r.culled=Vault::culled;bytes+=total*sizeof(C3D_VTCF);
        if(bytes>32u*1024*1024)return error("replay memory limit",bytes);
        r.v=(C3D_VTCF*)malloc(total*sizeof(C3D_VTCF));
        if(!r.v)return error("replay allocation",bytes);
        C3D_VTCF *p=r.v;
        for(j=0;j<28;j++){for(int k=0;k<r.n[j];k++)*p++=Vault::vertex(j,k);}
    }
    note("REPLAY frames=72 system_bytes=%u",bytes);return 1;
}
static void restoreProjection(int i){
    ReplayFrame &r=replay[i];C3D_VTCF *p=r.v;
    if(Vault::early)Vault::early=Vault::route.visibility.early[extended]+630+i;
    Vault::clockT=i/71.f;Vault::travel();Vault::tris=0;Vault::culled=r.culled;
    for(int j=0;j<28;j++){
        Vault::count[j]=r.n[j];Vault::contiguous(j,0,r.n[j]);memcpy(Vault::list[j],p,r.n[j]*sizeof(*p));p+=r.n[j];
    }
}
static int bench(const Test *c,Texture *a,Texture *b,int trial,const char *status)
{
    Timing t;int frame,i;double before,start;memset(&t,0,sizeof(t));geometry(c,0);
    BYTE *upload=NULL;if(c->kind==UPLOAD){DDSURFACEDESC d;if(!lockSurface(a->surface[0],&d))return 0;upload=(BYTE*)malloc(a->bytes);
        if(!upload){unlockSurface(a->surface[0]);return error("upload CPU copy",0);}memcpy(upload,d.lpSurface,a->bytes);if(!unlockSurface(a->surface[0])){free(upload);return 0;}}
    if(trial>0&&diagnostic==MATERIALS){
        bindingCount=0;binding=NULL;
        memset(materialRows,0,sizeof(materialRows));memset(stateRows,0,sizeof(stateRows));
    }
    cacheStates=c->scene==2;
    cpuClears=lockedClears=asyncClears=0;
    memset(Vault::scissored,0,sizeof(Vault::scissored));Vault::missedWindows=Vault::depthBypass=Vault::waterBypass=Vault::repeated=Vault::readOnlyWater=0;
    start=nowMS();
    for(frame=0;frame<frames && pump();++frame){
        double frameStart=nowMS();slot=27*(frame%(1+choice[COPIES]));
        if(c->kind==UPLOAD){before=nowMS();
            DDSURFACEDESC d;C3D_EC ec;if(!val(C3D_ERS_TMAP_EN,0)||!val(C3D_ERS_TMAP_SELECT,0))goto fail;
            ec=api.TextureUnreg(a->handle);if(ec){error("upload unreg",ec);goto fail;}a->handle=NULL;
            if(!lockSurface(a->surface[0],&d))goto fail;memcpy(d.lpSurface,upload,a->bytes);a->map.apvLevels[0]=d.lpSurface;
            for(i=1;i<11 && !c->mips;++i)a->map.apvLevels[i]=d.lpSurface;
            if(!unlockSurface(a->surface[0]))goto fail;ec=api.TextureReg(&a->map,&a->handle);if(ec||!a->handle){error("upload re-register",ec);goto fail;}
        t.upload+=nowMS()-before;}
        if(c->scene==2){
            float phase=trial==-2?(frame+.4f)/8.0f:trial<0?0.0f:(float)frame/(frames>1?frames-1:1);
            if(profiling&&trial>0){recording=stageRows+frame;memset(recording,0,sizeof(*recording));}
            if(recording&&diagnostic==SYNC_PASS)waitFrame=waitRows+4*frame;
            if(recording&&diagnostic==CPU_PARTS){
                cpu=cpuRows+frame;memset(cpu,0,sizeof(*cpu));cpuStage=0;
            }
            before=nowMS();stageStart=cpuStart=before;
            if(cpu&&useTSC)lastCycles=readCycles();
            Vault::frameIndex=choice[GEOM]!=2?-1:trial==-2?702+frame:trial<0?0:
                frames==630?frame:frames==72?630+frame:-1;
            if(diagnostic==REPLAY&&trial>0)restoreProjection(frame);
            else if(!Vault::prepare(c,phase))goto fail;
            if(cpu)finishCPU(before);
            markStage(0);if(recording)recording->culled=Vault::culled;t.submit+=nowMS()-before;
        }else{
            before=nowMS();if(!clearColor(0x202020,c->kind==CLEARTEST&&c->api))goto fail;t.clear+=nowMS()-before;
        }
        if(diagnostic==PREP_ONLY){
            if(recording)recording->culled=Vault::culled;
            recording=NULL;
            int prepared=0;
            for(i=0;i<28;i++)prepared+=Vault::count[i]/3;
            Vault::loads[frame]=prepared;t.triSum+=prepared;
            Vault::spans[frame]=nowMS()-frameStart;++t.frames;
            continue;
        }
        if((diagnostic==FLAT_ONLY||diagnostic==OPAQUE_ONLY)&&!clearColor(0x181020,0))goto fail;
        before=nowMS();if(!bindTarget())goto fail;markStage(1);
        if(c->depth&&!depthClear(c->depth==2||useFill?2:1))goto fail;
        markStage(2);
        if(!baseState(c,pool+slot))goto fail;t.setup+=nowMS()-before;
        before=nowMS();if(!beginRender())goto fail;t.begin+=nowMS()-before;
        before=nowMS();
        if(c->fog&&c->id!=616&&c->id!=617&&!val(C3D_ERS_FOG_EN,1))goto fail;
        if(c->scene==2){
            float time=trial==-2?(frame+.4f)/8.0f:trial<0?0.0f:(float)frame/(frames>1?frames-1:1);
            markStage(3);if(!Vault::render(c,time))goto fail;markStage(8);
        }else if(c->scene){if(!hall(c,frame%4))goto fail;}
        else if(c->kind!=CLEARTEST){
            if(c->pattern>=0||c->gradient)fixture(c,frame%4);
            if(!diagnosticVertices(c,trial==-2))goto fail;
            for(i=0;i<vertexCount;i+=c->batch){int n=vertexCount-i;if(n>c->batch)n=c->batch;
                if(c->residents){if(!state(C3D_ERS_TMAP_SELECT,&pool[(i/c->batch)%c->residents].handle))goto fail;}
                if(c->switches==1&&!(i/c->batch%c->interval)){C3D_HTX h=((i/c->batch/c->interval)&1)&&b?b->handle:a->handle;if(!state(C3D_ERS_TMAP_SELECT,&h))goto fail;}
                if(c->switches>=2 && !(i/c->batch%c->interval) && !val(C3D_ERS_SHADE_MODE,c->switches==3&&((i/c->batch/c->interval)&1)?C3D_ESH_FLAT:C3D_ESH_SMOOTH))goto fail;
                if(c->api==2 && c->kind==TEXTURE&&!c->residents){unsigned src=i>=vertexCount*3/4?4:1,dst=i>=vertexCount*3/4?5:0;
                    if(!val(C3D_ERS_ALPHA_SRC,src)||!val(C3D_ERS_ALPHA_DST,dst))goto fail;}
                if(c->depth==3&&i==6&&(!val(C3D_ERS_Z_MODE,C3D_EZMODE_TESTON)||!val(C3D_ERS_Z_CMP_FNC,C3D_EZCMP_EQUAL)))goto fail;
                if(!submit(i,n))goto fail;
            }
        }
        t.submit+=nowMS()-before;before=nowMS();if(!endRender())goto fail;t.end+=nowMS()-before;markStage(9);
        before=nowMS();if(!completion())goto fail;t.sync+=nowMS()-before;markStage(10);
        if(trial==-2){
            DDSURFACEDESC shot;if(!lockSurface(dev.back,&shot))goto fail;
            note("WORKLOAD phase=%d hash=%08X",frame,hashPixels(&shot));
            int saved=savePPM(&shot,c->motion?frame:-1);
            if(!unlockSurface(dev.back)||!saved)goto fail;
            if(!present(c->blit))goto fail;
            if(holdMS){DWORD tick=GetTickCount();while(pump()&&GetTickCount()-tick<(DWORD)holdMS)Sleep(10);}
            continue;
        }
        if(presentAll||c->id==14||c->id==15){before=nowMS();if(!present(c->blit))goto fail;t.present+=nowMS()-before;}markStage(11);recording=NULL;currentMaterial=NULL;waitFrame=NULL;Vault::spans[frame]=nowMS()-frameStart;Vault::loads[frame]=Vault::tris;t.triSum+=Vault::tris;++t.frames;
        /* Durable heartbeat between groups; omitted from sum of stage times. */
        if(GetTickCount()-lastTick>1000){note("HEARTBEAT id=%d trial=%d frame=%d",c->id,trial,frame);durable(logFile);lastTick=GetTickCount();}
    }
    t.wall=nowMS()-start;free(upload);
    note("PRESENT cumulative blits=%u flips=%u",blitCount,flipCount);
    if(trial>0&&c->scene==2){
        for(int mat=0;mat<30;mat++)if(Vault::scissored[mat])
            note("SCISSOR material=%d applied=%d",mat,Vault::scissored[mat]);
        note("WATER bypass_triangles=%d read_only_views=%d",Vault::waterBypass,Vault::readOnlyWater);
        note("DEPTH additive_bypass_triangles=%d split_triangles=%d",Vault::depthBypass,Vault::repeated);
        note("SCISSOR guard_fallback=%d",Vault::missedWindows);
    }
    if(trial>0&&c->scene==2)note("ZCLEAR trial=%d cpu=%d lock=%d async=%d",trial,cpuClears,lockedClears,asyncClears);
    if(profiling&&trial>0){
        if(!writeDiag(trial,t.frames))return error("diagnostic write",errno);
        if(!writeStages(trial,t.frames))return error("profile write",errno);
        double inside=0;
        for(int j=0;j<t.frames;j++)inside+=Vault::spans[j];
        if(inside>0){
            note("FRAME_TIME trial=%d frame_ms=%.4f outside_ms=%.4f frame_fps=%.4f",trial,inside,t.wall-inside,1000*t.frames/inside);
            if(diagnostic==PREP_ONLY)fprintf(summaryFile,"CPU preparation only, %.4f ms/frame. No draws or presents.\n",inside/t.frames);
            else fprintf(summaryFile,"Pass %d   %.2f fps through present   %.3f ms outside frames in total\n",trial,1000*t.frames/inside,t.wall-inside);
        }
    }
    if(trial>0&&!aborted&&t.frames==frames){
        if(diagnostic==PREP_ONLY)note("PREP trial=%d cpu_ms_per_frame=%.4f",trial,t.wall/t.frames);
        else score(t,trial);
    }
    if(trial>0&&!Vault::trace(c->id,trial,t.frames))return error("frame log",errno);
    if(fatal)return 0;
    if(trial!=-2)result(c,aborted?"ABORTED":status,trial,&t);
    return !aborted;
fail:
    recording=NULL;cpu=NULL;currentMaterial=NULL;waitFrame=NULL;endRender();free(upload);t.wall=nowMS()-start;result(c,"FAILED_API",trial,&t);return 0;
}
struct StateDomain {int id,count;unsigned cap1,cap2;};
static int inventoryStates(void)
{
    int accepted=0,rejected=0,omitted=0;
    static const StateDomain domains[]={
        {0,1,0,0},{1,1,0,0},{2,5,0,0},{3,1,0,0},{4,4,0,0},{5,2,0,0},{6,0,0,0},{7,3,0,0},{8,10,0,0},{9,7,0,0},{10,4,0,0},
        {11,8,0,0},{12,8,0,0},{13,0,0,0},{14,0,0,0},{15,0,0,0},{16,0,0,0},{17,2,1,0},{18,2,128,0},
        {19,8,8,0},{20,3,8,0},{21,0,8,0},{22,0,8,0},{23,0,512,0},{24,1,0,1},{25,0,0,1},{26,3,0,1},{27,16,0,1},
        {28,7,0,1},{29,2,0,1},{30,1,0,0},{31,2,0,4},{32,8,0,4},{33,8,0,4},{34,1,0,4},{35,2,0,0},{36,2,0,0}};
    int i,j;
    for(i=0;i<37;++i){const StateDomain *d=&domains[i];
        if((d->cap1 && !(dev.info.u32CIFCaps1&d->cap1))||(d->cap2 && !(dev.info.u32CIFCaps2&d->cap2))){note("STATE %02d %s SKIPPED capability absent",i,stateNames[i]);++omitted;continue;}
        if(!d->count){note("STATE %02d %s UNVERIFIED typed pointer/rectangle or resource binding; see drawing cases",i,stateNames[i]);++omitted;continue;}
        for(j=0;j<d->count;++j){unsigned v=(unsigned)j;C3D_EC ec;C3D_COLOR color;
            if(i==1)v=C3D_EV_VTCF;
            if(i==33 && j>=2 && j<=3)continue; /* reserved enum holes */
            if((i==11||i==12)&&j>=6 && !(dev.info.u32CIFCaps2&4))continue;
            if(i==2 && j==3 && !(dev.info.u32CIFCaps1&4))continue;
            if(i==2 && j==4 && !(dev.info.u32CIFCaps1&2))continue;
            if(!resetContext())return 0;
            if(i==0||i==3){SET_CIF_COLOR(color,32,64,128,255);ec=api.ContextSetState(dev.context,(C3D_ERSID)i,&color);}
            else ec=api.ContextSetState(dev.context,(C3D_ERSID)i,&v);
            note("STATE %02d %s value=%u ec=%u %s",i,stateNames[i],v,ec,ec?"FAILED":"ACCEPTED_UNVERIFIED");if(ec)++rejected;else ++accepted;
        }
        durable(logFile);if(!pump())return 0;
    }
    note("STATE_SUMMARY accepted_unverified_calls=%d rejected_calls=%d skipped_or_typed_ids=%d",accepted,rejected,omitted);
    note("EXPORT_CALL_COVERAGE palette_animate=UNVERIFIED load_object=UNVERIFIED render_switch=UNVERIFIED; export presence does not establish function behavior");
    return resetContext();
}
static int primitive(const Test *c)
{
    Test flat=*c;C3D_EC ec;int n=c->api==0?2:c->api==1?3:c->api==2?4:c->api==3?2:1;
    if(!clearColor(0x202020,0)||!bindTarget()||!baseState(&flat,NULL)||!val(C3D_ERS_PRIM_TYPE,c->api>4?1:c->api))return 0;
    quad(vertices,32,32,(float)width-32,(float)height-32,30000,0xc04020,255,1,1);
    /* Quad uses four corners, rectangle uses a diagonal pair. */
    if(c->api==3)vertices[1]=vertices[2];
    if(c->api==2){vertices[3]=vertices[5];}
    if(c->api==5){C3D_VTCF temp=vertices[2];vertices[2]=vertices[5];vertices[3]=temp;}
    if(c->api==6)vertices[3]=vertices[5];
    if(!beginRender())return 0;
    if(c->api==5)ec=api.RenderPrimStrip(vertices,4);
    else if(c->api==6){unsigned indices[6]={0,1,2,0,2,3};ec=api.RenderPrimMesh(vertexPointers,indices,6);}
    else ec=api.RenderPrimList(vertexPointers,n);
    if(ec){endRender();return error("primitive draw",ec);}if(!endRender()||!completion())return 0;
    DDSURFACEDESC d;if(!lockSurface(dev.back,&d))return 0;note("PRIMITIVE api=%d hash=%08X UNVERIFIED",c->api,hashPixels(&d));if(!savePPM(&d)){unlockSurface(dev.back);return 0;}
    if(!unlockSurface(dev.back)||!present(0))return 0;return 2;
}
static int pressure(const Test *c)
{
    Texture *pool=new Texture[128];Test ref=*c;int n=0,i,stopped=0,ok=1;double start=nowMS();
    if(!pool)return error("pressure CPU bookkeeping",0);ref.kind=TEXTURE;
    for(n=0;n<128 && pump();++n){checkpoint("pressure_allocate");if(!makeTexture(pool+n,&ref)){
            stopped=1;
            if(lastError!=DDERR_OUTOFVIDEOMEMORY&&lastError!=DDERR_OUTOFMEMORY&&lastError!=C3D_EC_MEMALLOCFAIL)ok=0;
            note("PRESSURE boundary_error=%08lX memory_error=%d",lastError,ok);break;
        }
        note("PRESSURE resident=%d bytes_each=%u allocated_each=%u",n+1,pool[n].bytes,pool[n].allocated);durable(logFile);
    }
    note("PRESSURE allocation_limit=%d reached_limit=%d elapsed_ms=%.3f ceiling=128",n,stopped,nowMS()-start);
    if(ok&&!aborted && n>0){checkpoint("pressure_draw_all_residents");
        for(i=0;i<n && pump();++i){int r=validate(&ref,pool+i);if(r!=1){ok=0;break;}}}
    checkpoint("pressure_release");if(!resetContext())ok=0;
    for(i=0;i<=n && i<128;++i)if(!releaseTexture(pool+i))ok=0;
    if(!fatal)delete[] pool; /* On unregister failure, keep backing through Term. */
    if(!ok||aborted||!n)return 0;
    Texture fresh;checkpoint("pressure_recovery");if(!makeTexture(&fresh,&ref)){releaseTexture(&fresh);return 0;}
    int r=validate(&ref,&fresh);if(!resetContext())r=0;if(!releaseTexture(&fresh))r=0;
    note("PRESSURE recovered_pixel_reference=%d",r);return r;
}
static int canRun(const Test *c,const char **reason)
{
    if(c->scene==2&&choice[FOG]&&!(dev.info.u32CIFCaps1&1)){*reason="fog cap absent";return 0;}
    if(c->depth && !(dev.info.u32CIFCaps1&8)){*reason="depth cap absent";return 0;}
    if(c->fog && !(dev.info.u32CIFCaps1&1)){*reason="fog cap absent";return 0;}
    if(c->tiled && !(dev.info.u32CIFCaps2&8)){*reason="tiling cap absent";return 0;}
    if(c->clamp && !(dev.info.u32CIFCaps2&2)){*reason="clamp cap absent";return 0;}
    if(c->dither>=0 && !(dev.info.u32CIFCaps1&128)){*reason="dither cap absent";return 0;}
    if(c->kind==PRIMITIVE && c->api==5 && !api.RenderPrimStrip){*reason="RenderPrimStrip export absent";return 0;}
    if(c->kind==PRIMITIVE && c->api==6 && !api.RenderPrimMesh){*reason="RenderPrimMesh export absent";return 0;}
    if(c->kind==PRIMITIVE && ((c->api==3&&!(dev.info.u32CIFCaps1&4))||(c->api==4&&!(dev.info.u32CIFCaps1&2)))){*reason="primitive cap absent";return 0;}
    if(c->format==20 && (!api.TexturePaletteCreate||!api.TexturePaletteDestroy)){*reason="palette exports absent";return 0;}
    return 1;
}
static int runCase(const Test *c)
{
    Texture a,b;Texture *texture=NULL;int r=2,trial,ok=1;const char *reason="";Test plain=*c;
    trialCount=0;currentID=c->id;checkpoint("case_start");printf("T%03d %s\n",c->id,c->name);fflush(stdout);
    if(!canRun(c,&reason)){note("SKIP reason=%s",reason);result(c,"SKIPPED",0,NULL);++skipped;checkpoint("case_done");return 1;}
    if(!resetContext()){fatal=1;result(c,"FAILED_API",0,NULL);++failures;return 0;}
    if(c->kind==STATES){r=inventoryStates()?2:0;goto done;}
    if(c->kind==PRIMITIVE){geometry(c,1);r=primitive(c);goto done;}
    if(c->kind==RECOVER){
        if(c->api==1){
            HRESULT lost=dev.back->lpVtbl->IsLost(dev.back);
            if(lost!=DD_OK&&lost!=DDERR_SURFACELOST){error("IsLost",lost);r=0;goto done;}
            if(lost!=DDERR_SURFACELOST){note("SKIP natural surface loss not observed; no loss injected");result(c,"SKIPPED",0,NULL);++skipped;checkpoint("case_done");return 1;}
            HRESULT hr=dev.front->lpVtbl->Restore(dev.front);if(hr!=DD_OK){error("restore front",hr);r=0;goto done;}
            if(dev.z){dev.zVerified=0;hr=dev.z->lpVtbl->Restore(dev.z);if(hr!=DD_OK){error("restore depth",hr);r=0;goto done;}}
        }
        if(!resetContext()){r=0;goto done;}plain.kind=DRAW;r=validate(&plain,NULL);goto done;
    }
    if(c->kind==PRESSURE){r=pressure(c);goto done;}
    checkpoint("texture_prepare");
    note("PARAM id=%d pattern=%d format=%d filter=%d mips=%d perspective=%d effects=%d motion=%d residents=%d switch_period=%d",c->id,c->pattern,c->format,c->filter,c->mips,c->perspective,c->effects,c->motion,c->residents,c->interval);
    if(c->residents){
        unsigned total=0;int i;
        if((limit&&estimate>limit)||(dev.info.u32TotalRAM&&required()>dev.info.u32TotalRAM)){
            r=error("memory budget exceeded",required());goto done;
        }
        if(!bindTarget()||!depthClear(1)){r=0;goto done;}
        if(sunVault()){
            DDBLTFX fx;memset(&fx,0,sizeof(fx));fx.dwSize=sizeof(fx);fx.dwFillDepth=65535;
            HRESULT hr=dev.z->lpVtbl->Blt(dev.z,NULL,NULL,NULL,DDBLT_DEPTHFILL|DDBLT_WAIT,&fx);
            useFill=hr==DD_OK;
            note("DEPTH_FILL probe=0x%08lX method=%s",hr,useFill?"DirectDraw":"CPU_fallback");
        }
        for(i=0;i<c->residents;++i){
            if(sunVault()&&i==c->residents-1){
                plain.pattern=27;plain.format=4;plain.size=sunSize();
            }else{
                plain.pattern=i%27;if(!active[plain.pattern])continue;
                plain.size=dims[plain.pattern];
            }
            if(!makeTexture(pool+i,&plain)){r=0;goto done;}
            total+=pool[i].allocated;
        }
        checkpoint("resident_readback");
        for(int x=0;x<c->residents;x++)if(pool[x].handle){
            Texture &item=pool[x];DDSURFACEDESC desc;
            if(!lockSurface(item.surface[0],&desc)){r=0;goto done;}
            int same=desc.lpSurface==item.map.apvLevels[0]&&!memcmp(desc.lpSurface,item.expected,item.bytes);
            if(!unlockSurface(item.surface[0])||!same){r=error("resident data mismatch",x);goto done;}
        }
        note("READBACK matched=%d",mapCount);
        DDCAPS mem;memset(&mem,0,sizeof(mem));mem.dwSize=sizeof(mem);
        if(dev.dd->lpVtbl->GetCaps(dev.dd,&mem,NULL)==DD_OK)note("RESIDENT total=%lu free=%lu",mem.dwVidMemTotal,mem.dwVidMemFree);
        texture=pool;allocated=total;note("WORKSET count=%d bytes=%u",mapCount,total);
        if(limit&&total>limit){r=error("allocation above budget",total);goto done;}
    }else if(c->kind==TEXTURE||c->kind==UPLOAD){if(!makeTexture(&a,c)){r=0;goto done;}texture=&a;
        if((c->switches==1 || c->id==224) && !makeTexture(&b,c)){r=0;goto done;}}
    if(!c->residents)note("WORKSET count=%d bytes=%u",(texture?1:0)+(b.handle?1:0),a.allocated+b.allocated);
    if(c->pattern>=0||c->gradient||c->residents||(captureAll&&c->id>=300)){
        checkpoint("workload_capture");
        if(captureAll&&!profiling){
            int saved=frames;frames=8;
            ok=bench(c,texture,b.handle?&b:NULL,-2,"CAPTURE");frames=saved;if(!ok){r=0;goto done;}
        }
    }else {checkpoint("pixel_validation");r=validate(c,texture);if(!r)goto done;if(c->id>=220||c->id==14||c->id==15)r=2;}
    if(diagnostic==REPLAY){checkpoint("cache_projection");if(!buildReplay(c)){r=0;goto done;}}
    checkpoint("benchmark");
    /* Warmup has identical work and is explicitly excluded from results. */
    {int saved=frames;frames=2;ok=bench(c,texture,b.handle?&b:NULL,-1,"WARMUP");frames=saved;}
    if(!ok){r=0;goto done;}
    for(trial=1;trial<=repeats && pump();++trial)if(!bench(c,texture,b.handle?&b:NULL,trial,r==1?"VERIFIED_SAMPLES":"API_OK_UNVERIFIED")){r=0;break;}
    // PPM writes can leave a large deferred disk flush in the measured loop.
    if(profiling&&captureAll&&ok&&!aborted&&!fatal&&c->scene==2){
        checkpoint("post_timing_capture");
        int saved=frames;frames=8;
        ok=bench(c,texture,b.handle?&b:NULL,-2,"CAPTURE");frames=saved;if(!ok)r=0;
    }
done:
    checkpoint("resource_release");
    if(!resetContext()){fatal=1;r=0;}
    for(int j=0;j<c->residents;++j){if(!releaseTexture(pool+j))r=0;else pool[j]=Texture();}
    if(!releaseTexture(&b))r=0;if(!releaseTexture(&a))r=0;
    if(aborted){result(c,"ABORTED",0,NULL);checkpoint("aborted");return 0;}
    if(!r){result(c,"FAILED",0,NULL);++failures;}
    else {result(c,r==1?"VERIFIED_SAMPLES":"API_OK_UNVERIFIED",0,NULL);if(r==1)++verified;else ++unverified;}
    checkpoint("case_done");return !fatal;
}
static int startLogs(void)
{
    SYSTEMTIME tm;char path[MAX_PATH];int n;FILE *last;
    CreateDirectoryA("LOGS",NULL);GetLocalTime(&tm);
    for(n=0;n<100;++n){sprintf(runDir,"LOGS\\%04u%02u%02u-%02u%02u%02u-%02d",tm.wYear,tm.wMonth,tm.wDay,tm.wHour,tm.wMinute,tm.wSecond,n);if(CreateDirectoryA(runDir,NULL))break;}
    if(n==100)return 0;sprintf(path,"%s\\RUN.LOG",runDir);logFile=fopen(path,"w");sprintf(path,"%s\\RESULTS.CSV",runDir);csv=fopen(path,"w");
    sprintf(path,"%s\\SUMMARY.TXT",runDir);summaryFile=fopen(path,"w");
    if(!logFile||!csv||!summaryFile)return 0;
    fprintf(summaryFile,"CIFPROBE " VERSION " - Flight timing includes presentation and driver waits.\nCompleted excludes presentation. No GPU-only timings. Review visuals separately.\nCompare same card/driver and workload at each resolution. Warmup excluded.\n\n");
    last=fopen("LASTRUN.TXT","w");if(!last)return 0;fprintf(last,"%s\n",runDir);durable(last);fclose(last);
    fprintf(csv,"id,name,status,trial,width,height,frames,mean_triangles_rounded,max_batch_vertices,clear_ms,setup_ms,begin_ms,submit_ms,end_ms,sync_ms,present_ms,upload_ms,completed_ms,wall_ms\n");durable(csv);
    return 1;
}
static void machineInfo(int argc,char **argv)
{
    OSVERSIONINFOA os;SYSTEM_INFO si;MEMORYSTATUS mem;HKEY key;char cpu[256];DWORD bytes=sizeof(cpu),type;
    memset(&os,0,sizeof(os));os.dwOSVersionInfoSize=sizeof(os);GetVersionExA(&os);GetSystemInfo(&si);mem.dwLength=sizeof(mem);GlobalMemoryStatus(&mem);
    note("CIFPROBE version=%s build=VC6_SP6_x86_MT_G5 build_id=%s",VERSION,PROBE_BUILD_ID);
#ifdef PROBE_MOCK
    note("ENVIRONMENT=HOST_MOCK NOT_HARDWARE NO_PERFORMANCE_CONCLUSIONS");
#else
    note("ENVIRONMENT=USER_MACHINE provenance must be identified by tester (physical/emulated)");
#endif
    note("OS %lu.%lu build=%lu platform=%lu service=%s",os.dwMajorVersion,os.dwMinorVersion,os.dwBuildNumber,os.dwPlatformId,os.szCSDVersion);
    note("CPU architecture=%u level=%u revision=%u processors=%lu RAM_total=%lu RAM_free=%lu",si.wProcessorArchitecture,si.wProcessorLevel,si.wProcessorRevision,si.dwNumberOfProcessors,mem.dwTotalPhys,mem.dwAvailPhys);
    if(RegOpenKeyExA(HKEY_LOCAL_MACHINE,"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",0,KEY_READ,&key)==ERROR_SUCCESS){
        if(RegQueryValueExA(key,"ProcessorNameString",NULL,&type,(BYTE*)cpu,&bytes)==ERROR_SUCCESS){cpu[sizeof(cpu)-1]=0;note("CPU_NAME %s",cpu);}RegCloseKey(key);}
    note("REQUEST width=%d height=%d bpp=16 frames=%d repeats=%d",width,height,frames,repeats);
    int i;for(i=0;i<argc;++i)note("ARG %d %s",i,argv[i]);
    note("PRESENTATION all_timed_cases=%d dedicated_present_cases=14,15",presentAll);
    note("TIMER QPC_frequency=%.0f fallback=%s",(double)frequency.QuadPart,frequency.QuadPart?"none":"GetTickCount coarse results");
    note("TIMINGS CPU elapsed including driver waits; sync=blocking backbuffer lock+sample+unlock; stage sums exclude present; wall includes pump/heartbeat; no GPU timestamps");
    note("VISUAL review required. Use --capture for 8 PPM views per case.");
}
#include "panel.h"
static void usage(void){
    puts("Solstice Benchmark Edition. No arguments opens setup. Use --go for defaults.");
    for(int i=0;i<ROWS;i++){
        printf("%s",menu[i].flag);
        for(int j=0;menu[i].items[j]&&(i||j<3);j++)printf(" %s",menu[i].items[j]);
        puts("");
    }
    puts("--batch 48 192 768 1536");
    puts("--profile");
    puts("--diag off sync material cpu prepare flat opaque noz nopvs live tl mesh earlysky");
    puts("--target 20 30");
    puts("--zclear async lock");

    puts("--range classic extended");
    puts("--scene vault city sky deep jungle");
    puts("--frames 30..10000 --repeats 1..20 --capture --plan --demo (use --diag replay with --frames 72)");
}
int main(int argc,char **argv)
{
    int i,dry=0;unsigned oldControl=_controlfp(0,0);WNDCLASSA wc;DWORD style;
    extended=1;makeCases();preset(0);interactive=argc==1;
    for(i=1;i<argc;++i){int *out=NULL,lo=0,hi=100000;
        if(!strcmp(argv[i],"--target")){
            if(++i>=argc||!parseNumber(argv[i],20,30,&adaptive)||(adaptive!=20&&adaptive!=30))return 2;
            continue;
        }
        if(!strcmp(argv[i],"--zclear")){
            if(++i>=argc)return 2;
            if(!stricmp(argv[i],"async"))syncZClear=0;
            else if(!stricmp(argv[i],"lock"))syncZClear=1;
            else return 2;
            continue;
        }
        if(!strcmp(argv[i],"--batch")){
            if(++i==argc||!parseNumber(argv[i],48,1536,&batchSize)||
               (batchSize!=48&&batchSize!=192&&batchSize!=768&&batchSize!=1536))return 2;
            continue;
        }
        if(!strcmp(argv[i],"--diag")){
            if(++i==argc)return 2;
            for(diagnostic=0;diagNames[diagnostic]&&stricmp(argv[i],diagNames[diagnostic]);diagnostic++);
            if(!diagNames[diagnostic])return 2;
            continue;
        }
        if(!strcmp(argv[i],"--profile")){profiling=1;continue;}
        if(!strcmp(argv[i],"--range")){
            if(++i>=argc)return 2;
            if(!stricmp(argv[i],"extended"))extended=1;
            else if(!stricmp(argv[i],"classic"))extended=0;
            else return 2;
            continue;
        }
        if(!strcmp(argv[i],"--scene")){
            if(++i>=argc)return 2;
            for(city=0;city<5&&stricmp(argv[i],flightNames[city]);city++);
            if(city>=5)return 2;
            continue;
        }
        if(!strcmp(argv[i],"--go"))continue;
        if(!strcmp(argv[i],"--demo")){autoShow=1;continue;}
        int k;for(k=0;k<ROWS;k++)if(!strcmp(argv[i],menu[k].flag))break;
        if(k<ROWS){
            if(++i>=argc)return 2;
            int j;for(j=0;menu[k].items[j]&&stricmp(argv[i],menu[k].items[j]);j++);
            if(!menu[k].items[j]||!change(k,j))return 2;
            continue;
        }
        if(!strcmp(argv[i],"--help")||!strcmp(argv[i],"/?")){usage();return 0;}
        if(!strcmp(argv[i],"--plan")){dry=1;continue;}
        if(!strcmp(argv[i],"--stress")){choice[LOOP]=2;continue;}
        if(!strcmp(argv[i],"--capture")){captureAll=1;continue;}
        if(!strcmp(argv[i],"--frames")){out=&frames;lo=1;hi=10000;}
        if(!strcmp(argv[i],"--repeats")){out=&repeats;lo=1;hi=20;}
        if(!out || i+1==argc || !parseNumber(argv[++i],lo,hi,out)){fputs("Invalid option/value. Use --help.\n",stderr);return 2;}
    }
    if(frames<30)return 2;
    if(sunVault()&&choice[LIGHTS]!=3){fputs("Sun Vault uses nine baked lights.\n",stderr);return 2;}
    normalizeScene();
    if(!batchSize)batchSize=768;
    if(interactive)profiling=1;
    if((diagnostic==REPLAY&&frames!=72)||(diagnostic==PREP_ONLY&&captureAll)||(diagnostic&&adaptive))return 2;
    if((diagnostic==NO_PVS||diagnostic==LIVE||diagnostic==EARLY_SKY||diagnostic==REPLAY)&&!sunVault())return 2;
    if((diagnostic==NO_PVS||diagnostic==REPLAY)&&(choice[GEOM]!=2||(frames!=630&&frames!=72)))return 2;
    if((interactive||autoShow)&&!panel(0))return 0;
    if(diagnostic)profiling=1;
    plan();presentAll=1;
    if(dry){
        printf("%dx%d maps=%d local=%u total=%u passes=%d\n",width,height,mapCount,estimate,required(),choice[LOOP]?choice[LOOP]==1?3:10:repeats);
        return limit&&estimate>limit?1:0;
    }
    if(!QueryPerformanceFrequency(&frequency))frequency.QuadPart=0;
    if(!startLogs()){fputs("Cannot create committed logs in current directory.\n",stderr);return 1;}configure(cases);machineInfo(argc,argv);checkpoint("startup");
    note("OPTION --diag %s",diagNames[diagnostic]);
    note("ROUTE_MODE %s",sunVault()&&choice[GEOM]==2&&(frames==72||frames==630)&&diagnostic!=LIVE?"indexed":"live");

    if(diagnostic){
        fprintf(summaryFile,"DIAGNOSTIC %s - instrumented timings only. Exclude from benchmark ranking.\n",diagNames[diagnostic]);
        if(diagnostic==MATERIALS){
            bindingLimit=frames*48;
            bindings=(Binding*)calloc(bindingLimit,sizeof(Binding));
            if(!bindings){error("draw records",errno);fatal=1;goto cleanup;}
        }
        if(diagnostic==SYNC_PASS)waitRows=(WaitRow*)calloc(4*frames,sizeof(WaitRow));
        if(diagnostic==CPU_PARTS)cpuRows=(CpuRow*)calloc(frames,sizeof(CpuRow));
        if((diagnostic==SYNC_PASS&&!waitRows)||(diagnostic==CPU_PARTS&&!cpuRows)){
            error("diagnostic memory",errno);fatal=1;goto cleanup;
        }
        if(diagnostic==CPU_PARTS){
            useTSC=testCycles();
            note("CPU_CLOCK method=%s",useTSC?"TSC_scaled_to_QPC":"QPC_fallback");
        }
        double origin=nowMS(),ts=origin;
        for(int tick=0;tick<4096;tick++)ts=nowMS();
        note("CLOCK_DIAGNOSTIC mean_read_us=%.6f",(ts-origin)*1000/4096);
    }
    _controlfp(_PC_53|_RC_NEAR,_MCW_PC|_MCW_RC);
#ifndef ROUTE_COMPILER
    if(sunVault()&&!Vault::loadRoute()){fatal=1;goto cleanup;}
#endif
    memset(&wc,0,sizeof(wc));wc.lpfnWndProc=events;wc.hInstance=GetModuleHandleA(NULL);wc.lpszClassName="CIFHardwareProbe";
    if(!RegisterClassA(&wc)){error("RegisterClass",GetLastError());fatal=1;goto cleanup;}
    #ifdef PROBE_MOCK
    style=WS_POPUP;
#else
    style=WS_POPUP|WS_VISIBLE;
#endif
    window=CreateWindowA(wc.lpszClassName,"Solstice Benchmark - Escape to stop",style,0,0,width,height,NULL,NULL,wc.hInstance,NULL);
    if(!window){error("CreateWindow",GetLastError());fatal=1;goto cleanup;}if(IsWindowVisible(window)){SetForegroundWindow(window);SetFocus(window);ShowCursor(FALSE);}
    checkpoint("device_open");if(!openDevice()){fatal=1;goto cleanup;}
    note("RUN single workload ESC_ABORT_SUPPORTED between calls only");
    if(pump())runCase(cases);
cleanup:
    checkpoint("device_close");closeDevice();if(window){if(IsWindowVisible(window))ShowCursor(TRUE);DestroyWindow(window);window=NULL;}
    free(bindings);free(waitRows);free(cpuRows);
    for(i=0;i<72;i++)free(replay[i].v);
    _controlfp(oldControl,_MCW_PC|_MCW_RC);
    note("SUMMARY verified_samples=%d api_ok_unverified=%d failed=%d skipped=%d aborted=%d fatal=%d",verified,unverified,failures,skipped,aborted,fatal);
    if(!fatal&&!aborted)checkpoint("run_done");else checkpoint(aborted?"aborted":"fatal");
    durable(logFile);durable(csv);if(logFile)fclose(logFile);if(csv)fclose(csv);if(summaryFile)fclose(summaryFile);
    printf("Logs: %s\nVerified samples=%d API-only=%d Failed=%d Skipped=%d\n",runDir,verified,unverified,failures,skipped);
    if(!aborted&&(interactive||autoShow))panel(1);
    if(fatal||failures||skipped)return 1;
    if(aborted)return 3;
    return adaptive&&elapsedTotal>0&&1000.*measured/elapsedTotal<adaptive?4:0;
}
