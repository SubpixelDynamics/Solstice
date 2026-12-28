// Drive the real render loop with counting CIF calls. No device or timing.
#define main probe_main
#include "../src/probe.cpp"
#undef main
namespace Vault {
static int draws,states,clips,verts,tex,opaqueCalls,waterCalls,effectCalls;
static unsigned hash;
struct Tri { C3D_VTCF v[3]; unsigned state[37][4]; };
static Tri expected[8192];
static int reference,total,seen[8192],exchanges;
static int apart(const Tri &a,const Tri &b){
    for(int k=-2;k<6;k++){
        double dx=k==-2?1:0,dy=k==-1?1:0;
        if(k>=0){
            const C3D_VTCF *p=k<3?a.v:b.v;
            dx=p[k%3].y-p[(k+1)%3].y;dy=p[(k+1)%3].x-p[k%3].x;
        }
        double pad=3*(fabs(dx)+fabs(dy));
        int before=1,after=1;
        for(int i=0;i<3;i++)for(int j=0;j<3;j++){
            double d=(a.v[i].x-b.v[j].x)*dx+(a.v[i].y-b.v[j].y)*dy;
            if(d<=pad)before=0;
            if(d>=-pad)after=0;
        }
        if(before||after)return 1;
    }
    return 0;
}
// Check the published permutation against the original blended order,
// independently of the renderer and its reference submission. Bypassing
// depth cannot justify exchanging any overlapping pair.
static unsigned blendExchanges;
static void checkBlends(int k){
    const Gather &g=route.visibility.gather[k];
    static Tri source[MAX_PACK];
    for(int m=5;m<=6;m++){
        int off=g.offset[m],n=g.offset[m+1]-off;
        if(!n)continue;
        if(3*n!=count[m])exit(26);
        for(int t=0;t<n;t++){
            int a=g.order[off+t];
            for(int v=0;v<3;v++)source[a].v[v]=vertex(m,3*a+v);
            for(int j=0;j<t;j++){
                int b=g.order[off+j];
                if(b<a)continue;
                if(!apart(source[a],source[b])){
                    fprintf(stderr,"Blended overlap at view %d material %d triangles %d and %d\n",k,m,a,b);
                    exit(27);
                }
                blendExchanges++;
            }
        }
    }
}
// Independent separating-axis check against the actual CIF rectangle.
static int outsideWall(const Tri &a,const Tri &b){
    if(tex-1-slot!=9||a.state[C3D_ERS_TMAP_SELECT][0]!=b.state[C3D_ERS_TMAP_SELECT][0])return 0;
    C3D_RECT r;memcpy(&r,a.state[C3D_ERS_SURF_SCISSOR],sizeof(r));
    if(!r.left&&!r.top&&r.right==640&&r.bottom==480)return 0;
    Tri box=a;
    for(int h=0;h<2;h++){
        for(int i=0;i<3;i++){
            int k=h?((i+2)%4):i;
            box.v[i].x=float(k==1||k==2?r.right:r.left);
            box.v[i].y=float(k>=2?r.bottom:r.top);
        }
        if(!apart(box,b))return 0;
    }
    return 1;
}
static int edgePairs;
static int sharedEdge(const Tri &a,const Tri &b){
    if(tex-1-slot!=9||a.state[C3D_ERS_TMAP_SELECT][0]!=b.state[C3D_ERS_TMAP_SELECT][0])return 0;
    for(int i=0;i<3;i++)for(int j=0;j<3;j++){
        const C3D_VTCF &p=a.v[i],&q=a.v[(i+1)%3];
        if(memcmp(&p,&b.v[(j+1)%3],sizeof(p))||memcmp(&q,&b.v[j],sizeof(q)))continue;
        for(int h=0;h<4;h++){
            double bias=h==0?0.:h==1?.5:h==2?.9999:2.5;
            int x=int(p.x*4+bias),y=int(p.y*4+bias);
            int dx=int(q.x*4+bias)-x,dy=int(q.y*4+bias)-y;
            const C3D_VTCF &u=a.v[(i+2)%3],&v=b.v[(j+2)%3];
            int e=dx*(int(u.y*4+bias)-y)-dy*(int(u.x*4+bias)-x);
            int f=dx*(int(v.y*4+bias)-y)-dy*(int(v.x*4+bias)-x);
            if(!e||!f||(e>0)==(f>0))return 0;
        }
        edgePairs++;return 1;
    }
    return 0;
}
// Independently test the actual common samples at the four setup grids.
// A newly earlier triangle must be strictly in front at every overlap.
struct SetupTriangle {
    int x[3],y[3],area;
    double z[3];
    void init(const Tri &t,double bias){
        for(int i=0;i<3;i++){
            x[i]=int(t.v[i].x*4+bias);y[i]=int(t.v[i].y*4+bias);z[i]=t.v[i].z;
        }
        area=(x[1]-x[0])*(y[2]-y[0])-(x[2]-x[0])*(y[1]-y[0]);
    }
    int sample(int u,int v,double &depth)const{
        int a=(u-x[0])*(y[2]-y[0])-(v-y[0])*(x[2]-x[0]);
        int b=(v-y[0])*(x[1]-x[0])-(u-x[0])*(y[1]-y[0]);
        if(!area||(area>0?(a<0||b<0||a+b>area):(a>0||b>0||a+b<area)))return 0;
        depth=z[0]+(a*(z[1]-z[0])+b*(z[2]-z[0]))/area;
        return 1;
    }
};
static int samplePairs;
static int frontSamples(const Tri &a,const Tri &b){
    if(tex-1-slot!=9||a.state[C3D_ERS_TMAP_SELECT][0]!=b.state[C3D_ERS_TMAP_SELECT][0])return 0;
    C3D_RECT r,s;
    memcpy(&r,a.state[C3D_ERS_SURF_SCISSOR],sizeof(r));
    memcpy(&s,b.state[C3D_ERS_SURF_SCISSOR],sizeof(s));
    for(int h=0;h<4;h++){
        double bias=h==0?0.:h==1?.5:h==2?.9999:2.5;
        SetupTriangle p,q;p.init(a,bias);q.init(b,bias);
        int left=max(r.left,s.left),right=min(r.right,s.right);
        int top=max(r.top,s.top),bottom=min(r.bottom,s.bottom);
        for(int j=0;j<2;j++){
            const SetupTriangle &t=j?q:p;
            left=max(left,min(t.x[0],min(t.x[1],t.x[2]))/4);
            top=max(top,min(t.y[0],min(t.y[1],t.y[2]))/4);
            right=min(right,1+max(t.x[0],max(t.x[1],t.x[2]))/4);
            bottom=min(bottom,1+max(t.y[0],max(t.y[1],t.y[2]))/4);
        }
        for(int y=top;y<bottom;y++)
            for(int x=left;x<right;x++){
                double u,v;
                if(p.sample(4*x+2,4*y+2,u)&&q.sample(4*x+2,4*y+2,v)&&u+16>=v)return 0;
            }
    }
    samplePairs++;return 1;
}
static int depthPairs;
static int nearer(const Tri &a,const Tri &b){
    int m=tex-1-slot;
    if(m!=2&&m!=3&&m!=4&&m!=7&&m!=9&&m!=12&&m!=14)return 0;
    if(a.state[C3D_ERS_TMAP_SELECT][0]!=b.state[C3D_ERS_TMAP_SELECT][0])return 0;
    for(int i=0;i<3;i++)for(int j=0;j<3;j++)if(a.v[i].z+31>=b.v[j].z)return 0;
    depthPairs++;return 1;
}
static int cursor,checkTrim;
static void verify(C3D_VLIST v){
    Tri t;
    for(int i=0;i<3;i++)t.v[i]=*(C3D_VTCF*)v[i];
    memcpy(t.state,dev.stateBits,sizeof(t.state));
    // The unsplit control uses the same textures and vertices. Late
    // opaque groups alone may use a different comparison function.
    if(checkTrim){
        const SplitPlan &plan=route.visibility.split[frameIndex];
        for(int g=0;g<GROUPS;g++){
            int m=plan.material[g];
            if(m&&tex-1-slot==(m==11?28:m==27?23:m))t.state[C3D_ERS_Z_CMP_FNC][0]=0;
        }
    }
    if(reference){
        if(total>=8192)exit(10);
        expected[total++]=t;
        return;
    }
    while(cursor<total&&seen[cursor])cursor++;
    for(i=cursor;i<total;i++){
        if(seen[i])continue;
        if(!memcmp(&t,expected+i,sizeof(t))){seen[i]=1;return;}
        if(checkTrim)continue;
        if(!apart(t,expected[i])&&!nearer(t,expected[i])&&!outsideWall(t,expected[i])&&!outsideWall(expected[i],t)&&!sharedEdge(t,expected[i])&&!frontSamples(t,expected[i])){fprintf(stderr,"unsafe at view %d triangle %d\n",frameIndex,i);exit(11);}
        exchanges++;
    }
    fprintf(stderr,"Missing triangle at view %d texture %d index %d of %d\n",frameIndex,tex-1-slot,cursor,total);
    for(i=0;i<total;i++)if(!memcmp(expected[i].v,t.v,sizeof(t.v))){
        for(int s=0;s<37;s++)if(memcmp(expected[i].state[s],t.state[s],16))
            fprintf(stderr,"state %d previous %u new %u\n",s,expected[i].state[s][0],t.state[s][0]);
    }
    exit(12);
}
static C3D_EC __stdcall countState(C3D_HRC,C3D_ERSID id,C3D_PRSDATA data){
    states++;
    if(id==C3D_ERS_SURF_SCISSOR)clips++;
    if(id==C3D_ERS_TMAP_SELECT){
        C3D_RECT r;memcpy(&r,dev.stateBits[C3D_ERS_SURF_SCISSOR],sizeof(r));
        // The sun page explicitly sets its own clip before binding.
        if(*(int*)data-1-slot!=27&&(r.left||r.top||r.right!=640||r.bottom!=480))exit(14);
        tex=*(int*)data;
    }
    return (C3D_EC)0;
}
static C3D_EC __stdcall countList(C3D_VLIST v,C3D_UINT32 n){
    if(!n||n%3||n>(unsigned)batchSize)exit(9);
    for(unsigned j=0;j<n;j+=3)verify(v+j);
    for(unsigned i=0;i<n;i++){
        hash=(hash^tex)*16777619u;
        unsigned *p=(unsigned*)v[i];
        for(int j=0;j<sizeof(C3D_VTCF)/4;j++)hash=(hash^p[j])*16777619u;
    }
    int m=tex-1-slot;
    if(m==5)waterCalls++;
    if(m==6||m==25||m==26)effectCalls++;
    if((m>=1&&m<=4)||(m>=7&&m<=10)||m==24||m==23||m==28)opaqueCalls++;
    draws++;verts+=n;
    return (C3D_EC)0;
}
static int checkCalls(int limit,int scissor){
    // Exercise the actual batch parser without opening DirectDraw. Then
    // drive the menu preset and compare every rendering choice before
    // testing submissions. Capture and menu display are intentionally distinct.
    char *args[]={"BENCH.EXE","--plan","--preset","4",
                  "--range","extended","--profile","--frames","630","--capture",NULL};
    if(probe_main(sizeof(args)/sizeof(args[0])-1,args))return 28;
    if(estimate!=420864||mapCount!=17||!extended||frames!=630||width!=640||height!=480||!profiling||
       batchSize!=768||city||!lateSky())return 29;
    int batchChoice[ROWS];
    memcpy(batchChoice,choice,sizeof(batchChoice));
    preset(0);normalizeScene();
    if(memcmp(batchChoice,choice,sizeof(batchChoice))||city||
       !profiling||batchSize!=768||!lateSky())return 30;
    fprintf(stderr,"Verified Default menu and TEST.BAT settings match\n");
    captureAll=0;
    batchSize=limit;cacheStates=1;
    FILE *in=fopen("assets/ROUTE.DAT","rb");if(!in)return 2;
    size_t bytes=fread(&route,1,sizeof(route),in);fclose(in);
    if(bytes!=sizeof(route)-sizeof(route.step)+route.steps*2||!compactRoute()||!checkVisibility())return 3;
    initMaterials();
    api.ContextSetState=countState;api.RenderPrimList=countList;
    if(scissor)dev.info.u32CIFCaps1|=C3D_CAPS1_SCISSOR;
    for(int i=0;i<81;i++)pool[i].handle=(C3D_HTX)(i+1);
    printf("range,view,draws,states,scissor,vertices,hash,missed,opaque,water,effects\n");
    for(extended=0;extended<=1;extended++){
        plan();
        for(int k=0;k<710;k++){
            frameIndex=k;
            float time=k<630?k/629.f:k<702?(k-630)/71.f:(k-702+.4f)/8;
            Window *ws=route.visibility.windows[k]+MAX_WINDOWS;
            Window saved[SKY_WINDOW];
            memcpy(saved,ws,sizeof(saved));
            total=cursor=0;memset(seen,0,sizeof(seen));
            for(reference=1;reference>=0;reference--){
                memcpy(ws,saved,sizeof(saved));
                for(int j=0;j<SKY_WINDOW;j++)if(!checkTrim&&reference&&(!ws[j].length||ws[j].n%3==1))ws[j].signature^=1;
                if(!prepare(cases,time)||!early||retainedRuns)return 4;
                if(scissor&&!reference&&!checkTrim)checkBlends(k);
                opaqueCalls=waterCalls=effectCalls=0;
                draws=states=clips=verts=missedWindows=0;hash=2166136261u;
                memset(dev.stateValid,0,sizeof(dev.stateValid));
                memset(dev.stateBits,0,sizeof(dev.stateBits));
                // The real frame calls baseState before render.
                dev.stateBits[C3D_ERS_Z_CMP_FNC][0]=C3D_EZCMP_LEQUAL;
                C3D_RECT full={0,0,640,480};
                full.right=640;full.bottom=480;full.top=full.left=0;
                memcpy(dev.stateBits[C3D_ERS_SURF_SCISSOR],&full,sizeof(full));
                WallOrder &wall=route.visibility.walls[k];
                unsigned key=wall.signature;
                SplitPlan &group=route.visibility.split[k];
                WORD savedCount=group.batch[GROUPS-1].count;
                if(reference&&!checkTrim)wall.signature=0;
                if(reference&&checkTrim)group.batch[GROUPS-1].count=0;
                if(!render(cases,time)||!draws)return 5;
                group.batch[GROUPS-1].count=savedCount;
                wall.signature=key;
            }
            if(total*3!=verts)return 13;
            printf("%d,%d,%d,%d,%d,%d,%08x,%d,%d,%d,%d\n",extended,k,draws,states,clips,verts,hash,missedWindows,opaqueCalls,waterCalls,effectCalls);
        }
    }
    if(blendExchanges)fprintf(stderr,"Verified %u disjoint blended exchanges\n",blendExchanges);
    if(checkTrim)fprintf(stderr,"Verified complete split and unsplit triangle multisets in both ranges\n");
    else fprintf(stderr,"Verified %d screen-separated, %d depth-separated %d shared-edge and %d sample-checked exchanges\n",exchanges-depthPairs-edgePairs-samplePairs,depthPairs,edgePairs,samplePairs);
    return 0;
}
}
int main(int argc,char **argv){
    _controlfp(_PC_53|_RC_NEAR,_MCW_PC|_MCW_RC);
    Vault::checkTrim=argc>3&&!strcmp(argv[3],"--trim");
    int limit=argc>1?atoi(argv[1]):768;
    if(limit<6||limit>1536||limit%3)return 1;
    return Vault::checkCalls(limit,argc<3||atoi(argv[2]));
}
