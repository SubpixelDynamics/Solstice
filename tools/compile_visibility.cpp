#define COMPUTE_VISIBILITY
#define main probe_main
#include "../src/probe.cpp"
#undef main
namespace Vault {
typedef C3D_VTCF FV;
static FV *fv(int m,int i){return &vertex(m,i);}
static const int opaqueOrder[]={1,2,3,4,7,8,9,10,11,24,27};
static float zbuf[480][640];
static BYTE keep[28][4096];
static int tested[28],lateRemoved[28],runs[28];
static double area[28],saved[28];
static float edge(const FV &a,const FV &b,const FV &c){
    return (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
}
// Rasterize opaque depth first. Deposit with exclusive edges and audit
// with inclusive edges. Keep anything within a depth or setup tie.
struct Bounds { int l,t,r,b; };
static Bounds box[28][4096];
// Only large contributors merit a separate pair of state changes.
static BYTE large[28][4096];
// Rows of potentially visible 16-pixel tiles for large contributors.
struct Bands { unsigned __int64 row[30]; };
// Compiler scratch only. Retain tight visible extents in four-pixel
// columns and rows for large trim and wall triangles.
struct Outline { Bounds x[160],y[120]; };
static Outline outlines[256];
static void includeSample(Bounds &b,int x,int y){
    b.l=min(b.l,x);b.t=min(b.t,y);b.r=max(b.r,x);b.b=max(b.b,y);
}
static Bands bands[256];
static Bands *largeMask[28][4096];
// A shared diagonal between two triangles can leave false holes in an
// exclusive-edge depth proof. Only close it inside the other four edges
// when the two triangles have the same projected endpoints, are on
// opposite sides and both are well conditioned. Use the farther depth.
static void closeDiagonal(int m,int i,int mode){
    if(fv(m,i)!=fv(m,i+3)||fv(m,i+2)!=fv(m,i+4))return;
    float x[4],y[4],farZ=0;
    for(int h=0;h<4;h++){
        FV &v=*fv(m,i+(h==3?5:h));
        x[h]=v.x;y[h]=v.y;farZ=max(farZ,v.z);
        if(mode==1){x[h]+=.5f;y[h]+=.5f;}
        if(mode>=2){
            float bias=mode==2?.5f:mode==3?0.f:mode==5?2.5f:.9999f;
            x[h]=int(x[h]*4+bias)*.25f;y[h]=int(y[h]*4+bias)*.25f;
        }
    }
    float dx=x[2]-x[0],dy=y[2]-y[0];
    float cross=(x[1]-x[0])*dy-(y[1]-y[0])*dx;
    float sign=cross>0?1.f:-1.f;
    if(fabs(cross)<64||sign*((y[3]-y[0])*dx-(x[3]-x[0])*dy)<64)return;
    int flip=fabs(dx)>fabs(dy);
    if(flip)for(h=0;h<4;h++){float u=x[h];x[h]=y[h];y[h]=u;}
    if(flip)sign=-sign;
    if(fabs(y[2]-y[0])<2)return;
    float scale=(x[2]-x[0])/(y[2]-y[0]);
    for(int r=int(min(y[0],y[2]));r<=int(max(y[0],y[2]));r++){
        float xx=x[0]+(r+.5f-y[0])*scale;
        int c=int(xx);
        if(fabs(xx-c-.5f)>.02f)continue;
        int col=flip?r:c,row=flip?c:r;
        if(unsigned(col)>=640||unsigned(row)>=480||zbuf[row][col]<=farZ+32)continue;
        for(h=0;h<4;h++){
            int k=(h+1)&3;
            float ex=x[k]-x[h],ey=y[k]-y[h];
            if(sign*(ex*(r+.5f-y[h])-ey*(c+.5f-x[h]))<=fabs(ex)+fabs(ey))break;
        }
        if(h==4)zbuf[row][col]=farZ+32;
    }
}
static int sampleTriangle(int m,int i,int mode,int check){
    float x[3],y[3],z[3];
    for(int j=0;j<3;j++){
        const FV &v=*fv(m,i+j);
        x[j]=v.x;y[j]=v.y;z[j]=v.z;
        if(mode==1){x[j]+=.5f;y[j]+=.5f;}
        if(mode>=2){
            float bias=mode==2?.5f:mode==3?0.f:mode==5?2.5f:.9999f;
            x[j]=int(x[j]*4+bias)*.25f;y[j]=int(y[j]*4+bias)*.25f;
        }
    }
    float a=x[1]-x[0],b=y[1]-y[0],c=x[2]-x[0],d=y[2]-y[0];
    float det=a*d-b*c;
    if(fabs(det)<.01f)return 0;
    float dx=((z[1]-z[0])*d-(z[2]-z[0])*b)/det;
    float dy=((z[2]-z[0])*a-(z[1]-z[0])*c)/det;
    float guard=4.f+.5f*float(fabs(dx)+fabs(dy));
    int low=max(0,int(min(y[0],min(y[1],y[2]))));
    int high=min(479,int(max(y[0],max(y[1],y[2]))));
    for(int row=low;row<=high;row++){
        float sy=row+.5f,left=641,right=-1;
        for(int j=0;j<3;j++){
            int k=(j+1)%3;
            if(sy<min(y[j],y[k])||sy>max(y[j],y[k]))continue;
            if(y[j]==y[k]){
                left=min(left,min(x[j],x[k]));right=max(right,max(x[j],x[k]));
            }else{
                float v=x[j]+(x[k]-x[j])*(sy-y[j])/(y[k]-y[j]);
                left=min(left,v);right=max(right,v);
            }
        }
        if(left>right)continue;
        float pad=check?.003f:-.003f;
        if(!check&&(sy<=min(y[0],min(y[1],y[2]))||sy>=max(y[0],max(y[1],y[2]))))continue;
        int start=max(0,int(left+.5f-pad)),end=min(639,int(right-.5f+pad));
        float base=z[0]+(sy-y[0])*dy+(check?-guard:guard);
        if(check==2){
            Bounds &o=box[m][i/3];
            if(start>end)continue;
            Bands *mask=largeMask[m][i/3];
            if(mask&&(m==1||m==2||m==3||m==4||m==9)){
                Outline &outline=outlines[mask-bands];
                for(int col=start;col<=end;col++){
                    if(base+(col+.5f-x[0])*dx>zbuf[row][col])continue;
                    includeSample(outline.x[col/4],col,row);
                    includeSample(outline.y[row/4],col,row);
                }
            }else if(mask){
                unsigned __int64 &bits=mask->row[row/16];
                for(int col=start;col<=end;){
                    unsigned __int64 bit=((unsigned __int64)1)<<(col/16);
                    int limit=min(end+1,(col/16+1)*16);
                    if(!(bits&bit)){
                        while(col<limit&&base+(col+.5f-x[0])*dx>zbuf[row][col])col++;
                        if(col<limit)bits|=bit;
                    }
                    col=limit;
                }
            }
            if(row<o.t||row>o.b||start<o.l){
                int a=start;
                while(a<=end&&base+(a+.5f-x[0])*dx>zbuf[row][a])a++;
                if(a>end)continue;
                o.t=min(o.t,row);o.b=max(o.b,row);
                o.l=min(o.l,a);o.r=max(o.r,a);
            }
            int b=end;
            while(b>o.r&&b>=start&&base+(b+.5f-x[0])*dx>zbuf[row][b])b--;
            if(b>=start)o.r=max(o.r,b);
            continue;
        }
        for(int col=start;col<=end;col++){
            float zz=base+(col+.5f-x[0])*dx;
            float &target=zbuf[row][col];
            if(check){if(zz<=target)return 1;}
            else if(zz<target)target=zz;
        }
    }
    return 0;
}
// Treat each half of a screen-aligned layer independently. Preserve both
// triangles along a two-pixel guard around the diagonal, with no UV edits.
static BYTE openSky[480][640];
static int coveredHalves(float x,float y,float w,float h){
    float left=max(0.f,x),top=max(0.f,y),right=min(640.f,x+w),bottom=min(480.f,y+h);
    int mask=3;
    for(int b=max(0,int(top)-2);b<min(480,int(bottom)+3);b++){
        for(int a=max(0,int(left)-2);a<min(640,int(right)+3);a++){
            if(!openSky[b][a])continue;
            float d=(a-left)*(bottom-top)-(b-top)*(right-left);
            float guard=2*(bottom-top+right-left);
            if(d>=-guard)mask&=~1;
            if(d<=guard)mask&=~2;
            if(!mask)return 0;
        }
    }
    return mask;
}
static int earlyCount[4],emptyHalo,emptyPanel,skyCount,sunCount;
static void layers(Early &e,int k){
    const unsigned *rows=route.sky[extended][k];
    for(int y=0;y<15;){
        int end=y+1;
        unsigned row=rows[y]&0xfffff,skip=rows[y]>>20;
        while(end<15&&(rows[end]&0xfffff)==row)end++;
        int shift=0;
        for(int x=0;x<20;){
            if(row&(1u<<x)){x++;continue;}
            int right=x+1;
            while(right<20&&!(row&(1u<<right)))right++;
            if(!(skip&1)){
                int bits=coveredHalves(x*32.f,y*32.f,(right-x)*32.f,(end-y)*32.f);
                e.sky[y]|=unsigned(bits)<<shift;
                skyCount+=(bits&1)+(bits>>1);
            }
            shift+=2;skip>>=1;x=right;
        }
        y=end;
    }
    V sun(.39f,.3f,.88f);
    float sz=F.x*sun.x+F.y*sun.y+F.z*sun.z;
    if(sz>.4f){
        float sx=320+382*(R.x*sun.x+R.y*sun.y+R.z*sun.z)/sz;
        float sy=240-382*(U.x*sun.x+U.y*sun.y+U.z*sun.z)/sz;
        if(sx>-200&&sx<840&&sy>-200&&sy<680){
            e.sun=BYTE(coveredHalves(sx-184,sy-184,368,368));
            sunCount+=(e.sun&1)+(e.sun>>1);
        }
    }
}
#include "windows.inc"
static int outside(const Window &w,int x,int y){return x<w.left||x>=w.right||y<w.top||y>=w.bottom;}
// Estimate depth traffic at one sample per 8x8 block. This selects
// an ordering only. No sample can remove geometry or change clipping.
struct OrderSample { int cell,z,ordinal; };
static int trimViews,trimSamples,trimFaces;
static int choices[8][8];
// Attribute rejected samples to the triangle that stopped them. If a
// winner is moved, replay the depth it covered so exposed work is charged
// to that winner. Only a full replay can authorize a new batch.
static const int sampleMaterial[]={1,24,8,2,3,4,7,10,27,9,11};
static int groupCount[28],groupSavings[28];
struct Extent {float l,t,r,b,nearZ,farZ;int first,locked;};
static Extent boundsByMat[28][TRIM_LIMIT];
static int lengths[28];
static int tiePossible(int m,int i,int o,int j){
    const Extent &a=boundsByMat[m][i],&b=boundsByMat[o][j];
    if(a.l>b.r+2||a.r+2<b.l||a.t>b.b+2||a.b+2<b.t||
       a.nearZ>b.farZ+32||a.farZ+32<b.nearZ)return 0;
    int ignored=0;
    return !depthSafe(a.first,b.first,ignored,m,o);
}
struct DepthCell {int z,shadow,owner;};
static int replay(const OrderSample *samples,int *start,int *sequence,int n,
                  const SplitPlan &plan,int *score){
    static DepthCell cell[4800];
    int cost=0;
    for(int i=0;i<4800;i++){cell[i].z=cell[i].shadow=65536;cell[i].owner=-1;}
    for(int step=0;step<n+GROUPS;step++){
        int code=step<n?sequence[step]:0;
        int g=step-n;
        if(step>=n){
            int mat=plan.material[g];
            if(!mat)continue;
            for(int u=0;u<11;u++)if(sampleMaterial[u]==mat)code=-1-u;
        }
        int idx=abs(code)-1,m=sampleMaterial[idx];
        const TrimGroup *mask=NULL;
        for(int k=0;k<GROUPS;k++)if(plan.material[k]==m)mask=plan.batch+k;
        int lo=start[idx],hi=start[idx+1];
        for(int j=lo;j<hi;j++){
            const OrderSample &s=samples[code<0?hi-1-(j-lo):j];
            if(mask&&!!omitted(mask->mask,s.ordinal)!=(step>=n))continue;
            DepthCell &d=cell[s.cell];
            if(s.z<d.z||(code>0&&s.z==d.z)){
                if(score&&d.owner>=0)score[d.owner]++;
                d.shadow=d.z;d.z=s.z;d.owner=step<n?m*TRIM_LIMIT+s.ordinal:-1;
                cost++;
            }else if(score&&d.owner>=0&&s.z<d.shadow){
                score[d.owner]--;d.shadow=s.z;
            }
        }
    }
    return cost;
}
static void extendGroups(const Early &e,const Window *ws,const OrderSample *samples,
                         int *start,int plate,SplitPlan &plan,const WallOrder &walls){
    static int score[28*TRIM_LIMIT];
    int seq[11],n=0;
    seq[n++]=8;
    if(plate)seq[n++]=9;
    for(int p=e.reverseCount;p<e.groupEnd;p++)seq[n++]=1+p;
    for(p=e.reverseCount;p>0;p--)seq[n++]=-p;
    for(p=e.groupEnd;p<7;p++)seq[n++]=1+p;
    seq[n++]=10;seq[n++]=11;
    if(!plate)seq[n++]=9;
    memset(lengths,0,sizeof(lengths));
    for(int a=0;a<11;a++){
        int m=sampleMaterial[a];
        for(int j=0;j<count[m];j+=3)if(keep[m][j/3]){
            int t=lengths[m]++;
            if(t>=TRIM_LIMIT)return;
            Extent &b=boundsByMat[m][t];
            b.first=j;b.locked=0;
            b.l=b.t=b.nearZ=65536;b.r=b.b=b.farZ=-65536;
            for(int i=0;i<3;i++){
                FV &v=*fv(m,j+i);
                b.l=min(b.l,v.x);b.r=max(b.r,v.x);b.t=min(b.t,v.y);b.b=max(b.b,v.y);
                b.nearZ=min(b.nearZ,v.z);b.farZ=max(b.farZ,v.z);
            }
            for(i=0;i<SKY_WINDOW;i++)if(ws[i].material==m&&3*t>=ws[i].first&&3*t<ws[i].first+ws[i].length)b.locked=1;
        }
    }
    int slot=GROUPS-1;
    if(plan.batch[slot].late){plan.material[slot]=1;slot--;}
    memset(score,0,sizeof(score));
    int base=replay(samples,start,seq,n,plan,score);
    for(int m=1;m<28&&slot>=0;m++){
        int len=lengths[m];
        if(!len||(m==9&&walls.signature))continue;
        int old=m==1&&plan.material[GROUPS-1]==1;
        int at=old?GROUPS-1:slot;
        TrimGroup trial=plan.batch[at];
        int *value=score+m*TRIM_LIMIT;
        int threshold=old?5:m>=7?34:22;
        int potential=0;
        for(int i=0;i<len;i++)if(value[i]>0)potential+=value[i];
        if(potential<threshold)continue;
        BYTE needed[TRIM_LIMIT];
        for(i=len-1;i>=0;i--){
            if(value[i]<=0||omitted(trial.mask,i)||boundsByMat[m][i].locked)continue;
            memset(needed,0,i+1);needed[i]=1;
            int gain=0,ok=1,added=0;
            for(int h=i;h>=0&&ok;h--)if(needed[h]){
                gain+=value[h];added++;
                if(boundsByMat[m][h].locked){ok=0;break;}
                // The late LESS draw must not surrender a possible tie
                // to an earlier material that stays in the main pass.
                for(int o=1;o<m&&ok;o++)for(int j=0;j<lengths[o];j++){
                    if(tiePossible(m,h,o,j)){ok=0;break;}
                }
                for(int t=0;t<h;t++)if(!needed[t]&&!omitted(trial.mask,t)&&tiePossible(m,h,m,t))needed[t]=1;
            }
            if(!ok||gain<=0||trial.late+added>256||trial.late+added>=len)continue;
            for(h=0;h<=i;h++)if(needed[h])trial.mask[h>>3]|=BYTE(1<<(h&7));
            trial.late+=WORD(added);
        }
        if(trial.late==plan.batch[at].late)continue;
        trial.count=WORD(len);
        SplitPlan next=plan;next.material[at]=BYTE(m);next.batch[at]=trial;
        int work=replay(samples,start,seq,n,next,NULL);
        if(base-work<threshold)continue;
        groupCount[m]++;groupSavings[m]+=base-work;
        plan=next;if(!old)slot--;
        memset(score,0,sizeof(score));
        base=replay(samples,start,seq,n,plan,score);
    }
}
static void chooseOrder(Early &e,const Window *ws,SplitPlan &plan,const WallOrder &walls){
    TrimGroup &group=plan.batch[GROUPS-1];
    enum { WIDTH=80, CELLS=4800, LIMIT=65536 };
    static OrderSample samples[LIMIT];
    int start[12],used=0,plate=0;
    int source[TRIM_LIMIT],nt=0;
    BYTE locked[TRIM_LIMIT];
    double area=0;
    for(int j=0;j<count[27];j+=3)if(keep[27][j/3])area+=sizePx[27][j/3];
    plate=area>=4000.;
    for(int a=0;a<11;a++){
        int m=a<7?middleMaterials[a]:a==7?10:a==8?27:a==9?9:11;
        start[a]=used;
        int ordinal=0;
        for(int i=0;i<count[m];i+=3)if(keep[m][i/3]){
            const Window *w=NULL;
            for(int h=0;h<SKY_WINDOW;h++)if(ws[h].material==m&&ordinal>=ws[h].first&&ordinal<ws[h].first+ws[h].length){w=ws+h;break;}
            if(!a){
                if(nt<TRIM_LIMIT){source[nt]=i;locked[nt]=BYTE(w!=NULL);}
                nt++;
            }
            ordinal+=3;
            Tri t;
            for(h=0;h<3;h++)t.v[h]=*fv(m,i+h);
            SetupTriangle s;s.init(t,.5);
            int x0=max(0,min(s.x[0],min(s.x[1],s.x[2]))/32);
            int x1=min(79,max(s.x[0],max(s.x[1],s.x[2]))/32);
            int y0=max(0,min(s.y[0],min(s.y[1],s.y[2]))/32);
            int y1=min(59,max(s.y[0],max(s.y[1],s.y[2]))/32);
            for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
                int sx=8*x+4,sy=8*y+4;
                double z;
                if(!s.sample(4*sx+2,4*sy+2,z))continue;
                if(w&&outside(*w,sx,sy)&&(!w[MAX_WINDOWS].length||outside(w[MAX_WINDOWS],sx,sy)))continue;
                if(used==LIMIT)return;
                samples[used].ordinal=ordinal/3-1;samples[used].cell=y*WIDTH+x;samples[used++].z=int(z+.5);
            }
        }
    }
    start[11]=used;
    int initial[CELLS],depth[CELLS];
    memset(initial,0x7f,sizeof(initial));
    for(j=start[7];j<start[8+plate];j++){
        OrderSample &s=samples[j];
        initial[s.cell]=min(initial[s.cell],s.z);
    }
    int best=0x7fffffff;
    for(int p=plate?3:0;p<=(plate?3:7);p++)for(int q=p;q<=(p?7:0);q++){
        int cost=0;
        memcpy(depth,initial,sizeof(depth));
        for(int r=0;r<3;r++){
            int step=r==1?-1:1;
            int from=r==0?start[p]:r==1?start[p]-1:start[q];
            int stop=r==0?start[q]:r==1?-1:start[7];
            for(int u=from;u!=stop;u+=step){
                OrderSample &s=samples[u];int &d=depth[s.cell];
                if(r==1?s.z<d:s.z<=d){d=s.z;cost++;}
            }
        }
        // Avoid a new comparison state and pointer gather for small gains.
        if(p&&!plate)cost+=42;
        if(cost<best){best=cost;e.reverseCount=BYTE(p);e.groupEnd=BYTE(q);}
    }
    choices[e.reverseCount][e.groupEnd]++;
    // Keep each scissored interval intact. Estimate saving on a deferred
    // triangle by comparing it with earlier and later opaque surfaces.
    do {
    if(!nt||nt>TRIM_LIMIT)break;
    int ahead[CELLS],behind[CELLS],score[TRIM_LIMIT]={0};
    memcpy(ahead,initial,sizeof(ahead));
    memset(behind,0x7f,sizeof(behind));
    int p0=e.reverseCount,q0=e.groupEnd;
    for(int g=1;g<11;g++){
        if(g==7||(g==8&&plate))continue;
        int *grid=g<q0?ahead:behind;
        for(int u=start[g];u<start[g+1];u++){
            const OrderSample &s=samples[u];
            grid[s.cell]=min(grid[s.cell],s.z);
        }
    }
    for(int u=0;u<start[1];u++){
        const OrderSample &s=samples[u];
        if(s.z>=ahead[s.cell])continue;
        if(s.z>behind[s.cell])score[s.ordinal]++;
        else if(behind[s.cell]<ahead[s.cell])score[s.ordinal]--;
    }
    // A deferred face is drawn with LESS, in reverse ordinal order.
    // Earlier faces which can tie it must move too. Grow each such set
    // backwards until all its dependencies are included.
    BYTE selected[TRIM_LIMIT]={0},needed[TRIM_LIMIT];
    int total=0;
    for(int i=nt-1;i>=0;i--){
        if(score[i]<=0||locked[i]||selected[i])continue;
        memset(needed,0,nt);needed[i]=1;
        int value=0,ok=1;
        for(int h=i;h>=0&&ok;h--)if(needed[h]){
            value+=score[h];
            for(int j=0;j<h;j++){
                if(needed[j]||selected[j])continue;
                if(separated(1,source[h],source[j]))continue;
                int dummy=0;
                if(depthSafe(source[h],source[j],dummy,1))continue;
                if(locked[j]){ok=0;break;}
                needed[j]=1;
            }
        }
        if(ok&&value>0)for(h=0;h<=i;h++)if(needed[h]){selected[h]=1;total++;}
    }
    if(!total||total>=nt||total>256)break;
    // Replay the two grouped orders on the sparse grid. Reject moves
    // that just trade one material's work for another's.
    int delta=0;
    for(int trial=0;trial<2;trial++){
        memcpy(depth,initial,sizeof(depth));
        int cost=0;
        for(int r=0;r<7;r++){
            int lo[]={p0,0,q0,9,10,8,0};
            int hi[]={q0,p0,7,10,11,plate?8:9,trial};
            int rev=r==1||r==6;
            int first=start[lo[r]],last=start[hi[r]];
            for(int a=first;a<last;a++){
                int idx=rev?last-1-(a-first):a;
                OrderSample &s=samples[idx];
                if(idx<start[1]&&trial&&selected[s.ordinal]!=(r==6))continue;
                int &d=depth[s.cell];
                if(rev?s.z<d:s.z<=d){d=s.z;cost++;}
            }
        }
        delta+=trial?-cost:cost;
    }
    if(delta<40)break;
    group.count=WORD(nt);group.late=WORD(total);
    for(i=0;i<nt;i++)if(selected[i])group.mask[i>>3]|=BYTE(1<<(i&7));
    trimViews++;trimSamples+=delta;trimFaces+=total;
    }while(0);
    extendGroups(e,ws,samples,start,plate,plan,walls);

}
#include "gather.inc"
static void prune(Early &e){
    BYTE *masks[4]={e.face,e.reflection,e.sprite,route.visibility.ring[extended][frameIndex]};
    int limits[4]={4096,256,haloCount,192};
    e.halos=WORD(haloCount);
    for(int g=0;g<4;g++)for(int i=0;i<limits[g];i++){
        const Span &s=sources[g][i];
        if(s.first>=s.end){
            // A clipped-away halo or ring face can also bypass setup.
            // Keep the queue ordinal and any associated light emissions.
            if(g==2||g==3&&s.material){
                masks[g][i>>3]|=BYTE(1<<(i&7));
                if(g==2)emptyHalo++;else emptyPanel++;
            }
            continue;
        }
        int m=s.material,j;
        for(j=s.first;j<s.end;j+=3)if(keep[m][j/3])break;
        if(j!=s.end)continue;
        masks[g][i>>3]|=BYTE(1<<(i&7));
        for(j=s.first;j<s.end;j+=3)keep[m][j/3]=2;
        earlyCount[g]+=(s.end-s.first)/3;
        e.removed+=WORD((s.end-s.first)/3);
    }
    // Match the logical stream remaining after early skips. Signatures
    // and list-length checks below apply only to the residual spans.
    for(int m=0;m<28;m++){
        int dst=0;
        for(int j=0;j<count[m];j+=3){
            if(keep[m][j/3]==2)continue;
            if(j!=dst){
                keep[m][dst/3]=keep[m][j/3];
                memcpy(refs[m]+dst,refs[m]+j,3*sizeof(void*));
            }
            dst+=3;
        }
        count[m]=dst;
    }
}
static int compileVis(){
    makeCases();preset(0);choice[REFLECT]=1;
    city=0;
    FILE *in=fopen("assets/ROUTE.DAT","rb");if(!in)return 2;
    size_t bytes=fread(&route,1,sizeof(route),in);fclose(in);
    if(bytes!=sizeof(route)-sizeof(route.step)+route.steps*2)return 3;
    initMaterials();
    memset(&route.visibility,0,sizeof(route.visibility));
    if(!compactRoute())return 3;
    // Both ranges must use the same conservative omissions.
    static Visibility candidate;
    for(extended=0;extended<=1;extended++){
        Visibility &v=extended?candidate:route.visibility;
        int used=0;
        plan();
        for(int k=0;k<710;k++){
            frameIndex=k;
            float time=k<630?k/629.f:k<702?(k-630)/71.f:(k-702+.4f)/8;
            v.offset[k]=used;
            memset(sources,0,sizeof(sources));
            memset(openSky,0,sizeof(openSky));
            Early &e=route.visibility.early[extended][k];
            if(!prepare(cases,time))return 4;
            memset(keep,0,sizeof(keep));
            initBounds();
            // Include the combination of a shifted sample center and
            // quarter-pixel setup when bounding surviving world polygons.
            for(int mode=0;mode<6;mode++){
                memset(zbuf,0x7f,sizeof(zbuf));
                for(int j=0;j<int(sizeof(opaqueOrder)/sizeof(int));j++){
                    int m=opaqueOrder[j];
                    // The last grid guards clip rectangles only. A face already
                    // discarded by visibility cannot justify a smaller rectangle.
                    for(int i=0;i<count[m];i+=3)
                        if(mode!=5||keep[m][i/3])sampleTriangle(m,i,mode,0);
                }
                if(mode<5)for(int y=0;y<480;y++)for(int x=0;x<640;x++)
                    if(zbuf[y][x]>=63990.f)openSky[y][x]=1;
                // Finish conventional visibility before closing interior
                // diagonals for the trim and high-coverage opaque surfaces.
                for(int pass=0;pass<2;pass++){
                    if(pass)for(int h=0;h<11;h++){
                        int mat=opaqueOrder[h];
                        for(int a=0;a+5<count[mat];a+=3)
                            if(keep[mat][a/3]&&keep[mat][a/3+1])closeDiagonal(mat,a,mode);
                    }
                    for(int m=0;m<28;m++)if(pass==int(m==1||highFill(m))){
                        for(int i=0;i<count[m];i+=3){
                            if(mode==5&&(!large[m][i/3]||!keep[m][i/3]))continue;
                            if(large[m][i/3]){
                                sampleTriangle(m,i,mode,2);
                                keep[m][i/3]=BYTE(box[m][i/3].r>=0);
                            }else if(!keep[m][i/3]&&sampleTriangle(m,i,mode,1))keep[m][i/3]=1;
                        }
                    }
                }
            }
            layers(e,k);
            buildWindows(e,k,v.windows[k],v.walls[k]);
            chooseOrder(e,v.windows[k],v.split[k],v.walls[k]);
            compileGather(e,v.windows[k],v.split[k],v.walls[k],v.gather[k]);
            prune(e);
            for(int m=0;m<28;m++){
                v.vertices[k][m]=WORD(count[m]);
                for(int i=0;i<count[m];i+=3){
                    float size=.5f*float(fabs(edge(*fv(m,i),*fv(m,i+1),*fv(m,i+2))));
                    area[m]+=size;tested[m]++;
                    if(keep[m][i/3])continue;
                    saved[m]+=size;lateRemoved[m]++;
                    if(!i||keep[m][i/3-1]){
                        if(used>=MAX_RUNS)return 5;
                        v.runs[k][m]++;runs[m]++;
                        v.hidden[used++].first=WORD(i);
                    }
                    v.hidden[used-1].length+=3;
                }
                for(int j=used-v.runs[k][m];j<used;j++){
                    HiddenRun &r=v.hidden[j];r.signature=positionKey(m,r.first,r.length);
                }
            }
        }
        v.offset[710]=used;
        printf("visibility runs %d\n",used);
    }
    printf("early static=%d reflections=%d sprites=%d sky=%d sun=%d over 1420 views\n",
        earlyCount[0],earlyCount[1],earlyCount[2],skyCount,sunCount);
    // Command ordinals depend on range. The residual material lists
    // must nevertheless be identical after removing each set of sources.
    printf("empty halos %d panels %d\n",emptyHalo,emptyPanel);
    reportWindows();
    for(int g=1;g<28;g++)if(groupCount[g])printf("extra %d views %d savings %.1f/view\n",g,groupCount[g],64.*groupSavings[g]/1420);
    printf("trim groups %d triangles %d estimated saved %.1f/view\n",trimViews,trimFaces,64.*trimSamples/1420);
    for(int p=0;p<=7;p++)for(int q=p;q<=7;q++)if(choices[p][q])printf("sequence %d %d views %d\n",p,q,choices[p][q]);
    printf("early ring triangles %d\n",earlyCount[3]);
    memcpy(candidate.ring,route.visibility.ring,sizeof(candidate.ring));
    // Both ranges must produce identical window schedules.
    memcpy(candidate.merges,route.visibility.merges,sizeof(candidate.merges));
    memcpy(candidate.early,route.visibility.early,sizeof(candidate.early));
    if(memcmp(&candidate,&route.visibility,sizeof(candidate))){
        for(int j=0;j<int(sizeof(candidate));j++)if(((BYTE*)&candidate)[j]!=((BYTE*)&route.visibility)[j]){
            printf("range mismatch at %d early size %d view %d field %d\n",j,sizeof(Early),j/sizeof(Early),j%sizeof(Early));break;
        }
        return 6;
    }
    unsigned h=2166136261u;
    for(unsigned i=0;i<bytes;i++)h=(h^((BYTE*)&route)[i])*16777619u;
    FILE *out=fopen("assets/ROUTE.DAT","wb");
    if(!out||fwrite(&route,1,bytes,out)!=bytes||fclose(out))return 7;
    out=fopen("src/route_id.h","w");if(!out)return 8;
    fprintf(out,"#define ROUTE_HASH %uu\n",h);
    for(int m=0;m<28;m++)if(tested[m])printf("%d: %d/%d runs %d area %.3f/%.3f\n",m,lateRemoved[m],tested[m],runs[m],saved[m]/1420,area[m]/1420);
    return fclose(out)!=0;
}
}
int main(){_controlfp(_PC_53|_RC_NEAR,_MCW_PC|_MCW_RC);return Vault::compileVis();}
