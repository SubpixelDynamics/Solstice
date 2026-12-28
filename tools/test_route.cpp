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
static float waterDepth[sampleH][sampleW];
static int counts[28];
static C3D_VTCF baseline[28][12288];
static int omittedStatic,omittedFX;
static void raster(int audit=0){
    int y,x;
    if(!audit)for(y=0;y<sampleH;y++)for(x=0;x<sampleW;x++)waterDepth[y][x]=depth[y][x]=65535;
    for(int m=0;m<28;m++){
        if(!audit&&(m==6||m==13||m==26))continue;
        const Window *region=NULL;
        int kept=0,limit=audit==1?counts[m]:count[m];
        for(int i=0;i<limit;i+=3){
            C3D_VTCF tri[3];
            if(audit==2){
                Window *ws=route.visibility.windows[frameIndex];
                region=NULL;
                for(int q=0;q<SKY_WINDOW;q++){
                    const Window &w=ws[q];
                    if(!matchesWindow(w,m)||i<w.first||i>=w.first+w.length)continue;
                    if(region||w.n!=count[m]||positionKey(m,w.first,w.length)!=w.signature)exit(42);
                    region=&w;
                }
                if(!region)continue;
            }
            if(audit!=1)for(int h=0;h<3;h++)tri[h]=vertex(m,i+h);
            C3D_VTCF *v=audit==1?baseline[m]+i:tri;
            if(audit==1){
                // Every retained triangle must match the old stream in order.
                int match=kept<count[m];
                for(int h=0;match&&h<3;h++){
                    const C3D_VTCF &a=vertex(m,kept+h),&b=v[h];
                    match=fabs(a.x-b.x)<.02&&fabs(a.y-b.y)<.02&&fabs(a.z-b.z)<1&&
                          fabs(a.s-b.s)<.01&&fabs(a.t-b.t)<.01;
                }
                if(match){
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
                        float closest=m==6&&early&&early->waterWrites?min(depth[y][x],waterDepth[y][x]):depth[y][x];
                        if(region&&region->material>=30){
                            if(z+2>closest)exit(43);
                            continue;
                        }
                        if(region&&region[MAX_WINDOWS].length){
                            const Window &other=region[MAX_WINDOWS];
                            if(x*sampleStep>=other.left&&x*sampleStep<other.right&&
                               y*sampleStep>=other.top&&y*sampleStep<other.bottom)continue;
                        }
                        if(region&&x*sampleStep>=region->left&&x*sampleStep<region->right&&
                           y*sampleStep>=region->top&&y*sampleStep<region->bottom)continue;
                        if(z<=closest+2){
                            printf("visible omission frame=%d m=%d i=%d x=%d y=%d z=%f ref=%f\n",frameIndex,m,i,x,y,z,depth[y][x]);
                            exit(20);
                        }
                    }else if(m==5)waterDepth[y][x]=min(waterDepth[y][x],z);
                    else if(z<depth[y][x])depth[y][x]=z;
                }
            }
        }
        if(audit==1&&kept!=count[m]){printf("unmatched view=%d m=%d kept=%d n=%d\n",frameIndex,m,kept,count[m]);exit(21);}
    }
}
// Check skipped rectangles against the final depth buffer, independently
// of the offline occlusion compiler. Sky uses LEQUAL at depth 64000.
static void checkHalves(int mask,float x0,float y0,float x1,float y1){
    if(!mask)return;
    for(int y=0;y<sampleH;y++){
        float v=(y+.5f)*sampleStep;
        if(v<y0||v>y1)continue;
        for(int x=0;x<sampleW;x++){
            float u=(x+.5f)*sampleStep;
            if(u<x0||u>x1||depth[y][x]<64000)continue;
            float d=(u-x0)*(y1-y0)-(v-y0)*(x1-x0);
            if(((mask&1)&&d>=0)||((mask&2)&&d<=0)){
                printf("visible half dropped frame=%d x=%d y=%d\\n",frameIndex,x,y);exit(40);
            }
        }
    }
}
static void verifyRectangle(const Window &w,float x0,float y0,float x1,float y1){
    for(int y=0;y<sampleH;y++)for(int x=0;x<sampleW;x++){
        float u=(x+.5f)*sampleStep,v=(y+.5f)*sampleStep;
        if(u<x0||u>x1||v<y0||v>y1||depth[y][x]<64000)continue;
        if(u<w.left||u>=w.right||v<w.top||v>=w.bottom){
            printf("visible rectangle omission %d %d %d\n",frameIndex,x,y);exit(43);
        }
    }
}
static void checkSky(){
    if(early){
        raster(2);
        const Window *ws=route.visibility.windows[frameIndex];
        const Window &s=ws[SKY_WINDOW],&sunClip=ws[SUN_WINDOW];
        if(sunClip.length){
            V sun(.39f,.3f,.88f);float den=F.x*sun.x+F.y*sun.y+F.z*sun.z;
            float sx=320+382*(R.x*sun.x+R.y*sun.y+R.z*sun.z)/den;
            float sy=240-382*(U.x*sun.x+U.y*sun.y+U.z*sun.z)/den;
            verifyRectangle(sunClip,sx-184,sy-184,sx+184,sy+184);
        }
        if(s.length){
            int at=0;
            const unsigned *rows=route.sky[extended][frameIndex];
            for(int t=0;t<15;){
                int b=t+1;
                unsigned row=rows[t]&0xfffff,skip=rows[t]>>20,mask=early->sky[t];
                while(b<15&&(rows[b]&0xfffff)==row)b++;
                for(int l=0;l<20;){
                    if(row&(1<<l)){l++;continue;}
                    int r=l+1;
                    while(r<20&&!(row&(1<<r)))r++;
                    if(!(skip&1)&&(mask&3)!=3){
                        if(at>=s.first&&at<s.first+s.length)verifyRectangle(s,32.f*l,32.f*t,32.f*r,32.f*b);
                        at+=(mask&3)?3:6;
                    }
                    skip>>=1;mask>>=2;l=r;
                }
                t=b;
            }
            if(at!=s.n)exit(44);
        }
    }
    if(early&&early->sun){
        V sun(.39f,.3f,.88f);
        float den=F.x*sun.x+F.y*sun.y+F.z*sun.z;
        float x=320+382*(R.x*sun.x+R.y*sun.y+R.z*sun.z)/den;
        float y=240-382*(U.x*sun.x+U.y*sun.y+U.z*sun.z)/den;
        checkHalves(early->sun,max(0.f,x-184),max(0.f,y-184),min(640.f,x+184),min(480.f,y+184));
    }
    const unsigned *m=route.sky[extended][frameIndex];
    const int tile=32/sampleStep;
    for(int row=0;row<15;row++){
        unsigned skip=m[row]>>20;
        unsigned mask=early?early->sky[row]:0;
        if(!skip&&!mask)continue;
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
            checkHalves(mask&3,col*32.f,row*32.f,right*32.f,end*32.f);
            mask>>=2;skip>>=1;col=right;
        }
        if(skip||mask)exit(39);
    }
}
static int checkRoute(){
    FILE *f=fopen("assets/ROUTE.DAT","rb");if(!f)return 1;
    size_t n=fread(&route,1,sizeof(route),f);fclose(f);
    unsigned h=2166136261u;
    for(unsigned i=0;i<n;i++)h=(h^((BYTE*)&route)[i])*16777619u;
    if(h!=ROUTE_HASH)return 2;
    if(!compactRoute())return 29;
    initMaterials();
    if(!checkVisibility())return 28;
    // A shifted list of the original length must retain the altered run.
    Visibility &vis=route.visibility;
    frameIndex=0;
    int first=0;
    while(first<28&&!vis.runs[0][first])first++;
    if(first==28)return 31;
    HiddenRun &r=vis.hidden[0];
    int expected=vis.vertices[0][first];
    count[first]=expected;contiguous(first,0,expected);
    vertex(first,r.first).x=-42;
    removeHidden();
    if(count[first]!=expected||!retainedRuns)return 32;
    count[first]=expected+3;removeHidden();
    if(count[first]!=expected+3)return 33;
    hiddenTriangles=retainedRuns=0;
    makeCases();preset(0);choice[REFLECT]=1;
    int different=0,totalHidden=0,totalUncertain=0;
    for(extended=0;extended<=1;extended++){
#if defined(FULL_DEPTH) || defined(QUARTER_DEPTH)
        if(!extended)continue;
#endif
        plan();int total=0,saved=0;
        for(int k=0;k<710;k++){
            float time=k<630?k/629.f:k<702?(k-630)/71.f:(k-702+.4f)/8;
            frameIndex=k;diagnostic=LIVE;
            if(!prepare(cases,time))return 3;
            int m;
            for(m=0;m<28;m++){
                counts[m]=count[m];for(int j=0;j<count[m];j++)baseline[m][j]=vertex(m,j);
            }
            diagnostic=NO_PVS;if(!prepare(cases,time))return 4;
            for(m=0;m<28;m++){
                if(counts[m]!=count[m]){printf("mismatch k=%d m=%d %d %d\n",k,m,counts[m],count[m]);return 5;}
                for(int j=0;j<count[m];j++){
                    C3D_VTCF &v=vertex(m,j),&b=baseline[m][j];
                    if(fabs(v.x-b.x)>.02||fabs(v.y-b.y)>.02||fabs(v.z-b.z)>1||fabs(v.s-b.s)>.01||fabs(v.t-b.t)>.01||
                       fabs(v.r-b.r)>.2||fabs(v.g-b.g)>.2||fabs(v.b-b.b)>.2){printf("coord k=%d m=%d j=%d x=%f %f shade=%f %f\n",k,m,j,v.x,b.x,v.r,b.r);return 6;}
                }
            }
            for(m=0;m<28;m++)for(int j=0;j<count[m];j++)baseline[m][j]=vertex(m,j);
            raster();memcpy(reference,depth,sizeof(depth));
            diagnostic=NORMAL;if(!prepare(cases,time))return 7;
            for(m=0;m<28;m++){
                if(count[m]&&!active[m==27?23:m])return 8;
                total+=counts[m]/3;saved+=(counts[m]-count[m])/3;
            }
            totalHidden+=hiddenTriangles;totalUncertain+=retainedRuns;
            raster();checkSky();raster(1);
            if(extended&&k>=630&&k<702){
                diagnostic=MATERIALS;
                recording=stageRows+k-630;memset(recording,0,sizeof(*recording));
                if(!prepare(cases,time))return 36;
                int actual=0,grouped=0;
                for(int g=0;g<5;g++)grouped+=recording->triangles[g];
                for(m=0;m<28;m++)actual+=count[m]/3;
                if(grouped!=actual||!recording->hidden||recording->uncertain)return 37;
                if(k==630){
                    static Binding trace[1];bindings=trace;bindingLimit=1;
                    trackMaterial(1,1,1);
                    measureDraw(refs[1],count[1],.5);
                    if(trace[0].data.triangles!=count[1]/3||trace[0].data.area<=0||trace[0].data.draw!=.5)return 38;
                    currentMaterial=NULL;binding=NULL;bindings=NULL;bindingLimit=bindingCount=0;
                }
                recording=NULL;
            }
            if(memcmp(reference,depth,sizeof(depth))){
                if(different<4)printf("depth mismatch at %d\n",k);
                different++;
            }
        }
        printf("extended=%d triangles=%d hidden=%d depth mismatches=%d\n",extended,total,saved,different);
    }
    if(different)return 9;
    printf("filtered %d triangles, retained %d uncertain runs\n",totalHidden,totalUncertain);
    if(!totalHidden||totalUncertain)return 34;
    if(!QueryPerformanceFrequency(&frequency))return 20;
    useTSC=testCycles();
    for(extended=0;extended<=1;extended++){
        preset(0);choice[REFLECT]=1;plan();
        int totalFast=0,totalFallback=0;double cacheTime=0;
        for(int k=0;k<72;k++){
            float time=k/71.f;
            frameIndex=630+k;
            diagnostic=NORMAL;cpu=NULL;
            if(!prepare(cases,time))return 10;
            int normFast=fastFaces,normFall=fallbackFaces,normCull=culled,m;
            for(m=0;m<28;m++){
                counts[m]=count[m];for(int j=0;j<count[m];j++)baseline[m][j]=vertex(m,j);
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
                if(count[m]!=counts[m])return 14;
                for(int j=0;j<count[m];j++)if(memcmp(&vertex(m,j),baseline[m]+j,sizeof(C3D_VTCF)))return 14;
            }
            cacheTime+=row.ms[CPU_CACHE];totalFast+=fastFaces;totalFallback+=fallbackFaces;
        }
        if(!totalFast||!totalFallback||!(cacheTime>0))return 15;
        printf("cpu parity extended=%d fast=%d fallback=%d\n",extended,totalFast,totalFallback);
    }
    diagnostic=NORMAL;cpu=NULL;city=0;
    {
        for(extended=0;extended<=1;extended++){
            int fxTris[4]={0,0,0,0};
            for(int pCase=0;pCase<4;pCase++){
                preset(0);normalizeScene();
                change(PARTICLES,pCase==0?0:pCase==1?4:pCase==2?6:8);
                plan();
                for(int k=0;k<72;k++){
                    frameIndex=(sunVault()&&choice[GEOM]==2)?630+k:-1;
                    if(!prepare(cases,k/71.f))return 16;
                    for(int m=0;m<28;m++){
                        int n=count[m];
                        if(n%3||n>12288)return 17;
                        for(int j=0;j<n;j++){
                            C3D_VTCF &v=vertex(m,j);
                            if(!_finite(v.x)||!_finite(v.y)||!_finite(v.z)||!_finite(v.w)||
                               !(v.x>=0&&v.x<=width&&v.y>=0&&v.y<=height&&v.w>0))return 18;
                        }
                    }
                    fxTris[pCase]+=count[6]/3;
                }
            }
            if(!(fxTris[0]<fxTris[1]&&fxTris[1]<fxTris[2]&&fxTris[2]<fxTris[3]))return 19;
            printf("particles extended=%d fx_tris=%d/%d/%d/%d\n",
                   extended,fxTris[0],fxTris[1],fxTris[2],fxTris[3]);
        }
    }
    return 0;
}
}
int main(){_controlfp(_PC_53|_RC_NEAR,_MCW_PC|_MCW_RC);return Vault::checkRoute();}
