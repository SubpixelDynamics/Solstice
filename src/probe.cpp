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

#define VERSION "solbench-1.5"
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
struct StageRow {double ms[12];int calls,states,culled;};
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
    C3D_HRC context;C3D_3DCIFINFO info;int exclusive,mode,initialized,active,zAttached;
    int displayFormat;unsigned pitch,zPitch;void *drawPtr,*zPtr;
} dev;
static int useFill,zVerified;
static int state(C3D_ERSID id,void *data)
{
    if(recording)recording->states++;
    int measure=recording&&diagnostic==MATERIALS;
    double before=measure?nowMS():0.;
    C3D_EC ec=api.ContextSetState(dev.context,id,data);
    if(measure){
        double elapsed=nowMS()-before;
        stateRows[id].calls++;stateRows[id].elapsed+=elapsed;
        if(currentMaterial&&id==C3D_ERS_TMAP_SELECT){
            currentMaterial->selections++;currentMaterial->select+=elapsed;
        }
    }
    return ec?error(stateNames[id],ec):1;
}
static int val(C3D_ERSID id,unsigned v) {return state(id,&v);}
static int endRender(void)
{
    if(!dev.active)return 1;dev.active=0;C3D_EC ec=api.RenderEnd();return ec?error("RenderEnd",ec):1;
}
static int resetContext(void)
{
    if(!endRender())return 0;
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
    if(dev.dd)dev.dd->lpVtbl->Release(dev.dd);memset(&dev,0,sizeof(dev));zVerified=0;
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
static int depthClear(int method)
{
    DDSURFACEDESC d;DDBLTFX fx;HRESULT hr;unsigned bytes;
    if(!dev.z){
        memset(&d,0,sizeof(d));d.dwSize=sizeof(d);d.dwFlags=DDSD_CAPS|DDSD_WIDTH|DDSD_HEIGHT|DDSD_ZBUFFERBITDEPTH;
        d.dwWidth=width;d.dwHeight=height;d.dwZBufferBitDepth=16;d.ddsCaps.dwCaps=DDSCAPS_ZBUFFER|DDSCAPS_VIDEOMEMORY;
        DD(dev.dd->lpVtbl->CreateSurface(dev.dd,&d,&dev.z,NULL));
        DD(dev.back->lpVtbl->AddAttachedSurface(dev.back,dev.z));dev.zAttached=1;zVerified=0;
    }
    if(method==2){
        memset(&fx,0,sizeof(fx));fx.dwSize=sizeof(fx);fx.dwFillDepth=65535;
        hr=dev.z->lpVtbl->Blt(dev.z,NULL,NULL,NULL,DDBLT_DEPTHFILL|DDBLT_WAIT,&fx);
        if(hr!=DD_OK)return error("depth DDraw fill (no fallback)",hr);
        if(zVerified&&dev.zPtr&&dev.zPitch==dev.pitch)
            return state(C3D_ERS_SURF_Z_PTR,&dev.zPtr)&&val(C3D_ERS_SURF_Z_PITCH,dev.pitch);
    }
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
        else zVerified=1;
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
static int present(int blit)
{
    if(blit){DD(dev.front->lpVtbl->Blt(dev.front,NULL,dev.back,NULL,DDBLT_WAIT,NULL));}
    else {DD(dev.front->lpVtbl->Flip(dev.front,NULL,DDFLIP_WAIT));}return 1;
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
    loaded=1;return 1;
}
// Optional RGB565 derivatives. Build the chain before timing and keep
// the source bytes for the same residency readback as the original bank.
static BYTE derived[2][175000];
static const WORD *rgbLevel(int m,int size){
    const BYTE *p=bank+rgbOffset[m];
    for(int n=original[m];n>size;n/=2)p+=levelBytes(n,0);
    return (const WORD*)p;
}
static int sat(int x,int limit){return x<limit?x:limit;}
static const BYTE *derive(int index,int size,int levels){
    BYTE *dest=derived[index-27];
    int sun=index==27;
    int light=lightCount?5%lightCount:0;
    for(int l=0;l<levels;l++,size/=2){
        const WORD *a=rgbLevel(sun?6:2,size),*b=rgbLevel(light?14+light:13,size);
        WORD *out=(WORD*)dest;
        for(int j=0;j<size*size;j++){
            int r=a[j]>>11,g=(a[j]>>5)&63,blue=a[j]&31;
            if(sun){r*=5;g=g*5*250/255;blue=blue*5*196/255;}
            else{
                r=(r*(b[j]>>11)*2+15)/31;g=(g*((b[j]>>5)&63)*2+31)/63;
                blue=(blue*(b[j]&31)*2+15)/31;
            }
            out[j]=(WORD)((sat(r,31)<<11)|(sat(g,63)<<5)|sat(blue,31));
        }
        dest+=levelBytes(size,0);
    }
    return derived[index-27];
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
        if(index>28||vq||total>sizeof(derived[0])){free(data);free(linear);return error("derived texture extent",total);}
        p=derive(index,w,t->levels);
    }else{
    p=bank+(vq?vqOffset[index]:rgbOffset[index]);
    if(vq){memcpy(t->book,p,2048);p+=2048;}
    for(int n=original[index];n>c->size;n/=2)p+=levelBytes(n,vq);
    if(p+total>bank+sizeof(bank)){free(data);free(linear);return error("bank extent",total);}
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
    if(!val(C3D_ERS_VERTEX_TYPE,c->id>=630&&c->id<=638?C3D_EV_TLVERTEX:C3D_EV_VTCF)||!val(C3D_ERS_PRIM_TYPE,C3D_EPRIM_TRI)||!val(C3D_ERS_SHADE_MODE,C3D_ESH_SMOOTH)||
       !val(C3D_ERS_TMAP_EN,t!=NULL)||!val(C3D_ERS_ALPHA_SRC,C3D_EASRC_ONE)||!val(C3D_ERS_ALPHA_DST,C3D_EADST_ZERO)||
       !val(C3D_ERS_Z_MODE,c->depth?C3D_EZMODE_TESTON_WRITEZ:C3D_EZMODE_OFF))return 0;
    if(c->depth && !val(C3D_ERS_Z_CMP_FNC,C3D_EZCMP_LEQUAL))return 0;
    if(dev.info.u32CIFCaps1&C3D_CAPS1_FOG){if(!state(C3D_ERS_FG_CLR,&fog)||!val(C3D_ERS_FOG_EN,c->id==616||c->id==617))return 0;}
    if(c->dither>=0 && !val(C3D_ERS_DITHER_EN,c->dither))return 0;
    if(t && (!state(C3D_ERS_TMAP_SELECT,&t->handle)||!val(C3D_ERS_TMAP_FILTER,c->filter)||!val(C3D_ERS_TMAP_LIGHT,c->light)||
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
static int submit(int offset,int count,int drawAPI=0)
{
    if(recording)recording->calls++;
    double stamp=currentMaterial?nowMS():0.;
    C3D_EC ec;
    if(drawAPI==1 && api.RenderPrimStrip)ec=api.RenderPrimStrip(vertices+offset,count);
    else if(drawAPI==2 && api.RenderPrimMesh)ec=api.RenderPrimMesh(vertexPointers+offset,meshIndices,count);
    else ec=api.RenderPrimList(vertexPointers+offset,count);
    if(currentMaterial)measureDraw(vertexPointers+offset,count,nowMS()-stamp);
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
    fprintf(csv,"%d,%s,%s,%d,%d,%d,%d,%d,%d,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",c->id,c->name,status,trial,width,height,t->frames,t->frames?(t->triSum+t->frames/2)/t->frames:0,c->batch,t->clear,t->setup,t->begin,t->submit,t->end,t->sync,t->present,t->upload,completed,t->wall);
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
static int mirror,rich,count[28],realCount[28],overflow,tris;
static C3D_VTCF list[28][12288];
static double spans[10000];
static int loads[10000];
static float waterX0,waterY0,waterX1,waterY1;
static int waterVisible;
static C3D_HTX boundTex;
static float cosTab[257];
static int cosReady;
static void initCos(){
    if(cosReady)return;
    for(int i=0;i<=256;++i)cosTab[i]=(float)cos((float)i*(2.0f*pi/256.0f));
    cosReady=1;
}
static inline float fastCos(float a){
    float f=a*(256.0f/(2.0f*pi));
    int i=(int)floor((double)f);
    float t=f-(float)i;
    int idx=i&255;
    return cosTab[idx]+(cosTab[idx+1]-cosTab[idx])*t;
}
static int bindTex(C3D_HTX h){
    if(h==boundTex)return 1;
    boundTex=h;
    return state(C3D_ERS_TMAP_SELECT,&h);
}
struct Point{V p;float u,v;};
static float plane(const V &p,int side){
    switch(side){case 0:return p.z-.55f;case 1:return p.z*320-p.x*382;
    case 2:return p.z*320+p.x*382;case 3:return p.z*240-p.y*382;default:return p.z*240+p.y*382;}
}
static V camera(V a){
    if(mirror)a.y=-a.y;
    V p=a-eye;
    return V(R.x*p.x+R.y*p.y+R.z*p.z,U.x*p.x+U.y*p.y+U.z*p.z,F.x*p.x+F.y*p.y+F.z*p.z);
}
static float clamp(float a){return a<0?0:a>1?1:a;}
// Distances for ornaments use the entire group, not the individual triangles.
static float reach(float distance,float start,float end){
    float v=clamp((end-distance)/(end-start));
    return v*v*(3-2*v);
}
static unsigned dimRGB(unsigned col,float amount){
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
// Only solid, previously emitted real-world convex polygons may hide later faces.
// Combine exact camera-space plane blockers with a conservative 64x48 L1 Hi-Z grid
// (Greene 1993) to reject hidden faces without false culling.
struct Blocker { int nv; float x[8],y[8],c[8],farZ,nx,ny,nz,nd; };
static Blocker blocks[16];
static int blockCount,culled;
static const int HZW=64,HZH=48;
static float hiz[HZH][HZW],cellW,cellH;
static void clearOcc(){
    blockCount=culled=0;
    cellW=(float)width/(float)HZW;cellH=(float)height/(float)HZH;
    for(int y=0;y<HZH;++y)for(int x=0;x<HZW;++x)hiz[y][x]=65535.0f;
}
static int hizOccluded(const C3D_VTCF *v,int n){
    float nearZ=v[0].z,minX=v[0].x,maxX=v[0].x,minY=v[0].y,maxY=v[0].y;
    int i;
    for(i=1;i<n;++i){
        if(v[i].z<nearZ)nearZ=v[i].z;
        if(v[i].x<minX)minX=v[i].x;if(v[i].x>maxX)maxX=v[i].x;
        if(v[i].y<minY)minY=v[i].y;if(v[i].y>maxY)maxY=v[i].y;
    }
    int cx0=(int)floor((double)((minX-1.0f)/cellW));
    int cx1=(int)floor((double)((maxX+1.0f)/cellW));
    int cy0=(int)floor((double)((minY-1.0f)/cellH));
    int cy1=(int)floor((double)((maxY+1.0f)/cellH));
    if(cx0<0)cx0=0;if(cx1>=HZW)cx1=HZW-1;
    if(cy0<0)cy0=0;if(cy1>=HZH)cy1=HZH-1;
    for(int cy=cy0;cy<=cy1;++cy)for(int cx=cx0;cx<=cx1;++cx)
        if(nearZ<=hiz[cy][cx]+4.0f)return 0;
    return 1;
}
static void hizInsert(const C3D_VTCF *v,int n){
    float area2=0.0f;
    int h,i,e;
    for(h=0;h<n;++h){int hn=(h+1)%n;area2+=v[h].x*v[hn].y-v[h].y*v[hn].x;}
    if((float)fabs((double)area2)<(float)(width*height)*0.006f)return;
    int bestI=1,bestJ=2;float bestA=0.0f;
    for(i=2;i<n;++i){
        float a=(float)fabs((double)((v[i-1].x-v[0].x)*(v[i].y-v[0].y)-(v[i-1].y-v[0].y)*(v[i].x-v[0].x)));
        if(a>bestA){bestA=a;bestI=i-1;bestJ=i;}
    }
    if(bestA<400.0f)return;
    float ax=v[bestI].x-v[0].x,ay=v[bestI].y-v[0].y,az=v[bestI].z-v[0].z;
    float bx=v[bestJ].x-v[0].x,by=v[bestJ].y-v[0].y,bz=v[bestJ].z-v[0].z;
    float det=ax*by-ay*bx;
    if((float)fabs((double)det)<1e-2f)return;
    float invD=1.0f/det;
    float dzdx=(az*by-ay*bz)*invD,dzdy=(ax*bz-az*bx)*invD;
    float z0=v[0].z-dzdx*v[0].x-dzdy*v[0].y;
    float polyFarZ=v[0].z;
    for(i=1;i<n;++i)if(v[i].z>polyFarZ)polyFarZ=v[i].z;
    float sign=area2>0.0f?1.0f:-1.0f;
    float ex[12],ey[12],ec[12];
    float minX=(float)width,maxX=0.0f,minY=(float)height,maxY=0.0f;
    for(e=0;e<n;++e){
        if(v[e].x<minX)minX=v[e].x;if(v[e].x>maxX)maxX=v[e].x;
        if(v[e].y<minY)minY=v[e].y;if(v[e].y>maxY)maxY=v[e].y;
        int en=(e+1)%n;
        float nx=sign*(v[e].y-v[en].y),ny=sign*(v[en].x-v[e].x);
        float len=(float)sqrt((double)(nx*nx+ny*ny));
        if(len<1e-4f){ex[e]=ey[e]=0.0f;ec[e]=-1e9f;continue;}
        nx/=len;ny/=len;ex[e]=nx;ey[e]=ny;
        ec[e]=nx*v[e].x+ny*v[e].y+0.5f*cellW*(float)fabs((double)nx)+0.5f*cellH*(float)fabs((double)ny)+1.5f;
    }
    int cx0=(int)(minX/cellW),cx1=(int)(maxX/cellW),cy0=(int)(minY/cellH),cy1=(int)(maxY/cellH);
    if(cx0<0)cx0=0;if(cx1>=HZW)cx1=HZW-1;
    if(cy0<0)cy0=0;if(cy1>=HZH)cy1=HZH-1;
    float halfZ=0.5f*cellW*(float)fabs((double)dzdx)+0.5f*cellH*(float)fabs((double)dzdy)+8.0f;
    for(int cy=cy0;cy<=cy1;++cy){
        float py=((float)cy+0.5f)*cellH;
        for(int cx=cx0;cx<=cx1;++cx){
            float px=((float)cx+0.5f)*cellW;
            float cellMaxZ=z0+dzdx*px+dzdy*py+halfZ;
            if(cellMaxZ>polyFarZ+8.0f)cellMaxZ=polyFarZ+8.0f;
            if(cellMaxZ>=hiz[cy][cx])continue;
            int inside=1;
            for(e=0;e<n;++e)if(ex[e]*px+ey[e]*py<ec[e]){inside=0;break;}
            if(inside)hiz[cy][cx]=cellMaxZ;
        }
    }
}
static int hidden(const C3D_VTCF *v,const Point *q,int n,int m){
    float nearZ=v[0].z,farZ=nearZ;
    int j,k,i,p,h,e;
    for(j=1;j<n;++j){if(v[j].z<nearZ)nearZ=v[j].z;if(v[j].z>farZ)farZ=v[j].z;}
    for(k=0;k<blockCount;++k){
        const Blocker &b=blocks[k];
        int behind=nearZ>b.farZ+4.0f;
        if(!behind){
            behind=1;
            for(p=0;p<n;++p){
                if(b.nx*q[p].p.x+b.ny*q[p].p.y+b.nz*q[p].p.z+b.nd>=-0.05f){behind=0;break;}
            }
        }
        if(!behind)continue;
        int inside=1;
        for(i=0;i<b.nv&&inside;++i)for(p=0;p<n;++p)
            if(b.x[i]*v[p].x+b.y[i]*v[p].y<=b.c[i]){inside=0;break;}
        if(inside){culled++;return 1;}
    }
    if(hizOccluded(v,n)){culled++;return 1;}
    if(m>0&&m<=11&&m!=5&&m!=6&&m!=8){
        if(m!=1)hizInsert(v,n);
        if(blockCount<16&&n>=3&&n<=8){
            float a=0.0f;
            for(h=0;h<n;++h){int hn=(h+1)%n;a+=v[h].x*v[hn].y-v[h].y*v[hn].x;}
            if((float)fabs((double)a)>(float)(width*height)*0.03f){
                V e1=q[1].p-q[0].p,e2=q[2].p-q[0].p;
                V nm(e1.y*e2.z-e1.z*e2.y,e1.z*e2.x-e1.x*e2.z,e1.x*e2.y-e1.y*e2.x);
                float len=(float)sqrt((double)(nm.x*nm.x+nm.y*nm.y+nm.z*nm.z));
                if(len>1e-4f){
                    nm=nm*(1.0f/len);
                    float nd=-(nm.x*q[0].p.x+nm.y*q[0].p.y+nm.z*q[0].p.z);
                    if(nd<0.0f){nm=nm*-1.0f;nd=-nd;}
                    Blocker &b=blocks[blockCount++];float sign=a>0.0f?1.0f:-1.0f;
                    b.nv=n;b.farZ=farZ;b.nx=nm.x;b.ny=nm.y;b.nz=nm.z;b.nd=nd;
                    for(e=0;e<n;++e){
                        int en=(e+1)%n;
                        b.x[e]=sign*(v[e].y-v[en].y);
                        b.y[e]=sign*(v[en].x-v[e].x);
                        b.c[e]=b.x[e]*v[e].x+b.y[e]*v[e].y+1.5f*(float)(fabs((double)b.x[e])+fabs((double)b.y[e]));
                    }
                }
            }
        }
    }
    return 0;
}
static inline void project(C3D_VTCF &v,V p,float w,const Point &q){
        v.x=width*clamp(.5f+(382.0f/640)*p.x*w);v.y=height*clamp(.5f-(382.0f/480)*p.y*w);
        v.z=63500-34500*w;v.w=.5f*w;v.s=q.u*v.w;v.t=q.v*v.w;
}
static float emission=1;
static void face(int m,V a,V b,V c,V d,unsigned col=0xffffff,float us=1,float vs=1,float du=0,float dv=0){
    FaceClock timer;
    if(extended&&(m==6||m==13||m==26)&&emission<1){
        col=dimRGB(col,emission);if(!col)return;
    }
    Point tmp[2][12],*q=tmp[0];int n=4,i;
    q[0].p=camera(a);q[1].p=camera(b);q[2].p=camera(c);q[3].p=camera(d);
    if(cpu)cpuPart(2);
    if(q[0].p.z<.55f&&q[1].p.z<.55f&&q[2].p.z<.55f&&q[3].p.z<.55f)return;
    q[0].u=q[3].u=du;q[1].u=q[2].u=du+us;
    q[0].v=q[1].v=dv;q[2].v=q[3].v=dv+vs;
    // Collapse degenerate quad triangles (spires, crystals, lily pads) before clipping.
    if(a.x==b.x&&a.y==b.y&&a.z==b.z){q[1]=q[2];q[2]=q[3];n=3;}
    else if(extended&&city==4&&m==3&&a.x==d.x&&a.y==d.y&&a.z==d.z)n=3;
    int allOut=31,anyOut=0,s;
    for(i=0;i<n;++i){
        int code=0;
        for(s=0;s<5;++s)if(plane(q[i].p,s)<0.0f)code|=1<<s;
        allOut&=code;anyOut|=code;
    }
    if(allOut)return;
    if(anyOut)for(s=0;s<5;++s){
        float distances[12];int inside=0;
        for(i=0;i<n;++i){distances[i]=plane(q[i].p,s);if(distances[i]>=0)inside++;}
        if(!inside)return;if(inside==n)continue;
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
    if(cpu)cpuPart(5);
    // Derive the second set of texture coordinates from the original face,
    // independent of its base material tiling. Preserve the exact depth.
    int lm=0;
    float lu=0,lv=0,ls=1,lt=1;
    if(city){
        if(m==9||m==3)lm=15+((int)fabs(a.z*.1f)+int(a.x>0)*3)%9;
    }else if(m==3&&a.y<.12f&&us==2){
        lm=a.x<0?23:15;
        lv=(a.z+14)/72;lt=4.0f/72;
    }else if((m==3||m==4)&&a.y>5.7f&&a.y<11.8f&&us==1){
        lm=16;
        lu=(float)atan2(a.y-5.8f,a.x)/pi;
        if(lu<0)lu=0;
        static const int arcs[]={5,9,14,28};ls=1.0f/arcs[choice[GEOM]];
    }else if(m==4)lm=us==2?17:18;
    else if(m==2)lm=19;
    else if(m==9)lm=20;
    else if(m==8){lm=21;lu=du;ls=us;}
    else if(m==3)lm=22;
    if(mirror||!lightCount)lm=0;
    // Slot 11 is used only by the title page, never by world geometry.
    if((tune&BAKE)&&lm==19&&us==1&&vs==1&&du==0&&dv==0){m=11;lm=0;}
    if(count[m]+3*(n-2)>12288){overflow=1;return;}
    if(lm&&count[lm]+3*(n-2)>12288){overflow=1;return;}
    C3D_VTCF proj[12];
    if(cpu){
        cpuPart(3);
        for(int h=0;h<n;h++)project(proj[h],q[h].p,1/q[h].p.z,q[h]);
        cpuPart(4);
    }
    float bminX=(float)width,bmaxX=0.0f,bminY=(float)height,bmaxY=0.0f;
    for(i=0;i<n;++i){
        C3D_VTCF &v=proj[i];V p=q[i].p;float w=1/p.z;
        if(!cpu)project(v,p,w,q[i]);
        if(mirror&&!city){
            if(v.x<bminX)bminX=v.x;if(v.x>bmaxX)bmaxX=v.x;
            if(v.y<bminY)bminY=v.y;if(v.y>bmaxY)bmaxY=v.y;
        }
        float fade=.74f*clamp((p.z-12)/55);
        v.r=((col>>16)&255)*(mirror?.47f:1.0f);v.g=((col>>8)&255)*(mirror?.65f:1.0f);v.b=(col&255)*(mirror?.81f:1.0f);
        if(!city&&m!=6&&m!=7&&m!=10&&m!=5&&m!=13&&m!=26&&m!=24&&m!=27){
            float nearZ=eye.z+F.z*p.z+R.z*p.x+U.z*p.y;
            float sunlit=clamp((nearZ-7)*.18f);
            float shade=.42f+.43f*sunlit+.13f*fastCos(nearZ*1.35f+clockT*7);
            v.r*=shade;v.g*=shade*.96f;v.b*=.62f+shade*.38f;
        }
        if(city){
            fade=city==4?.8f*clamp((p.z-9)/56):city==3?.96f*clamp((p.z-5)/40):.87f*clamp((p.z-9)/64);
            if(extended){
                if(city==4)fade=.80f*clamp((p.z-11)/75);
                else if(city==3)fade=.96f*clamp((p.z-7)/54);
                else fade=.87f*clamp((p.z-11)/(city==2?108.f:84.f));
            }
            if(city==4&&m!=5&&m!=6&&m!=13&&m!=26){
                float z0=eye.z+F.z*p.z+R.z*p.x+U.z*p.y;
                float shade=.83f+.15f*C(z0*1.51f+p.x*.91f);
                v.r*=shade;v.g*=.26f+.74f*shade;v.b*=.85f;
            }
            if(mirror){v.r*=1.6f;v.g*=.99f;v.b*=.85f;}
        }
        v.a=m==5?(choice[REFLECT]?(city==4?126.f:city?144.f:126.0f):232.0f):m==13?(city?205.f:78.0f):255*(1-fade);
    }
    if(mirror&&!city&&(!waterVisible||bmaxX<waterX0-1.0f||bminX>waterX1+1.0f||bmaxY<waterY0-1.0f||bminY>waterY1+1.0f)){
        culled++;return;
    }
    if(cpu)cpuPart(5);
    if((tune&OCC)&&!mirror&&hidden(proj,q,n,m))return;
    float invUs=us==1.0f?1.0f:1.0f/us,invVs=vs==1.0f?1.0f:1.0f/vs;
    for(i=2;i<n;++i){
        float area=(proj[i-1].x-proj[0].x)*(proj[i].y-proj[0].y)-(proj[i-1].y-proj[0].y)*(proj[i].x-proj[0].x);
        if(area>-.45f&&area<.45f)continue;
        C3D_VTCF *v=list[m]+count[m];v[0]=proj[0];v[1]=proj[i-1];v[2]=proj[i];count[m]+=3;
        if(lm){
            C3D_VTCF *out=list[lm]+count[lm];
            for(int h=0;h<3;++h){
                out[h]=v[h];
                out[h].s=lu*v[h].w+ls*(v[h].s-du*v[h].w)*invUs;
                out[h].t=lv*v[h].w+lt*(v[h].t-dv*v[h].w)*invVs;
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
static void glow(V p,float w,float h,unsigned col){
    if(!rich||mirror)return;
    float uv=1;
    if(tune&GLOW){uv=.69f;w*=uv;h*=uv;}
    V x=R*w,y=U*h;face(6,p-x+y,p+x+y,p+x-y,p-x-y,col,uv,uv,(1-uv)*.5f,(1-uv)*.5f);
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
static V arc(float r,float ca,float sa,float z){return V(r*ca,5.8f+r*sa,z);}
static void arch(float z){
    const int steps[]={5,9,14,28};int slices=steps[choice[GEOM]];
    if((tune&LOD)&&fabs(z-eye.z)>19&&slices>9)slices=9;
    float ca=1.0f,sa=0.0f;
    for(int i=0;i<slices;++i){
        float b=(float)(i+1)*pi/(float)slices;
        float cb=C(b),sb=S(b);
        face(3,arc(5.9f,ca,sa,z-.44f),arc(5.9f,cb,sb,z-.44f),arc(4.52f,cb,sb,z-.44f),arc(4.52f,ca,sa,z-.44f));
        face(4,arc(4.52f,ca,sa,z-.44f),arc(4.52f,cb,sb,z-.44f),arc(4.52f,cb,sb,z+.44f),arc(4.52f,ca,sa,z+.44f));
        face(1,arc(4.75f,ca,sa,z-.47f),arc(4.75f,cb,sb,z-.47f),arc(4.5f,cb,sb,z-.47f),arc(4.5f,ca,sa,z-.47f));
        ca=cb;sa=sb;
    }
}
static void tower(float x,float z,float h,float w){
    if((extended||(tune&LOD))&&!inView(V(x,h*.5f+4,z),h*.5f+8))return;
    slab(9,x,0,z,w,h,w,0xdca8ca);slab(1,x,h,z,w*1.15f,.65f,w*1.15f);
    slab(7,x,h+.65f,z,w*.75f,1.8f,w*.75f);
    int sides=((tune&LOD)&&camera(V(x,h,z)).z>33)?4:6;
    V p(x,h+2.45f,z),top=p+V(0,w*3,0),view=eye-top;
    int canCull=eye.y>=p.y;
    float ca=1.0f,sa=0.0f;
    for(int i=0;i<sides;++i){
        float b=sides==6?pi*(float)(i+1)/3.0f:pi*(float)(i+1)/2.0f;
        float cb=C(b),sb=S(b);
        V v1=p+V(w*ca,0,w*sa),v2=p+V(w*cb,0,w*sb);
        if(!canCull){
            face(1,top,top,v1,v2,i%2?0xffd086:0xbe789a);
        }else{
            V e1=v2-top,e2=v1-top;
            V nm(e1.y*e2.z-e1.z*e2.y,e1.z*e2.x-e1.x*e2.z,e1.x*e2.y-e1.y*e2.x);
            if(nm.x*view.x+nm.y*view.y+nm.z*view.z>0.0f)
                face(1,top,top,v1,v2,i%2?0xffd086:0xbe789a);
        }
        ca=cb;sa=sb;
    }
}
static V orbit(float ca,float sa,float r,V ex,V ey,V o){return o+ex*(r*ca)+ey*(r*sa);}
static void starburst(V p,float size,unsigned col){
    if(mirror)return;
    float uv=1.0f;
    if(!city&&(tune&GLOW)){uv=0.78f;size*=uv;}
    V x=R*size,y=U*size;
    face(26,p-x+y,p+x+y,p+x-y,p-x-y,col,uv,uv,(1.0f-uv)*0.5f,(1.0f-uv)*0.5f);
}
static void engine(){
    V o(0,5.1f+.36f*S(clockT*12),32);
    slab(2,0,0,32,2.6f,1.2f,2.6f);slab(1,0,1.2f,32,2.8f,.45f,2.8f);
    if(!mirror)face(27,V(-2.8f,1.66f,29.2f),V(2.8f,1.66f,29.2f),V(2.8f,1.66f,34.8f),V(-2.8f,1.66f,34.8f));
    for(int l=0;l<3;++l){
        float t=clockT*(l+1)*3.6f+l*1.9f,tilt=.6f+l*.38f;
        V ex(C(t),0,S(t)),ey(-S(t)*C(tilt),S(tilt),C(t)*C(tilt));
        float r=2.35f+l*.68f;
        const int segments[]={8,16,32,96};int rings=segments[choice[GEOM]];
        if(tune&LOD){
            float distance=camera(o).z;
            if(distance>13&&rings>16)rings=16;
            if(distance>28&&rings>8)rings=8;
        }
        float ca=1.0f,sa=0.0f;
        for(int i=0;i<rings;++i){
            float a=pi*(float)i*2.0f/(float)rings,b=pi*(float)(i+1)*2.0f/(float)rings;
            float cb=C(b),sb=S(b);
            V p=orbit(ca,sa,r,ex,ey,o),q=orbit(cb,sb,r,ex,ey,o);
            float spec=.5f+.5f*C(3*a+clockT*15+l*1.6f+angle);
            unsigned gold=(unsigned)(118+137*spec);
            face(24,p,q,orbit(cb,sb,r-.22f,ex,ey,o),orbit(ca,sa,r-.22f,ex,ey,o),gold*65793u);
            if(i%(rings/4)==0&&spec>.6f)starburst(p+U*.025f,(spec-.6f)*3.6f,0xffecb4);
            V thick(-S(t)*S(tilt)*.14f,-C(tilt)*.14f,C(t)*S(tilt)*.14f);
            face(1,p,q,q+thick,p+thick,0xffbd6c);
            if(i%(rings/8)==0)glow(p,.36f+.32f*spec,.36f+.32f*spec,0xffc13c);
            ca=cb;sa=sb;
        }
    }
    V camEye(eye.x,mirror?-eye.y:eye.y,eye.z);
    for(int j=0;j<8;++j){
        float a=j*pi/4+clockT*8,b=a+pi/4;
        V p=o+V(C(a)*1.4f,0,S(a)*1.4f),q=o+V(C(b)*1.4f,0,S(b)*1.4f);
        for(int k=-1;k<=1;k+=2){
            V apex=o+V(0,k*2.68f,0);
            V e1=k>0?q-apex:p-apex,e2=k>0?p-apex:q-apex;
            V nm(e1.y*e2.z-e1.z*e2.y,e1.z*e2.x-e1.x*e2.z,e1.x*e2.y-e1.y*e2.x);
            V view=camEye-apex;
            if(nm.x*view.x+nm.y*view.y+nm.z*view.z>0.0f)
                face(10,apex,apex,p,q,j%2?0x7affff:0x4778ee);
            if(!j){glow(apex,1.04f,1.04f,0x38ffff);starburst(apex,1.64f,0xc5ffff);}
        }
        glow(p,1.1f,1.1f,0x36faff);
    }
    if(rich&&!mirror&&choice[PARTICLES]){
        for(int k=0;k<3;++k)for(int a=0;a<14;++a){
            float u=clockT*19+k*2*pi/3-a*.063f;
            float f=1-a/15.0f;
            V pt=o+V(C(u)*3.23f,1.75f*S(2*u),S(u)*3.23f);
            glow(pt,.58f*f,.58f*f,0xffb04f);
            if(!a){glow(pt,1.35f,1.35f,0xffb15a);starburst(pt,1.18f,0xffdd85);}
        }
    }
    glow(o+V(0,0,-1.6f),4,4,0x10737f);
}
static void silk(float x,float z,float w,float h){
    V a(x,3+h,z),b(x+.18f*S(z+clockT*17),3,z);
    const int folds[]={1,3,5,14};float step=1.f/folds[choice[GEOM]];
    for(int i=0;i<folds[choice[GEOM]];i++){
        float f=(i+1)*step;
        float phase=z+f*6-clockT*18;
        V c(x,3+h,z+w*f),d(x+.24f*S(phase),3+.085f*C(phase),z+w*f);
        unsigned shade=(unsigned)(222+31*C(phase));
        face(8,a,c,d,b,shade*65793u,step,1,i*step,0);
        a=c;b=d;
    }
}
static void worldFloorAndCanal(){
    for(int i=0;i<18;++i){
        float z=-14+i*4.0f;
        if(extended?!inView(V(0,1,z+2),13):(z-eye.z)*F.z-eye.x*F.x+15<0)continue;
        for(int j=-1;j<=1;j+=2){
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
        float shift=clockT*2.0f;
        face(5,V(-3.2f,0,z),V(3.2f,0,z),V(3.2f,0,z+4),V(-3.2f,0,z+4),0xc4faff,1,1,shift,clockT*3);
        if(rich)face(13,V(-3.2f,.015f,z),V(3.2f,.015f,z),V(3.2f,.015f,z+4),V(-3.2f,.015f,z+4),0x79dfff,1.5f,1,3-shift*.61f,3-clockT*1.65f);
    }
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
    int earlyOcc=!mirror&&(tune&OCC);
    if(earlyOcc){
        worldFloorAndCanal();
        for(i=-5;i<=5;++i)if((i<-1||i>1)&&inView(V(i*4.8f,3.5f,12),4.5f))slab(9,i*4.8f,0,12,2.4f,7,1);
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
    if(!mirror&&choice[GEOM])for(i=-7;i<=7;++i){
        float h=5.0f+(i*i*13)%14;
        if(inView(V(i*4.4f,h*.5f+4,57.0f+(i*i)%7),h*.5f+8))
            tower(i*4.4f,57.0f+(i*i)%7,h,1.6f);
    }
    if(!mirror){
        for(i=-4;i<=4;++i)if(i<-1||i>1){
            float h=10.0f+(i*i)%7;
            if(inView(V(i*4.9f,h*.5f+4,9.0f),h*.5f+8))tower(i*4.9f,9.0f,h,2.2f);
        }
        if(!earlyOcc)for(i=-5;i<=5;++i)if((i<-1||i>1)&&inView(V(i*4.8f,3.5f,12),4.5f))slab(9,i*4.8f,0,12,2.4f,7,1);
    }
    // Stone terraces below the towers. Keep the canal open down the centre.
    if(!mirror){
        for(i=0;i<7;++i){
            float z=5+i*8.0f;
            for(j=-1;j<=1;j+=2){
                float x=j*11.72f;
                if(!inView(V(j*21.36f,1.0f,z+4.0f),11.0f))continue;
                wall(2,V(x,.05f,z),V(x,.05f,z+8),1.7f,0x808ac7,6,1);
                wall(1,V(x,1.75f,z),V(x,1.75f,z+8),.25f,0xffbf94,4,1);
                face(4,V(x,1.98f,z),V(j*31.0f,1.98f,z),V(j*31.0f,1.98f,z+8),V(x,1.98f,z+8),0x9c7c9c,5,2);
            }
        }
        if(earlyOcc){
            // Subdivide boundary walls into 8 segments with continuous UVs so Hi-Z culls hidden spans.
            for(j=-1;j<=1;j+=2){
                for(int s=0;s<8;++s){
                    float z0=3.0f+(float)s*(58.0f/8.0f),z1=3.0f+(float)(s+1)*(58.0f/8.0f);
                    if(!inView(V(j*31.0f,4.1f,(z0+z1)*0.5f),6.0f))continue;
                    face(9,V(j*31.0f,7.5f,z0),V(j*31.0f,7.5f,z1),V(j*31.0f,0,z1),V(j*31.0f,0,z0),0xc594b3,1.0f,1.0f,(float)s,0.0f);
                    face(1,V(j*31.0f,8.22f,z0),V(j*31.0f,8.22f,z1),V(j*31.0f,7.5f,z1),V(j*31.0f,7.5f,z0),0xffbf94,1.5f,1.0f,(float)s*1.5f,0.0f);
                }
            }
            for(int s=0;s<8;++s){
                float x0=-32.0f+(float)s*8.0f,x1=-32.0f+(float)(s+1)*8.0f;
                if(!inView(V((x0+x1)*0.5f,3.3f,58.0f),6.0f))continue;
                face(9,V(x0,6.0f,58.0f),V(x1,6.0f,58.0f),V(x1,0,58.0f),V(x0,0,58.0f),0xbc90af,1.5f,1.0f,(float)s*1.5f,0.0f);
                face(1,V(x0,6.6f,58.0f),V(x1,6.6f,58.0f),V(x1,6.0f,58.0f),V(x0,6.0f,58.0f),0xffd5a5,2.0f,1.0f,(float)s*2.0f,0.0f);
            }
        }else{
            for(j=-1;j<=1;j+=2){
                if(!inView(V(j*31.0f,4.1f,32.0f),30.0f))continue;
                wall(9,V(j*31.0f,0,3),V(j*31.0f,0,61),7.5f,0xc594b3,8,1);
                wall(1,V(j*31.0f,7.5f,3),V(j*31.0f,7.5f,61),.72f,0xffbf94,12,1);
            }
            if(inView(V(0,3.3f,58.0f),33.0f)){
                wall(9,V(-32,0,58),V(32,0,58),6,0xbc90af,12,1);
                wall(1,V(-32,6,58),V(32,6,58),.6f,0xffd5a5,16,1);
            }
        }
    }
    engine();
    if(mirror)return;
    if(!earlyOcc)worldFloorAndCanal();
    int motes=112*atoi(value(PARTICLES))/100;
    if(rich)for(i=0;i<motes;++i){
        float phase=clockT*14+i*2.23f;
        V p(7*S(i*1.44f+clockT),3.7f+3.5f*C(phase*.5f),-6+(float)((i*137)%53));
        float size=.05f+.11f*(.5f+.5f*S(phase));
        glow(p,size,size*1.6f,0xffcd6a);
    }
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
static int page(int m,float x,float y,float w,float h,float s,float t,float u,float v,unsigned rgb){
    quad(vertices,x,y,x+w,y+h,64000,rgb,255,1,1);
    for(int j=0;j<6;++j){
        C3D_VTCF &p=vertices[j];float xx=p.x,yy=p.y;
        p.x=640*clamp(xx/640);p.y=480*clamp(yy/480);
        p.s=s+u*((p.x-x)/w);p.t=t+v*((p.y-y)/h);p.x*=width/640.f;p.y*=height/480.f;
        vertexPointers[j]=&p;
    }
    trackMaterial(m==11?6:0,m,m);
    tris+=2;return bindTex(pool[bankIndex(m)].handle)&&submit(0,6);
}
static int prepare(const Test *test,float time){
    initCos();
    if(tune&OCC)clearOcc();else blockCount=culled=0;
    emission=1;clockT=time;rich=test->effects;if(city==4)jungleTravel();else if(city==3)diveCamera();else if(city==2)flyCamera();else if(city)cityTravel();else travel();tris=overflow=mirror=0;
    memset(count,0,sizeof(count));memset(realCount,0,sizeof(realCount));
    if(city==4)jungle();else if(city==2)skyway();else if(city==3)trench();else if(city)metropolis();else world();
    memcpy(realCount,count,sizeof(realCount));
    waterVisible=count[5]>0;
    waterX0=(float)width;waterY0=(float)height;waterX1=0.0f;waterY1=0.0f;
    for(int w=0;w<count[5];++w){
        float wx=list[5][w].x,wy=list[5][w].y;
        if(wx<waterX0)waterX0=wx;if(wx>waterX1)waterX1=wx;
        if(wy<waterY0)waterY0=wy;if(wy>waterY1)waterY1=wy;
    }
    if((city<2||city==4)&&choice[REFLECT]){mirror=1;if(city==4)jungle();else if(city)metropolis();else if(choice[REFLECT]==2)world();else engine();mirror=0;}
    if(overflow)return error("Solstice batch capacity",0);
    return 1;
}
static int background(const Test *c){
    if(!val(C3D_ERS_Z_MODE,(tune&LATE)?C3D_EZMODE_TESTON:C3D_EZMODE_OFF))return 0;
    if(c->perspective&&!val(C3D_ERS_TMAP_PERSP_COR,0))return 0;
    if(!val(C3D_ERS_TMAP_LIGHT,0))return 0;
    float offset=2.4f+angle/(2*pi);
    if(!page(0,0,0,640,480,offset,.31f-F.y*.44f,.26f,.48f,0xffffff))return 0;
    V sun(.39f,.3f,.88f);
    float sz=F.x*sun.x+F.y*sun.y+F.z*sun.z;
    int needSun=(!city||city==4)&&sz>.4f;
    int needMoon=(city==1||city==2)&&choice[DETAIL];
    if(needMoon||needSun){
        if(!val(C3D_ERS_TMAP_LIGHT,1))return 0;
        if(needMoon){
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
        if(needSun){
            float sx=320+382*(R.x*sun.x+R.y*sun.y+R.z*sun.z)/sz;
            float sy=240-382*(U.x*sun.x+U.y*sun.y+U.z*sun.z)/sz;
            if(sx>-200&&sx<840&&sy>-200&&sy<680){
                if(!val(C3D_ERS_ALPHA_DST,1))return 0;
                if(!page(6,sx-184,sy-184,368,368,0,0,1,1,0xffb441))return 0;
                if(tune&SUN){
                    if(!page(27,sx-68,sy-68,136,136,0,0,1,1,0xffffff))return 0;
                }else for(int b=0;b<5;++b)if(!page(6,sx-68,sy-68,136,136,0,0,1,1,0xffffac))return 0;
                if(!val(C3D_ERS_ALPHA_DST,0))return 0;
            }
        }
    }else if(!val(C3D_ERS_TMAP_LIGHT,1))return 0;
    if(c->perspective&&!val(C3D_ERS_TMAP_PERSP_COR,c->perspective))return 0;
    return 1;
}
// Stable near-to-far bins preserve batching and leave blended layers alone.
static int sorted[4096];
static void frontOrder(int m,int n,int start=0){
    int sizes[16]={0},bin[4096],j;
    for(j=0;j<n;j+=3){
        C3D_VTCF *p=list[m]+start+j;
        int b=(int)((p[0].w+p[1].w+p[2].w)*50);
        bin[j/3]=b>15?0:15-b;
        sizes[bin[j/3]]++;
    }
    int sum=0;
    for(j=0;j<16;j++){int v=sizes[j];sizes[j]=sum;sum+=v;}
    for(j=0;j<n;j+=3)sorted[sizes[bin[j/3]]++]=start+j;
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
static int render(const Test *c,float time){
    boundTex=pool[slot].handle;
    if(!(tune&LATE)){
        if(!background(c))return 0;
        if(!finishPass(4))return 0;
    }
    if(!val(C3D_ERS_LOD_BIAS_LEVEL,choice[BIAS]))return 0;

    if(!val(C3D_ERS_Z_MODE,C3D_EZMODE_TESTON_WRITEZ))return 0;
    C3D_COLOR haze;if(city==4){SET_CIF_COLOR(haze,135,185,139,0);}else if(city==3){SET_CIF_COLOR(haze,3,60,96,0);}else if(city==2){SET_CIF_COLOR(haze,174,75,127,0);}else if(city){SET_CIF_COLOR(haze,61,48,125,0);}else{SET_CIF_COLOR(haze,199,102,113,0);}
    if(!state(C3D_ERS_FG_CLR,&haze)||!val(C3D_ERS_FOG_EN,choice[FOG]))return 0;
    // Draw baked pillars (11) beside stone columns (2) and distant walls/towers (9) last among opaque solids.
    static const int order[]={3,2,11,7,1,4,8,10,9,24,27,5,13,6,26};
    int flatSprites=0;
    for(int i=0;i<15;++i){
        int m=order[i];
        int n=(i<11)?realCount[m]:count[m];
        if(city==4&&(m==24||m==5)){
            int leaves=m==24;
            if(!val(C3D_ERS_TMAP_TEXOP,leaves?1:0)||!val(C3D_ERS_TMAP_FILTER,leaves?(choice[MIPS]?3:0):(choice[MIPS]?5:2)))return 0;
        }
        if(m==5){
            // Draw reflected geometry after real opaque solids so hidden reflection pixels are Z-rejected.
            int hasMirror=0,mi;
            for(mi=0;mi<11;++mi)if(count[order[mi]]>realCount[order[mi]]){hasMirror=1;break;}
            if(hasMirror){
                for(mi=0;mi<11;++mi){
                    int mm=order[mi],start=realCount[mm],mn=count[mm]-start;
                    if(city==4&&mm==24&&(!val(C3D_ERS_TMAP_TEXOP,1)||!val(C3D_ERS_TMAP_FILTER,choice[MIPS]?3:0)))return 0;
                    if(!mn)continue;
                    int mtex=mm==11?28:mm==27?23:mm;
                    trackMaterial(1,mm,mtex);
                    if(!bindTex(pool[bankIndex(mtex)].handle))return 0;
                    int msort=(tune&FRONT)!=0;
                    if(msort)frontOrder(mm,mn,start);
                    for(int mj=0;mj<mn;mj+=192){
                        int mbatch=mn-mj>192?192:mn-mj;
                        if(msort){
                            for(int mt=0;mt<mbatch;mt+=3){
                                C3D_VTCF *src=list[mm]+sorted[(mj+mt)/3];
                                vertexPointers[mt]=src;vertexPointers[mt+1]=src+1;vertexPointers[mt+2]=src+2;
                            }
                        }else for(int ma=0;ma<mbatch;++ma)vertexPointers[ma]=list[mm]+start+mj+ma;
                        if(!submit(0,mbatch))return 0;
                    }
                    tris+=mn/3;
                }
                if(city==4&&(!val(C3D_ERS_TMAP_TEXOP,0)||!val(C3D_ERS_TMAP_FILTER,choice[MIPS]?5:2)))return 0;
            }
            if(!finishPass(5))return 0;
            if(!val(C3D_ERS_LOD_BIAS_LEVEL,0))return 0;
            if(tune&LATE){
                if(!val(C3D_ERS_FOG_EN,0)||!background(c))return 0;
                if(!finishPass(4))return 0;
            }
    // Reuse the clipped vertices so the second pass hits identical depth samples.
    // With both color blend factors, half grey is neutral.
    if(!val(C3D_ERS_FOG_EN,0)||!val(C3D_ERS_Z_MODE,C3D_EZMODE_TESTON)||
       !val(C3D_ERS_Z_CMP_FNC,C3D_EZCMP_EQUAL)||!val(C3D_ERS_ALPHA_SRC,2)||!val(C3D_ERS_ALPHA_DST,2)||
       !val(C3D_ERS_TMAP_LIGHT,0)||!val(C3D_ERS_SHADE_MODE,C3D_ESH_SOLID))return 0;
    static const int layers[][3]={{3,12,4},{9,12,3},{8,14,5},{2,14,3},{23,13,1},{15,15,1},{16,16,1},{17,17,1},{18,18,1},{19,19,1},{20,20,1},{21,21,1},{22,22,1}};
    // Reuse the pillar detail pass for the baked subset, too.
    for(int pass=0;pass<13+((tune&BAKE)?1:0);pass++){
        int k=pass==13?3:pass;
        int base=pass==13?11:layers[k][0],layer=layers[k][1],scale=layers[k][2];
        if(!count[base])continue;
        if(k<4&&(!choice[DETAIL]||(city==4?k==2:city&&k!=1)))continue;
        if(k>=4){if(!lightCount)continue;int which=(k-4)%lightCount;layer=which?14+which:13;}
        trackMaterial(k<4?2:3,base,layer);
        if(k>=4){
            if(!bindTex(pool[bankIndex(layer)].handle))return 0;
            for(int first=0;first<count[base];first+=192){
                int ln=count[base]-first;if(ln>192)ln=192;
                for(int j=0;j<ln;++j)vertexPointers[j]=list[base]+first+j;
                if(!submit(0,ln))return 0;
                tris+=ln/3;
            }
        }else{
            int bound=0;
            for(int first=0;first<count[base];first+=192){
                int ln=count[base]-first;if(ln>192)ln=192;
                int used=0;
                for(int j=0;j<ln;j+=3){
                    C3D_VTCF *p=list[base]+first+j;
                    // Keep detail through the transition to its low-frequency mip levels.
                    float cut=extended?.018f:.045f;
                    if(p[0].w<cut && p[1].w<cut && p[2].w<cut)continue;
                    for(int h=0;h<3;h++){
                        C3D_VTCF &v=vertices[used];v=p[h];
                        v.s*=scale;v.t*=scale;
                        vertexPointers[used++]=&v;
                    }
                }
                if(used){
                    if(!bound){bound=1;if(!bindTex(pool[bankIndex(layer)].handle))return 0;}
                    if(!submit(0,used))return 0;
                }
                tris+=used/3;
            }
        }
    }
    if(!val(C3D_ERS_TMAP_LIGHT,1)||!val(C3D_ERS_SHADE_MODE,C3D_ESH_SMOOTH)||
       !val(C3D_ERS_Z_CMP_FNC,C3D_EZCMP_LEQUAL)||!val(C3D_ERS_Z_MODE,C3D_EZMODE_TESTON_WRITEZ))return 0;
        }
        if(m==5&&!finishPass(6))return 0;
        if(m==5&&(!val(C3D_ERS_FOG_EN,0)||!val(C3D_ERS_ALPHA_SRC,4)||!val(C3D_ERS_ALPHA_DST,5)))return 0;
        if(m==13&&(!val(C3D_ERS_ALPHA_DST,1)||!val(C3D_ERS_Z_MODE,C3D_EZMODE_TESTON)))return 0;
        if(m==6&&!val(C3D_ERS_ALPHA_SRC,1))return 0;
        if(m==6&&!city&&(count[6]||count[26])){
            flatSprites=1;
            if((c->perspective&&!val(C3D_ERS_TMAP_PERSP_COR,0))||!val(C3D_ERS_SHADE_MODE,C3D_ESH_FLAT))return 0;
        }
        if(!n)continue;
        int texture=m==11?28:m==13?25:m==27?23:m;
        trackMaterial(m==5?4:(m==13||m==6||m==26)?5:1,m,texture);
        if(!bindTex(pool[bankIndex(texture)].handle))return 0;
        int sort=(tune&FRONT)&&i<11;
        if(sort)frontOrder(m,n,0);
        for(int j=0;j<n;j+=192){
            int batch=n-j>192?192:n-j;
            if(sort){
                for(int t=0;t<batch;t+=3){
                    C3D_VTCF *src=list[m]+sorted[(j+t)/3];
                    vertexPointers[t]=src;vertexPointers[t+1]=src+1;vertexPointers[t+2]=src+2;
                }
            }else for(int a=0;a<batch;++a)vertexPointers[a]=list[m]+j+a;
            if(!submit(0,batch))return 0;
        }
        tris+=n/3;
    }
    if(flatSprites){
        if((c->perspective&&!val(C3D_ERS_TMAP_PERSP_COR,c->perspective))||!val(C3D_ERS_SHADE_MODE,C3D_ESH_SMOOTH))return 0;
    }
    if(!finishPass(7))return 0;
    float title=clamp((.145f-time)*21)+clamp((time-.93f)*22);
    if(title>0){
        unsigned l=(unsigned)(title*255);
        if(!val(C3D_ERS_Z_MODE,C3D_EZMODE_OFF)||!val(C3D_ERS_TMAP_EN,0)||!val(C3D_ERS_ALPHA_SRC,0)||!val(C3D_ERS_ALPHA_DST,5))return 0;
        quad(vertices,0,130*height/480.f,(float)width,(float)height,1,0,255,1,1);
        for(int ii=0;ii<6;++ii){vertices[ii].a=vertices[ii].t*title*244;vertexPointers[ii]=vertices+ii;}
        trackMaterial(6,-1,-1);
        if(!submit(0,6)||!val(C3D_ERS_TMAP_EN,1)||!val(C3D_ERS_ALPHA_SRC,1)||!val(C3D_ERS_ALPHA_DST,1))return 0;
        if(c->perspective&&!val(C3D_ERS_TMAP_PERSP_COR,0))return 0;
        tris+=2;
        if(!page(11,115,237,410,234,0,0,1,1,l*65793))return 0;
        if(c->perspective&&!val(C3D_ERS_TMAP_PERSP_COR,c->perspective))return 0;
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
    if(trial==1)fprintf(f,"trial,frame,prepare_ms,bind_ms,zclear_ms,state_begin_ms,sky_ms,opaque_ms,layers_ms,water_fx_ms,title_ms,end_ms,sync_ms,present_ms,draw_calls,state_calls,culled_faces\n");
    for(int i=0;i<framesDone;i++){
        StageRow &v=stageRows[i];fprintf(f,"%d,%d",trial,i);
        for(int j=0;j<12;j++)fprintf(f,",%.6f",v.ms[j]);
        fprintf(f,",%d,%d,%d\n",v.calls,v.states,v.culled);
    }
    durable(f);int ok=!ferror(f);return fclose(f)==0&&ok;
}
static int bench(const Test *c,Texture *a,Texture *b,int trial,const char *status)
{
    Timing t;int frame,i;double before,start;memset(&t,0,sizeof(t));geometry(c,0);
    BYTE *upload=NULL;if(c->kind==UPLOAD){DDSURFACEDESC d;if(!lockSurface(a->surface[0],&d))return 0;upload=(BYTE*)malloc(a->bytes);
        if(!upload){unlockSurface(a->surface[0]);return error("upload CPU copy",0);}memcpy(upload,d.lpSurface,a->bytes);if(!unlockSurface(a->surface[0])){free(upload);return 0;}}
    if(trial>0&&diagnostic==MATERIALS){
        memset(materialRows,0,sizeof(materialRows));memset(stateRows,0,sizeof(stateRows));
    }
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
            if(!Vault::prepare(c,phase))goto fail;
            if(cpu)finishCPU(before);
            markStage(0);if(recording)recording->culled=Vault::culled;t.submit+=nowMS()-before;
        }else{
            before=nowMS();if(!clearColor(0x202020,c->kind==CLEARTEST&&c->api))goto fail;t.clear+=nowMS()-before;
        }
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
            if(!present(0))goto fail;
            if(holdMS){DWORD tick=GetTickCount();while(pump()&&GetTickCount()-tick<(DWORD)holdMS)Sleep(10);}
            continue;
        }
        if(presentAll||c->id==14||c->id==15){before=nowMS();if(!present(c->blit))goto fail;t.present+=nowMS()-before;}markStage(11);recording=NULL;currentMaterial=NULL;waitFrame=NULL;Vault::spans[frame]=nowMS()-frameStart;Vault::loads[frame]=Vault::tris;t.triSum+=Vault::tris;++t.frames;
        /* Durable heartbeat between groups; omitted from sum of stage times. */
        if(GetTickCount()-lastTick>1000){note("HEARTBEAT id=%d trial=%d frame=%d",c->id,trial,frame);durable(logFile);lastTick=GetTickCount();}
    }
    t.wall=nowMS()-start;free(upload);
    if(profiling&&trial>0){
        if(!writeDiag(trial,t.frames))return error("diagnostic write",errno);
        if(!writeStages(trial,t.frames))return error("profile write",errno);
        double inside=0;
        for(int j=0;j<t.frames;j++)inside+=Vault::spans[j];
        if(inside>0){
            note("FRAME_TIME trial=%d frame_ms=%.4f outside_ms=%.4f frame_fps=%.4f",trial,inside,t.wall-inside,1000*t.frames/inside);
            fprintf(summaryFile,"Pass %d   %.2f fps through present   %.3f ms outside frames in total\n",trial,1000*t.frames/inside,t.wall-inside);
        }
    }
    if(trial>0&&!aborted&&t.frames==frames)score(t,trial);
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
            if(dev.z){hr=dev.z->lpVtbl->Restore(dev.z);if(hr!=DD_OK){error("restore depth",hr);r=0;goto done;}}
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
        zVerified=0;
        if(!bindTarget()||!depthClear(1)){r=0;goto done;}
        if(tune&CLEARZ){
            DDBLTFX fx;memset(&fx,0,sizeof(fx));fx.dwSize=sizeof(fx);fx.dwFillDepth=65535;
            HRESULT hr=dev.z->lpVtbl->Blt(dev.z,NULL,NULL,NULL,DDBLT_DEPTHFILL|DDBLT_WAIT,&fx);
            useFill=hr==DD_OK;
            note("DEPTH_FILL probe=0x%08lX method=%s",hr,useFill?"DirectDraw":"CPU_fallback");
        }
        for(i=0;i<c->residents;++i){
            if(i>=27&&(tune&(BAKE|SUN))){
                if(i==27&&!(tune&SUN))continue;
                plain.pattern=i;plain.format=4;plain.size=i==27?sunSize():bakedSize();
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
    puts("--opt base sky sun front glow textures clear bake lod cull blit all");
    puts("--profile");
    puts("--diag off sync material cpu");
    puts("--range classic extended");
    puts("--scene vault city sky deep jungle");
    puts("--frames 30..10000 --repeats 1..20 --capture --plan --demo");
}
int main(int argc,char **argv)
{
    int i,dry=0;unsigned oldControl=_controlfp(0,0);WNDCLASSA wc;DWORD style;
    extended=1;makeCases();preset(0);interactive=argc==1;
    for(i=1;i<argc;++i){int *out=NULL,lo=0,hi=100000;
        if(!strcmp(argv[i],"--diag")){
            if(++i==argc)return 2;
            for(diagnostic=0;diagNames[diagnostic]&&stricmp(argv[i],diagNames[diagnostic]);diagnostic++);
            if(!diagNames[diagnostic])return 2;
            continue;
        }
        if(!strcmp(argv[i],"--profile")){profiling=1;continue;}
        if(!strcmp(argv[i],"--opt")){if(++i==argc||!setTune(argv[i]))return 2;continue;}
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
    if((interactive||autoShow)&&!panel(0))return 0;
    if((city&&tune)||(choice[COPIES]&&(tune&(BAKE|SUN)))||((tune&BAKE)&&!choice[LIGHTS])){
        fputs("Optimizations require Sun Vault. Baking needs lightmaps. Sun and bake need one resident set.\n",stderr);return 2;
    }
    if(diagnostic)profiling=1;
    plan();presentAll=1;
    if(dry){
        printf("%dx%d maps=%d local=%u total=%u passes=%d\n",width,height,mapCount,estimate,required(),choice[LOOP]?choice[LOOP]==1?3:10:repeats);
        return limit&&estimate>limit?1:0;
    }
    if(!QueryPerformanceFrequency(&frequency))frequency.QuadPart=0;
    if(!startLogs()){fputs("Cannot create committed logs in current directory.\n",stderr);return 1;}configure(cases);machineInfo(argc,argv);checkpoint("startup");
    note("OPTION --diag %s",diagNames[diagnostic]);
    if(diagnostic){
        fprintf(summaryFile,"DIAGNOSTIC %s - instrumented timings only. Exclude from benchmark ranking.\n",diagNames[diagnostic]);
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
    free(waitRows);free(cpuRows);
    _controlfp(oldControl,_MCW_PC|_MCW_RC);
    note("SUMMARY verified_samples=%d api_ok_unverified=%d failed=%d skipped=%d aborted=%d fatal=%d",verified,unverified,failures,skipped,aborted,fatal);
    if(!fatal&&!aborted)checkpoint("run_done");else checkpoint(aborted?"aborted":"fatal");
    durable(logFile);durable(csv);if(logFile)fclose(logFile);if(csv)fclose(csv);if(summaryFile)fclose(summaryFile);
    printf("Logs: %s\nVerified samples=%d API-only=%d Failed=%d Skipped=%d\n",runDir,verified,unverified,failures,skipped);
    if(!aborted&&(interactive||autoShow))panel(1);
    return fatal||failures||skipped?1:aborted?3:0;
}

