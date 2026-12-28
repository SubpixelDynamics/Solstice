// Host model for requested scissor regions. Count depth-tested samples
// and compare the opaque winner with and without clipping and reordering.
// This is not a GPU counter or a simulation of the texture sampler.
#define main probe_main
#include "../src/probe.cpp"
#undef main
namespace Vault {
struct Sample { float z,clipped; int id,last; };
static Sample field[480][640];
struct Totals { double covered,passed,excluded,accepted; };
static Totals totals[30];
static int tag,phase,strictDepth;
static int auditBlend,mode,perView;
static int winners[30];
// Optimistic lower bound for an opaque pass with fixed clipping and
// one group per material plus each active deferred batch. Assume perfect triangle
// ordering within each material and let every tie avoid another write.
enum { NM=11+GROUPS, SETS=1<<NM };
static float closest[480][640][NM];
static int slotOf[28],analyzeOrder,deferred;
static int frequency[NM][SETS],cost[SETS];
static void measureBound(int frame,const OpaqueSequence &seq){
    memset(frequency,0,sizeof(frequency));
    for(int y=0;y<480;y++)for(int x=0;x<640;x++){
        const float *z=closest[y][x];
        for(int i=0;i<NM;i++)if(z[i]<65536.f){
            int mask=0;
            for(int j=0;j<NM;j++)if(i!=j&&z[j]<=z[i])mask|=1<<j;
            frequency[i][mask]++;
        }
    }
    // Sum over subsets. Material i must write when none of the
    // materials with equal or smaller depth have been submitted yet.
    for(int i=0;i<NM;i++)for(int bit=1;bit<SETS;bit*=2)
        for(int mask=0;mask<SETS;mask++)if(mask&bit)
            frequency[i][mask]+=frequency[i][mask^bit];
    cost[0]=0;
    for(int set=1;set<SETS;set++){
        cost[set]=0x7fffffff;
        for(i=0;i<NM;i++)if(set&(1<<i)){
            int before=set^(1<<i);
            cost[set]=min(cost[set],cost[before]+frequency[i][(SETS-1)^before]);
        }
    }
    int before=0,ideal=0,writes=0,visible=0;
    for(i=0;i<NM;i++){
        int m=i>=11?0:seq.material[i],slot=i>=11?i:slotOf[m];
        ideal+=frequency[slot][(SETS-1)^before];
        before|=1<<slot;
        if(m){writes+=int(totals[m].accepted);visible+=winners[m];}
    }
    if(before!=SETS-1||writes<ideal||ideal<cost[before]||cost[before]<visible)exit(19);
    printf("%d,%d,%d,%d,%d\n",frame,writes,ideal,cost[before],visible);
}
static int mismatches[4][30],unsafeRead[4][30];
static double bypass,waterReads,waterWrites;
static inline int edgePass(int e,int nx,int ny){
    return e>0||(!e&&(nx>0||(!nx&&ny>0)));
}
static void raster(const C3D_VTCF *p,const C3D_VTCF *q,const C3D_VTCF *r,int m,const Window *clip){
    float snap=mode==0?.5f:mode==1?0.f:mode==2?.9999f:2.5f;
    int ox=int(p->x*4+snap),oy=int(p->y*4+snap);
    int a=int(q->x*4+snap)-ox,b=int(q->y*4+snap)-oy;
    int c=int(r->x*4+snap)-ox,d=int(r->y*4+snap)-oy;
    int det=a*d-b*c;if(!det)return;
    int sign=det>0?1:-1,area=det*sign;
    int left=max(0,(ox+min(0,min(a,c)))/4),right=min(639,(ox+max(0,max(a,c)))/4);
    int top=max(0,(oy+min(0,min(b,d)))/4),bottom=min(479,(oy+max(0,max(b,d)))/4);
    int n=0,pass=0,cut=0,draw=0;
    ++tag;
    for(int y=top;y<=bottom;y++)for(int x=left;x<=right;x++){
        int dx=4*x+2-ox,dy=4*y+2-oy;
        int e1=sign*(dx*d-dy*c),e2=sign*(a*dy-b*dx);
        if(!edgePass(e1,sign*d,-sign*c)||!edgePass(e2,-sign*b,sign*a)||
           !edgePass(area-e1-e2,sign*(b-d),sign*(c-a)))continue;
        n++;
        // Compare at the same precision as the stored depth, even under x87.
        volatile float z=p->z+float(e1)/area*(q->z-p->z)+float(e2)/area*(r->z-p->z);
        if(auditBlend)z=float(int(z+.5f));
        Sample &s=field[y][x];
        int reject=clip&&(x<clip->left||y<clip->top||x>=clip->right||y>=clip->bottom);
        int duplicate=0;
        if(clip&&clip->material<28&&m<28&&clip[MAX_WINDOWS].length){
            const Window &other=clip[MAX_WINDOWS];
            if(x>=other.left&&x<other.right&&y>=other.top&&y<other.bottom){
                duplicate=!reject;reject=0;
                if(duplicate&&(m==5||m==6))exit(15);
                cut-=duplicate;
            }
        }
        int write=m<28&&m!=6&&m!=13&&m!=26;
        if(clip&&clip->material>=30){
            if(z>s.clipped)unsafeRead[mode][m]++;
            if(m==5)waterReads++;else bypass++;
        }
        if((m==5||m==6)&&((z<=s.z)!=(!reject&&z<=s.clipped)))mismatches[mode][m]++;
        if(m==5&&!early->waterWrites&&z<=s.z)waterWrites++;
        if(phase!=2&&z<=s.z){
            pass++;
            if(write){s.z=z;s.id=tag;}
        }
        if(analyzeOrder&&phase==2&&!reject){
            float &nearest=closest[y][x][deferred?10+deferred:slotOf[m]];
            if(z<nearest)nearest=z;
        }
        if(phase!=1&&reject)cut++;
        else if(phase!=1&&(strictDepth?z<s.clipped:z<=s.clipped)){
            // A second identical sample fails LESS after the first depth write.
            draw+=1+(strictDepth?0:duplicate);
            if(write&&(m!=5||early->waterWrites)){s.clipped=z;s.last=tag;}
        }
        if(!write&&m!=6&&((z<=s.z)!=(!reject&&z<=s.clipped)))exit(12);
    }
    Totals &t=totals[m];if(phase!=2)t.covered+=n;t.passed+=pass;t.excluded+=cut;t.accepted+=draw;
}
static void checkField(){
    for(int y=0;y<480;y++)for(int x=0;x<640;x++){
        Sample &s=field[y][x];
        if(perView)winners[s.last>>16]++;
        if(s.id!=s.last||s.z!=s.clipped){printf("winner changed %d %d %d %d %d\n",frameIndex,x,y,s.id,s.last);exit(13);}
    }
}
static void backdrop(const Window *ws){
    int at=0;
    const unsigned *rows=route.sky[extended][frameIndex];
    for(int y=0;y<15;){
        unsigned row=rows[y]&0xfffff,skip=rows[y]>>20,mask=early->sky[y];
        int end=y+1;while(end<15&&(rows[end]&0xfffff)==row)end++;
        for(int x=0;x<20;){
            if(row&(1u<<x)){x++;continue;}
            int right=x+1;while(right<20&&!(row&(1u<<right)))right++;
            if(!(skip&1)){
                quad(vertices,32.f*x,32.f*y,32.f*right,32.f*end,64000,0,255,1,1);
                for(int h=0;h<2;h++)if(!(mask&(1<<h))){
                    const Window &w=ws[SKY_WINDOW];C3D_VTCF *v=vertices+h*3;
                    raster(v,v+1,v+2,28,at>=w.first&&at<w.first+w.length?&w:NULL);at+=3;
                }
            }
            skip>>=1;mask>>=2;x=right;
        }
        y=end;
    }
    V sun(.39f,.3f,.88f);float den=F.x*sun.x+F.y*sun.y+F.z*sun.z;
    if(den<=.4f)return;
    float sx=320+382*(R.x*sun.x+R.y*sun.y+R.z*sun.z)/den;
    float sy=240-382*(U.x*sun.x+U.y*sun.y+U.z*sun.z)/den;
    if(sx<=-200||sx>=840||sy<=-200||sy>=680)return;
    quad(vertices,max(0.f,sx-184),max(0.f,sy-184),min(640.f,sx+184),min(480.f,sy+184),64000,0,255,1,1);
    for(int h=0;h<2;h++)if(!(early->sun&(1<<h))){
        C3D_VTCF *v=vertices+h*3;
        raster(v,v+1,v+2,29,ws[SUN_WINDOW].length?ws+SUN_WINDOW:NULL);
    }
}
// The model keeps the original triangle identity even when the compiler
// permits a draw to cross another. Index scissor rectangles before moving.
static int permutation[4096];
static void applyMoves(int m,const Window *ws){
    const WallOrder &wall=route.visibility.walls[frameIndex];
    if(m==9&&wall.signature){
        if(positionKey(m,0,count[m])!=wall.signature)exit(25);
        for(int a=0;a<count[m]/3;a++)permutation[a]=wall.triangle[a];
        return;
    }
    for(int j=0;j<count[m]/3;j++)permutation[j]=j;
    for(int i=0;i<SKY_WINDOW;i++){
        const Window &w=ws[i],&other=ws[i+MAX_WINDOWS];
        if(!w.length||!matchesWindow(w,m))continue;
        int move=other.length?(other.n%3==1?other.n:0):other.first;
        if(!move)continue;
        int src=w.first/3,n=w.length/3,dst=(move-1)/3;
        int tmp[32],gap=abs(dst-src);
        if(n>32||dst+n>count[m]/3||gap+n>64)exit(23);
        int start=dst<src?dst:src+n;
        if(positionKey(m,start*3,gap*3)!=other.signature)exit(24);
        memcpy(tmp,permutation+src,n*sizeof(int));
        memmove(permutation+(dst<src?dst+n:src),permutation+start,gap*sizeof(int));
        memcpy(permutation+dst,tmp,n*sizeof(int));
    }
}
static int study(){
    makeCases();preset(0);choice[REFLECT]=1;
    city=0;extended=1;
    FILE *in=fopen("assets/ROUTE.DAT","rb");if(!in)return 2;
    size_t bytes=fread(&route,1,sizeof(route),in);fclose(in);
    if(bytes!=sizeof(route)-sizeof(route.step)+route.steps*2||!compactRoute()||!checkVisibility())return 3;
    initMaterials();plan();
    static const int order[]={1,2,3,4,7,8,9,10,11,24,27,5,13,6,26};
    int errors=0;
    if(analyzeOrder){
        puts("frame,writes,perfect_within_material,best_material_order,visible");
        for(int h=0;h<11;h++)slotOf[order[h]]=h;
    }else if(perView)puts("frame,material,covered,passed,cut,accepted,bypass,writes,tris,visible");
    for(int pass=0;pass<(auditBlend?4:1);pass++){
        // Test the shifted grid first. The audit exercises world triangles.
        // Screen-aligned sky and sun are checked separately in test_route.
        mode=auditBlend?3-pass:0;
        for(int k=0;k<((auditBlend||perView)?710:630);k++){
            if(analyzeOrder)memset(closest,0x7f,sizeof(closest));
            if(perView){
                memset(totals,0,sizeof(totals));
                memset(winners,0,sizeof(winners));
                bypass=waterReads=waterWrites=0;
            }
            frameIndex=k;tag=0;
            if(!prepare(cases,k<630?k/629.f:k<702?(k-630)/71.f:(k-702+.4f)/8)||!early||retainedRuns)return 4;
            memset(field,0,sizeof(field));
            for(int y=0;y<480;y++)for(int x=0;x<640;x++)field[y][x].z=field[y][x].clipped=65535;
            const Window *ws=route.visibility.windows[k];
            OpaqueSequence solids;
            solids.init(largePlate());
            const SplitPlan *groups=splitPlan();
            for(int step=0;step<26+GROUPS;step++){
                int late=step>=22&&step<22+GROUPS;
                if(late&&(!groups||!groups->material[step-22]))continue;
                deferred=late?step-21:0;
                int j=step>=22+GROUPS?step-GROUPS:step;
                phase=j<11?1:j<22||late?2:0;
                int m=late?groups->material[step-22]:j<11?order[j]:j<22?solids.material[j-11]:order[j-11];
                int group=phase==2?groupIndex(groups,m):-1;
                strictDepth=0;
                if(m==5){checkField();if(!auditBlend)backdrop(ws);}
                tag=m<<16;
                strictDepth=late||(phase==2&&j-11>=solids.begin&&j-11<solids.end);
                const Gather &pack=route.visibility.gather[k];
                int off=pack.offset[m],size=pack.offset[m+1]-off;
                if(phase!=1&&size){
                    if(size*3!=count[m])return 26;
                    int mainCount=size-(group<0?0:groups->batch[group].late);
                    Window bypassWindow={0,0,0,0,0,640,480,30,0};
                    for(int t=late?mainCount:0;t<(late?size:mainCount);t++){
                        int i=3*pack.order[off+t];
                        tag=(m<<16)+i/3;
                        const Window *w=NULL;
                        for(int h=pack.spans[m];h<pack.spans[m+1];h++){
                            const SpanClip &span=pack.clip[h];
                            if(t>=span.first&&t<span.first+span.length)
                                w=span.slot==SKY_WINDOW?&bypassWindow:ws+span.slot;
                        }
                        raster(&vertex(m,i),&vertex(m,i+1),&vertex(m,i+2),m,w);
                    }
                    continue;
                }
                if(phase==2)applyMoves(m,ws);
                for(int u=0;u<count[m];u+=3){
                    int i=phase==2?3*permutation[(strictDepth?count[m]-3-u:u)/3]:u;
                    if(group>=0){
                        i=strictDepth?count[m]-3-u:u;
                        if(!!omitted(groups->batch[group].mask,i/3)!=late)continue;
                    }
                    tag=(m<<16)+i/3;
                    const Window *w=NULL;
                    if(phase!=1)for(int q=0;q<SKY_WINDOW;q++){
                        const Window &c=ws[q];
                        if(!matchesWindow(c,m)||i<c.first||i>=c.first+c.length)continue;
                        if(count[m]!=c.n||positionKey(m,c.first,c.length)!=c.signature||w)return 5;
                        w=&c;
                    }
                    raster(&vertex(m,i),&vertex(m,i+1),&vertex(m,i+2),m,w);
                }
            }
            if(analyzeOrder)measureBound(k,solids);
            else if(perView)for(int h=0;h<30;h++){
                const Totals &t=totals[h];
                if(!t.covered)continue;
                int opaque=h<28&&h!=5&&h!=6&&h!=13&&h!=26;
                double readsSkipped=h==5?waterReads:h==6?bypass:0.;
                double writes=opaque||(h==5&&early->waterWrites)?t.accepted:0.;
                printf("%d,%d,%.0f,%.0f,%.0f,%.0f,%.0f,%.0f,%d,%d\n",k,h,t.covered,t.passed,
                       t.excluded,t.accepted,readsSkipped,writes,h<28?count[h]/3:0,winners[h]);
            }
        }
        for(int mat=5;mat<=6;mat++){
            if(!perView)printf("mode %d material %d views %d changed %d invalid bypass %d\n",mode,mat,auditBlend?710:630,mismatches[mode][mat],unsafeRead[mode][mat]);
            errors+=mismatches[mode][mat]+unsafeRead[mode][mat];
        }
        fflush(stdout);
    }
    if(errors)return 16;
    if(auditBlend||perView)return 0;
    printf("water depth reads avoided %.2f writes avoided %.2f\n",waterReads/630,waterWrites/630);
    printf("additive depth reads avoided per view %.2f\n",bypass/630);
    printf("material,covered,depth_pass,clipped,net_depth_pass_saved\n");
    for(int i=0;i<30;i++){
        Totals &t=totals[i];if(t.covered)printf("%d,%.2f,%.2f,%.2f,%.2f\n",i,t.covered/630,t.passed/630,t.excluded/630,(t.passed-t.accepted)/630);
    }
    return 0;
}
}
int main(int argc,char **argv){
    Vault::analyzeOrder=argc==2&&!strcmp(argv[1],"--bounds");
    Vault::perView=Vault::analyzeOrder||(argc==2&&!strcmp(argv[1],"--views"));
    Vault::auditBlend=argc==2&&!strcmp(argv[1],"--audit");
    _controlfp(_PC_53|_RC_NEAR,_MCW_PC|_MCW_RC);return Vault::study();}
