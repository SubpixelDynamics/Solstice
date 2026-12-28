// Compare the indexed and procedural geometry and independently rasterize
// visibility with/without the rejection list at 160 x 120 sample centers.
// Set CL=/DFULL_DEPTH for an exhaustive 640 x 480 depth comparison.
#define main probe_main
#include "../src/probe.cpp"
#undef main
namespace Vault {
// QUARTER_DEPTH emulates the setup grid using integer edge tests.
// Keep this independent of the compiler's floating-point scan conversion.
#ifdef QUARTER_DEPTH
static int included(int edge,int nx,int ny){
    return edge>0||(!edge&&(nx>0||(!nx&&ny>0)));
}
#endif
#if defined(FULL_DEPTH) || defined(QUARTER_DEPTH)
enum { sampleStep=1 };
#else
enum { sampleStep=4 };
#endif
enum { sampleW=640/sampleStep, sampleH=480/sampleStep };
static float depth[sampleH][sampleW],reference[sampleH][sampleW];
static int counts[28];
static C3D_VTCF baseline[28][12288];
static int omittedStatic,omittedFX;
static void raster(int audit=0){
    int y,x;
    if(!audit)for(y=0;y<sampleH;y++)for(x=0;x<sampleW;x++)depth[y][x]=65535;
    for(int m=0;m<28;m++){
        if(!audit&&(m==5||m==6||m==13||m==26))continue;
        int kept=0,limit=audit?counts[m]:count[m];
        for(int i=0;i<limit;i+=3){
            C3D_VTCF *v=(audit?baseline[m]:list[m])+i;
            if(audit){
                // Every retained triangle must match the old stream in order.
                if(kept<count[m]&&!memcmp(v,list[m]+kept,3*sizeof(*v))){
                    kept+=3;continue;
                }
                if(m==6)omittedFX++;else omittedStatic++;
            }
#ifdef QUARTER_DEPTH
            int qx[3],qy[3];
            for(int j=0;j<3;j++){
                qx[j]=int(v[j].x*4+.5f);qy[j]=int(v[j].y*4+.5f);
            }
            int a=qx[1]-qx[0],b=qy[1]-qy[0],c=qx[2]-qx[0],d=qy[2]-qy[0];
            int det=a*d-b*c;
            if(!det)continue;
            int sign=det>0?1:-1,area=det*sign;
            int l=min(qx[0],min(qx[1],qx[2]))/4,r=max(qx[0],max(qx[1],qx[2]))/4;
            int t=min(qy[0],min(qy[1],qy[2]))/4,bot=max(qy[0],max(qy[1],qy[2]))/4;
            for(y=max(0,t);y<=bot&&y<sampleH;y++)for(x=max(0,l);x<=r&&x<sampleW;x++){
                int dx=4*x+2-qx[0],dy=4*y+2-qy[0];
                int e1=sign*(dx*d-dy*c),e2=sign*(a*dy-b*dx);
                if(included(e1,sign*d,-sign*c)&&included(e2,-sign*b,sign*a)&&
                   included(area-e1-e2,sign*(b-d),sign*(c-a))){
                    float u=float(e1)/area,w=float(e2)/area;
#else
            float a=v[1].x-v[0].x,b=v[1].y-v[0].y,c=v[2].x-v[0].x,d=v[2].y-v[0].y;
            float det=a*d-b*c;if(fabs(det)<.01)continue;
            int l=int(min(v[0].x,min(v[1].x,v[2].x))/sampleStep),r=int(max(v[0].x,max(v[1].x,v[2].x))/sampleStep);
            int t=int(min(v[0].y,min(v[1].y,v[2].y))/sampleStep),bot=int(max(v[0].y,max(v[1].y,v[2].y))/sampleStep);
            for(y=max(0,t);y<=bot&&y<sampleH;y++)for(x=max(0,l);x<=r&&x<sampleW;x++){
                float dx=sampleStep*(x+.5f)-v[0].x,dy=sampleStep*(y+.5f)-v[0].y;
                float u=(dx*d-dy*c)/det,w=(dy*a-dx*b)/det;
                if(u>=0&&w>=0&&u+w<=1){
#endif
                    float z=v[0].z+u*(v[1].z-v[0].z)+w*(v[2].z-v[0].z);
                    if(audit){
                        if(z<=depth[y][x]+2){
                            printf("visible omission frame=%d m=%d i=%d x=%d y=%d z=%f ref=%f\n",frameIndex,m,i,x,y,z,depth[y][x]);
                            exit(20);
                        }
                    }else if(z<depth[y][x])depth[y][x]=z;
                }
            }
        }
        if(audit&&kept!=count[m])exit(21);
    }
}
// Check skipped rectangles against the final depth buffer, independently
// of the offline occlusion compiler. Sky uses LEQUAL at depth 64000.
static void checkSky(){
    const unsigned *m=route.sky[extended][frameIndex];
    const int tile=32/sampleStep;
    for(int row=0;row<15;row++){
        unsigned skip=m[row]>>20;
        if(!skip)continue;
        int end=row+1;
        while(end<15&&!((m[end]^m[row])&0xfffff))end++;
        for(int col=0;col<20;){
            if(m[row]&(1<<col)){col++;continue;}
            int right=col+1;
            while(right<20&&!(m[row]&(1<<right)))right++;
            if(skip&1)for(int y=row*tile;y<end*tile;y++)for(int x=col*tile;x<right*tile;x++){
                if(depth[y][x]>=64000){
                    printf("visible sky omission frame=%d x=%d y=%d\n",frameIndex,x,y);exit(38);
                }
            }
            skip>>=1;col=right;
        }
        if(skip)exit(39);
    }
}
static int checkRoute(){
    FILE *f=fopen("assets/ROUTE.DAT","rb");if(!f)return 1;
    size_t n=fread(&route,1,sizeof(route),f);fclose(f);
    unsigned h=2166136261u;
    for(unsigned i=0;i<n;i++)h=(h^((BYTE*)&route)[i])*16777619u;
    if(h!=ROUTE_HASH)return 2;
    if(!compactRoute())return 29;
    initSeven();
    if(!loadVeil())return 39;
    makeCases();preset(0);choice[REFLECT]=1;tune=LATE|SUN|TEX|CLEARZ|LOD;
    int different=0;
    for(renderer=3;renderer<=4;renderer++)for(extended=0;extended<=1;extended++){
        plan();int total=0,saved=0,extra=0;omittedStatic=omittedFX=0;
        for(int k=0;k<710;k++){
#ifdef SEAM_TEST
            // Regressions observed in the center-only compiler's CIF output.
            // The short flight starts at route index 630.
            // Live subpixel regression at (252,279) in both first views.
            if(k!=0&&k!=18&&k!=422&&k!=554&&k!=630&&k!=696)continue;
#endif
            float time=k<630?k/629.f:k<702?(k-630)/71.f:(k-702+.4f)/8;
            frameIndex=k;diagnostic=LIVE;
            if(!prepare(cases,time))return 3;
            int m;
            for(m=0;m<28;m++){
                counts[m]=count[m];memcpy(baseline[m],list[m],sizeof(C3D_VTCF)*count[m]);
            }
            diagnostic=NO_PVS;if(!prepare(cases,time))return 4;
            for(m=0;m<28;m++){
                if(counts[m]!=count[m]){printf("mismatch k=%d m=%d %d %d\n",k,m,counts[m],count[m]);return 5;}
                for(int j=0;j<count[m];j++){
                    C3D_VTCF &v=list[m][j],&b=baseline[m][j];
                    if(fabs(v.x-b.x)>.02||fabs(v.y-b.y)>.02||fabs(v.z-b.z)>1||fabs(v.s-b.s)>.01||fabs(v.t-b.t)>.01||
                       fabs(v.r-b.r)>.2||fabs(v.g-b.g)>.2||fabs(v.b-b.b)>.2){printf("coord k=%d m=%d j=%d x=%f %f shade=%f %f\n",k,m,j,v.x,b.x,v.r,b.r);return 6;}
                }
            }
            raster();memcpy(reference,depth,sizeof(depth));
            diagnostic=NORMAL;visibility=0;
            if(!prepare(cases,time))return 22;
            for(m=0;m<28;m++){
                counts[m]=count[m];memcpy(baseline[m],list[m],sizeof(C3D_VTCF)*count[m]);
            }
            visibility=3;if(!prepare(cases,time))return 7;
            for(m=0;m<28;m++){
                if(count[m]&&!active[m==27?23:m])return 8;
                total+=counts[m]/3;saved+=(counts[m]-count[m])/3;
            }
            raster();raster(1);checkSky();
            if(memcmp(reference,depth,sizeof(depth))){
                if(different<4)printf("depth mismatch at %d\n",k);
                different++;
            }
            for(m=0;m<28;m++){
                counts[m]=count[m];memcpy(baseline[m],list[m],sizeof(C3D_VTCF)*count[m]);
            }
            pathFlags=RINGS|SPRITES;
            if(!prepare(cases,time))return 24;
            for(m=0;m<28;m++)
                if(counts[m]!=count[m]||memcmp(list[m],baseline[m],sizeof(C3D_VTCF)*count[m]))return 25;
            pathFlags=ALL_LIVE;
            if(!prepare(cases,time))return 26;
            int oldStatic=omittedStatic,oldFX=omittedFX;
            raster();raster(1);
            if(memcmp(reference,depth,sizeof(depth)))return 27;
            extra+=omittedStatic-oldStatic+omittedFX-oldFX;
            omittedStatic=oldStatic;omittedFX=oldFX;
            // These paths must replace computation only. Keep vertex order,
            // all x87 rounding points and even the clipped UVs identical.
            for(m=0;m<28;m++){
                counts[m]=count[m];memcpy(baseline[m],list[m],sizeof(C3D_VTCF)*count[m]);
            }
            const int modes[]={ALL_LIVE|INTERIOR,ALL_LIVE|EMPTY_MIRROR,
                ALL_LIVE|INTERIOR|EDGE_PLANES,ALL_LIVE|COMPACT,TURBO};
            for(int j=0;j<5;j++){
                pathFlags=modes[j];
                if(!prepare(cases,time))return 30;
                for(m=0;m<28;m++){
                    if(counts[m]!=count[m]||memcmp(list[m],baseline[m],sizeof(C3D_VTCF)*count[m])){
                        printf("stream mismatch flags=%d renderer=%d extended=%d view=%d material=%d\n",
                               pathFlags,renderer,extended,k,m);
                        return 31;
                    }
                }
            }
            // The last mode above is Turbo. Keep the triangle stream
            // as reference, resolving shared vertices in submission order.
            for(m=0;m<28;m++){
                counts[m]=count[m];memcpy(baseline[m],list[m],sizeof(C3D_VTCF)*count[m]);
            }
            const int variants[]={POINTERS,TRANSFORM,LIGHTING,TOPOLOGY,MATERIALS,X87,
                POINTERS|QUADS,EXPERIMENTS&~QUADS,EXPERIMENTS,
                POINTERS|MATERIALS|X87|DIRECT_LIST};
            for(int mode=0;mode<sizeof(variants)/sizeof(variants[0]);mode++){
                pathFlags=TURBO|variants[mode];
                if(!prepare(cases,time))return 32;
                for(m=0;m<28;m++){
                    if(count[m]!=counts[m])return 33;
                    for(int b=0;b<count[m];b++){
                        if(memcmp(logicalVertex(m,b),baseline[m]+b,sizeof(C3D_VTCF))){
                            printf("Turbo mismatch flags=%d renderer=%d extended=%d view=%d material=%d vertex=%d\n",
                                   pathFlags,renderer,extended,k,m,b);
                            return 34;
                        }
                    }
                }
            }
            // The pointer-resolved Sprint reference matched baseline above.
            // Expand the new paths only in this audit, after preparation.
            const int live[]={RIM,FAN,DENSE,RIM|FAN|DENSE,RIM|FAN|DENSE|SUBMISSION,CORE,THIN,LIVE_TESTS};
            for(int v=0;v<8;v++){
                pathFlags=SPRINT|live[v];
                if(!prepare(cases,time))return 35;
                for(m=0;m<28;m++){
                    static C3D_VTCF expanded[12288];
                    for(int q=0;q<count[m];q++)expanded[q]=*logicalVertex(m,q);
                    if(v<5){
                        if(count[m]!=counts[m]||memcmp(expanded,baseline[m],sizeof(*expanded)*count[m]))return 36;
                    }else memcpy(list[m],expanded,sizeof(*expanded)*count[m]);
                }
                if(v>=5){
                    if(v==7){
                        raster();
                        if(memcmp(reference,depth,sizeof(depth)))return 37;
                    }
                    raster(1);
                    omittedStatic=oldStatic;omittedFX=oldFX;
                }
            }
            if(renderer==3){
                pathFlags=SWIFT|SKY_SPANS|VEIL;
                if(!k){
                    // An unexpected count in the last slot must leave even
                    // the first slot untouched. Compare every pointer.
                    pathFlags=DAWN;
                    if(!prepare(cases,time))return 42;
                    static void *before[28][12288];
                    memcpy(before,refs,sizeof(before));
                    count[27]+=3;
                    pathFlags=DAWN|VEIL;
                    if(!filterVeil()||veilFallback[k]!=1||memcmp(before,refs,sizeof(before)))return 43;
                    veilFallback[k]=0;
                }
                if(!prepare(cases,time)||veilFallback[k])return 40;
                for(m=0;m<28;m++){
                    static C3D_VTCF resolved[12288];
                    for(int j=0;j<count[m];j++)resolved[j]=*logicalVertex(m,j);
                    memcpy(list[m],resolved,sizeof(*resolved)*count[m]);
                }
                raster();
                if(memcmp(reference,depth,sizeof(depth)))return 41;
                raster(1);
                omittedStatic=oldStatic;omittedFX=oldFX;
                // Pulse may only change how the current view is built.
                // Compare every CIF vertex, including UVs, colour and fog.
                for(m=0;m<28;m++){
                    counts[m]=count[m];
                    memcpy(baseline[m],list[m],sizeof(*list[m])*count[m]);
                }
                pathFlags=DAWN|VEIL|PULSE;
                if(!prepare(cases,time)||veilFallback[k])return 44;
                for(m=0;m<28;m++){
                    if(count[m]!=counts[m])return 45;
                    for(int j=0;j<count[m];j++){
                        if(memcmp(logicalVertex(m,j),baseline[m]+j,sizeof(C3D_VTCF))){
                            printf("Pulse mismatch range=%d view=%d material=%d vertex=%d\n",extended,k,m,j);
                            return 46;
                        }
                    }
                }
            }
            pathFlags=0;
        }
        printf("additional triangles culled=%d\n",extra);
        if(!extra)return 28;
        if(!omittedStatic||!omittedFX||omittedStatic+omittedFX!=saved)return 23;
        printf("fine static=%d effects=%d samples=%dx%d\n",omittedStatic,omittedFX,sampleW,sampleH);
        printf("renderer=%d extended=%d base_triangles=%d hidden=%d depth mismatches=%d\n",renderer,extended,total,saved,different);
    }
    if(different)return 9;
#ifdef SEAM_TEST
    printf("Quarter-pixel seam checks passed at indices 0, 18, 422, 554, 630, 696.\n");
    return 0;
#endif
    if(!QueryPerformanceFrequency(&frequency))return 20;
    useTSC=testCycles();
    for(renderer=3;renderer<=4;renderer++)for(extended=0;extended<=1;extended++){
        preset(0);choice[REFLECT]=1;tune=LATE|SUN|TEX|CLEARZ|LOD;plan();
        int totalFast=0,totalFallback=0;double cacheTime=0;
        for(int k=0;k<72;k++){
            float time=k/71.f;
            frameIndex=630+k;
            diagnostic=NORMAL;cpu=NULL;
            if(!prepare(cases,time))return 10;
            int normFast=fastFaces,normFall=fallbackFaces,normCull=culled,m;
            for(m=0;m<28;m++){
                counts[m]=count[m];memcpy(baseline[m],list[m],sizeof(C3D_VTCF)*count[m]);
            }
            CpuRow row;memset(&row,0,sizeof(row));
            diagnostic=CPU_PARTS;cpu=&row;cpuStage=0;
            double t0=nowMS();cpuStart=t0;
            if(useTSC)lastCycles=readCycles();
            if(!prepare(cases,time))return 11;
            finishCPU(t0);
            if(fastFaces!=normFast||fallbackFaces!=normFall||culled!=normCull)return 12;
            if(row.faces<normFast+normFall||row.marks<=0)return 13;
            for(m=0;m<28;m++){
                if(count[m]!=counts[m]||memcmp(list[m],baseline[m],sizeof(C3D_VTCF)*count[m]))return 14;
            }
            cacheTime+=row.ms[CPU_CACHE];totalFast+=fastFaces;totalFallback+=fallbackFaces;
        }
        if(!totalFast||!totalFallback||!(cacheTime>0))return 15;
        printf("cpu parity renderer=%d extended=%d fast=%d fallback=%d\n",renderer,extended,totalFast,totalFallback);
    }
    diagnostic=NORMAL;cpu=NULL;city=0;
    for(int rMode=0;rMode<3;rMode++){
        renderer=rMode==0?0:rMode+2;
        for(extended=0;extended<=1;extended++){
            int fxTris[4]={0,0,0,0};
            for(int pCase=0;pCase<4;pCase++){
                if(pCase==2&&!renderer){preset(1);tune=0;}
                else{
                    preset(0);
                    if(renderer){choice[REFLECT]=1;tune=LATE|SUN|TEX|CLEARZ|LOD;}
                    else tune=511;
                    change(PARTICLES,pCase==0?0:pCase==1?4:pCase==2?6:8);
                }
                plan();
                for(int k=0;k<72;k++){
                    frameIndex=(advanced()&&choice[GEOM]==2)?630+k:-1;
                    if(!prepare(cases,k/71.f))return 16;
                    for(int m=0;m<28;m++){
                        int n=count[m];
                        if(n%3||n>12288)return 17;
                        for(int j=0;j<n;j++){
                            C3D_VTCF &v=list[m][j];
                            if(!_finite(v.x)||!_finite(v.y)||!_finite(v.z)||!_finite(v.w)||
                               !(v.x>=0&&v.x<=width&&v.y>=0&&v.y<=height&&v.w>0))return 18;
                        }
                    }
                    fxTris[pCase]+=count[6]/3;
                }
            }
            if(!(fxTris[0]<fxTris[1]&&fxTris[1]<fxTris[2]&&fxTris[2]<fxTris[3]))return 19;
            printf("particles renderer=%d extended=%d fx_tris=%d/%d/%d/%d\n",
                   renderer,extended,fxTris[0],fxTris[1],fxTris[2],fxTris[3]);
        }
    }
    return 0;
}
}
int main(){_controlfp(_PC_53|_RC_NEAR,_MCW_PC|_MCW_RC);return Vault::checkRoute();}
