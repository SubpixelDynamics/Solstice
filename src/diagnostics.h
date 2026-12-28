// Opt-in measurements. The diagnostic modes deliberately perturb timing.
enum Diagnostic { NORMAL, SYNC_PASS, MATERIALS, CPU_PARTS, PREP_ONLY, REPLAY, FLAT_ONLY, OPAQUE_ONLY, NO_Z, NO_PVS, LIVE, TL_MODE, MESH_MODE, EARLY_SKY };
static int diagnostic;
static const char *diagNames[]={"off","sync","material","cpu","prepare","replay","flat","opaque","noz","nopvs","live","tl","mesh","earlysky",NULL};
static const char *passNames[]={"sky","opaque","detail","lightmap","water","effects","title"};
struct MaterialRow {double select,draw,area;int selections,calls,triangles;};
// One row per material binding, including all of its batches. Keep timing
// on the original draw calls, even if multiple effects share a texture.
struct Binding {
    int frame,pass,source,texture;
    MaterialRow data;
};
static Binding *bindings,*binding;
static int bindingCount,bindingLimit;
struct StateRow {double elapsed;int calls;};
enum { CPU_CACHE=6, CPU_STAGES=7 };
struct CpuRow {double ms[CPU_STAGES];int faces,marks;};
struct WaitRow {double end,lock,restart;};
static MaterialRow materialRows[7][30][30],*currentMaterial;
static StateRow stateRows[37];
static CpuRow *cpuRows,*cpu;
static WaitRow *waitRows,*waitFrame;
static int cpuStage;
static double cpuStart;
static int useTSC;
static DWORD lastCycles;
// VC6 x86. Unsigned subtraction handles wrap between neighboring markers.
// These are approximate phase weights, not serialized instruction latencies.
static DWORD readCycles(){
    DWORD value;
    __asm {
        _emit 0x0F
        _emit 0x31
        mov value,eax
    }
    return value;
}
static int testCycles(){
    __try{
        DWORD a=readCycles();
        for(int i=0;i<100;i++)if(readCycles()!=a)return 1;
    }__except(EXCEPTION_EXECUTE_HANDLER){return 0;}
    return 0;
}
static void cpuPart(int next){
    if(!cpu)return;
    if(useTSC){
        DWORD t=readCycles();
        cpu->ms[cpuStage]+=(double)(t-lastCycles);
        lastCycles=t;
    }else{
        double stamp=nowMS();
        cpu->ms[cpuStage]+=stamp-cpuStart;
        cpuStart=stamp;
    }
    cpu->marks++;cpuStage=next;
}
static void finishCPU(double before){
    cpuPart(0);
    if(useTSC){
        double elapsed=nowMS()-before,ticks=0;
        int k;
        for(k=0;k<CPU_STAGES;k++)ticks+=cpu->ms[k];
        if(ticks>0)for(k=0;k<CPU_STAGES;k++)cpu->ms[k]*=elapsed/ticks;
    }
    cpu=NULL;
}
// Covers all early rejects, including near-plane and frustum exits.
struct FaceClock {
    FaceClock(int cached){if(cpu){cpuPart(cached?CPU_CACHE:1);cpu->faces++;}}
    ~FaceClock(){if(cpu)cpuPart(0);}
};
static void trackMaterial(int pass,int source,int texture){
    if(recording&&diagnostic==MATERIALS){
        currentMaterial=&materialRows[pass][source+1][texture+1];
        binding=NULL;
        if(bindingCount<bindingLimit){
            binding=bindings+bindingCount++;
            memset(binding,0,sizeof(*binding));
            binding->frame=int(recording-stageRows);
            binding->pass=pass;binding->source=source;binding->texture=texture;
        }else bindingCount=bindingLimit+1;
    }
}
static void measureDraw(void **points,int n,double elapsed){
    MaterialRow &row=*currentMaterial;
    double area=0;
    row.draw+=elapsed;row.calls++;row.triangles+=n/3;
    // Submitted, clipped screen area. No simulation of depth or alpha rejection.
    for(int i=0;i<n;i+=3){
        const C3D_VTCF &a=*(C3D_VTCF*)points[i],&b=*(C3D_VTCF*)points[i+1],&c=*(C3D_VTCF*)points[i+2];
        double twice=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
        area+=(twice<0?-twice:twice)*.5;
    }
    row.area+=area;
    if(binding){
        MaterialRow &b=binding->data;
        b.draw+=elapsed;b.calls++;b.triangles+=n/3;b.area+=area;
    }
}
static FILE *diagFile(const char *name,int trial,const char *header){
    char path[MAX_PATH];sprintf(path,"%s\\%s.CSV",runDir,name);
    FILE *f=fopen(path,trial==1?"w":"a");
    if(f&&trial==1)fprintf(f,"%s\n",header);
    return f;
}
static int closeDiag(FILE *f){
    durable(f);int ok=!ferror(f);return fclose(f)==0&&ok;
}
static int writeDiag(int trial,int n){
    if(diagnostic==NORMAL||diagnostic>CPU_PARTS)return 1;
    FILE *f;
    if(diagnostic==CPU_PARTS){
        f=diagFile("CPU",trial,"trial,frame,generation_ms,transform_ms,clip_ms,project_ms,lighting_ms,emit_ms,faces,clock_intervals,cache_ms");
        if(!f)return 0;
        for(int i=0;i<n;i++){
            const CpuRow &r=cpuRows[i];fprintf(f,"%d,%d",trial,i);
            for(int j=0;j<6;j++)fprintf(f,",%.6f",r.ms[j]);
            fprintf(f,",%d,%d,%.6f\n",r.faces,r.marks,r.ms[CPU_CACHE]);
        }
    }else if(diagnostic==SYNC_PASS){
        f=diagFile("FENCES",trial,"trial,frame,pass,submit_ms,end_ms,lock_ms,restart_ms");
        if(!f)return 0;
        static const char *names[]={"sky","opaque","layers","water_fx","title"};
        for(int i=0;i<n;i++)for(int j=0;j<5;j++){
            const StageRow &s=stageRows[i];
            const WaitRow &w=waitRows[i*4+(j<4?j:3)];
            fprintf(f,"%d,%d,%s,%.6f,%.6f,%.6f,%.6f\n",trial,i,names[j],s.ms[4+j],
                    j==4?s.ms[9]:w.end,j==4?s.ms[10]:w.lock,j==4?0.:w.restart);
        }
    }else{
        f=diagFile("MATERIAL",trial,"trial,pass,source,texture,frames,selects,select_ms,draws,draw_ms,triangles,projected_pixels,screens_per_frame");
        if(!f)return 0;
        for(int p=0;p<7;p++)for(int m=0;m<30;m++)for(int t=0;t<30;t++){
            const MaterialRow &r=materialRows[p][m][t];
            if(!r.calls&&!r.selections)continue;
            fprintf(f,"%d,%s,%d,%d,%d,%d,%.6f,%d,%.6f,%d,%.3f,%.7f\n",trial,passNames[p],m-1,t-1,n,
                    r.selections,r.select,r.calls,r.draw,r.triangles,r.area,n?r.area/(double)width/height/n:0.);
        }
        if(!closeDiag(f))return 0;
        if(bindingCount>bindingLimit)return 0;
        f=diagFile("DRAWS",trial,"trial,frame,pass,source,texture,select_ms,draw_ms,calls,triangles,projected_pixels");
        if(!f)return 0;
        for(int i=0;i<bindingCount;i++){
            const Binding &b=bindings[i];const MaterialRow &d=b.data;
            fprintf(f,"%d,%d,%s,%d,%d,%.6f,%.6f,%d,%d,%.3f\n",trial,b.frame,passNames[b.pass],b.source,b.texture,d.select,d.draw,d.calls,d.triangles,d.area);
        }
        if(!closeDiag(f))return 0;
        f=diagFile("COVER",trial,"trial,frame,group,triangles,projected_pixels");
        if(!f)return 0;
        static const char *groups[]={"opaque","reflections","water","glow_and_streaks","motes"};
        for(int k=0;k<n;k++)for(int g=0;g<5;g++){
            const StageRow &s=stageRows[k];
            fprintf(f,"%d,%d,%s,%d,%.3f\n",trial,k,groups[g],s.triangles[g],s.pixels[g]);
        }
        if(!closeDiag(f))return 0;
        f=diagFile("STATES",trial,"trial,state,calls,elapsed_ms");
        if(!f)return 0;
        for(k=0;k<37;k++)if(stateRows[k].calls)
            fprintf(f,"%d,%s,%d,%.6f\n",trial,stateNames[k],stateRows[k].calls,stateRows[k].elapsed);
    }
    return closeDiag(f);
}
