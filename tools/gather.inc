// Schedule live triangle references only. No positions, shading or frames.
static int sourceID[4096],ids[4096],clipID[4096];
// A pair can be inverted only if the later face is strictly
// nearer at every common sample, or the two never intersect.
static int mayPass(int m,int x,int y,int &samples){
    int a=sourceID[x],b=sourceID[y];
    if(separated(m,a,b))return 1;
    return m!=5&&m!=6&&depthSafe(a,b,samples,m,m,1);
}
// Move an entire unclipped gap through a neighbouring window to
// coalesce it with the next gap. Never split a window or a gap.
static void closeGaps(int m,int n){
    for(int pass=0;pass<2;pass++){
        for(int a=0;a<n;){
            int b=a+1;
            while(b<n&&clipID[ids[b]]==clipID[ids[a]])b++;
            if(clipID[ids[a]]>=0||b==n){a=b;continue;}
            int c=b+1;
            while(c<n&&clipID[ids[c]]==clipID[ids[b]])c++;
            if(c==n||clipID[ids[c]]!=-1){a=c;continue;}
            int d=c+1;
            while(d<n&&clipID[ids[d]]==-1)d++;
            // Prefer the smaller transaction. A gap crossing a clip
            // has to clear every triangle in that clip.
            int moved=0;
            for(int trial=0;trial<2&&!moved;trial++){
                int left=(b-a<d-c)^trial,lo=left?a:b,mid=left?b:c,hi=left?c:d;
                int ok=1,samples=0;
                for(int i=mid;i<hi&&ok;i++)for(int j=lo;j<mid;j++)
                    if(!mayPass(m,ids[i],ids[j],samples)){ok=0;break;}
                if(!ok)continue;
                static int tmp[MAX_PACK];
                memcpy(tmp,ids+lo,(mid-lo)*sizeof(int));
                memmove(ids+lo,ids+mid,(hi-mid)*sizeof(int));
                memcpy(ids+lo+hi-mid,tmp,(mid-lo)*sizeof(int));
                moved=1;
            }
            if(!moved)a=c;
        }
    }
}
static void sortBatch(int m,int first,int end){
    int n=end-first;
    if(n<3||n>TRIM_LIMIT)return;
    static BYTE edgeTo[TRIM_LIMIT][TRIM_LIMIT];
    static int sorted[TRIM_LIMIT],deps[TRIM_LIMIT],priority[TRIM_LIMIT];
    int *item=ids+first;
    for(int i=0;i<n;i++){
        deps[i]=priority[i]=0;
        for(int j=0;j<i;j++){
            int samples=0;
            int ok=mayPass(m,item[i],item[j],samples);
            edgeTo[i][j]=BYTE(!ok);
            if(!ok)deps[i]++;
            else priority[i]+=samples;
        }
    }
    // Give blockers the same priority as the best face they unlock.
    for(i=n-1;i>0;i--)if(priority[i])
        for(int j=0;j<i;j++)if(edgeTo[i][j])priority[j]=max(priority[j],priority[i]);
    for(i=0;i<n;i++){
        int best=-1;
        for(int j=0;j<n;j++)if(!deps[j]&&(best<0||priority[j]>priority[best]))best=j;
        sorted[i]=item[best];deps[best]=-1;
        for(j=best+1;j<n;j++)deps[j]-=edgeTo[j][best];
    }
    memcpy(item,sorted,n*sizeof(int));
}
static void nearer(int m,int first,int end){
    sortBatch(m,first,end);
    for(int i=first+1;i<end;i++){
        int id=ids[i],a=sourceID[id],best=i;
        if(sizePx[m][a/3]<8.)continue;
        for(int j=i-1;j>=first&&j>=i-96;j--){
            int b=sourceID[ids[j]];
            if(separated(m,a,b))continue;
            int samples=0;
            if(!depthSafe(a,b,samples,m,m,1))break;
            if(samples)best=j;
        }
        if(best<i){
            memmove(ids+best+1,ids+best,(i-best)*sizeof(int));
            ids[best]=id;
        }
    }
}
// Keep intersecting pairs in submission order. Two queues preserve order
// within each depth mode. A dependency only blocks the opposite queue.
static void batchEffects(int m,int start,int end){
    static int safe[4096],list[2][4096],need[4096],trial[4096],best[4096],chosen[4096];
    int len=end-start;
    if(!len)return;
    double gain=-1.e30;
    for(int expand=0;expand<2;expand++){
        int n[2]={0,0};
        double area=0.;
        for(int i=start;i<end;i++){
            int t=ids[i],a=sourceID[t];
            int z=safe[t]=clipID[t]==SKY_WINDOW||(expand&&cells(m,a,0));
            if(z)area+=sizePx[m][a/3];
            need[t]=0;
            for(int j=n[1-z]-1;j>=0;j--)if(!separated(m,a,sourceID[list[1-z][j]])){
                need[t]=j+1;break;
            }
            list[z][n[z]++]=t;
        }
        for(int initial=-1;initial<2;initial++){
            int at[2]={0,0},mode=initial,last=-1,run=0,calls=0,switches=0;
            for(i=0;i<len;i++){
                if(initial<0)mode=safe[ids[start+i]];
                else if(at[mode]==n[mode]||need[list[mode][at[mode]]]>at[1-mode])mode=1-mode;
                trial[i]=list[mode][at[mode]++];
                if(mode!=last){run=0;switches+=mode;last=mode;}
                if(run++%256==0)calls++;
            }
            double score=area-1900.*calls-2500.*switches;
            if(score<=gain)continue;
            gain=score;
            for(i=0;i<len;i++){
                best[i]=trial[i];chosen[i]=safe[trial[i]]?SKY_WINDOW:-1;
            }
        }
    }
    for(int i=0;i<len;i++){ids[start+i]=best[i];clipID[best[i]]=chosen[i];}
}
static void compileGather(Early &e,Window *ws,const SplitPlan &plan,const WallOrder &walls,Gather &out){
    memset(&out,0,sizeof(out));
    for(int m=0;m<28;m++){
        int g=groupIndex(&plan,m),fx=m==5||m==6,wall=m==9&&walls.signature;
        int base=out.offset[m],spans=out.spans[m];
        out.offset[m+1]=WORD(base);out.spans[m+1]=BYTE(spans);
        int reverse=0;
        for(int j=0;j<e.reverseCount;j++)if(middleMaterials[j]==m)reverse=1;
        if(!fx&&!wall&&g<0&&!reverse&&m!=2&&m!=3&&m!=4&&m!=7&&m!=9)continue;
        int n=0;
        for(j=0;j<count[m];j+=3)if(keep[m][j/3])sourceID[n++]=j;
        if(!n||base+n>MAX_PACK)continue;
        int mainCount=n-(g>=0?plan.batch[g].late:0);
        int at=reverse?mainCount:0,tail=n;
        if(g>=0&&n!=plan.batch[g].count)exit(65);
        for(j=0;j<n;j++){
            clipID[j]=-1;
            if(wall)ids[j]=walls.triangle[j];
            else if(g>=0&&omitted(plan.batch[g].mask,j))ids[--tail]=j;
            else ids[reverse?--at:at++]=j;
        }
        for(j=0;j<SKY_WINDOW;j++){
            const Window &w=ws[j],&other=ws[j+MAX_WINDOWS];
            if(!w.length||!(w.material==m||(m==5&&w.material==31)||(m==6&&w.material==30)))continue;
            if(w.n!=3*n)exit(66);
            // Contract only single rectangles, retaining a two-pixel
            // margin around the union of all six coverage estimates.
            if(!other.length&&w.material<28){
                Bounds b={640,480,0,0};
                for(int h=w.first/3;h<(w.first+w.length)/3;h++){
                    int t=sourceID[h]/3;
                    Bounds required=requiredBox(m,t);
                    b.l=min(b.l,required.l);b.t=min(b.t,required.t);
                    b.r=max(b.r,required.r);b.b=max(b.b,required.b);
                }
                Window &cut=ws[j];
                if(b.l>0)cut.left=WORD(max(w.left,b.l+2));
                if(b.t>0)cut.top=WORD(max(w.top,b.t+2));
                if(b.r<640)cut.right=WORD(min(w.right,b.r-2));
                if(b.b<480)cut.bottom=WORD(min(w.bottom,b.b-2));
            }
            for(int h=w.first/3;h<(w.first+w.length)/3;h++)clipID[h]=w.material>=30?SKY_WINDOW:j;
            int move=other.length?(other.n%3==1?other.n:0):other.first;
            if(move&&!wall&&!reverse&&g<0){
                int src=w.first/3,num=w.length/3,dst=(move-1)/3;
                int temp[32],gap=abs(dst-src);
                if(num>32||dst+num>n||gap+num>64)exit(67);
                memcpy(temp,ids+src,num*sizeof(int));
                memmove(ids+(dst<src?dst+num:src),ids+(dst<src?dst:src+num),gap*sizeof(int));
                memcpy(ids+dst,temp,num*sizeof(int));
            }
        }
        closeGaps(m,mainCount);
        for(j=0;j<mainCount;){
            int key=clipID[ids[j]],end=j+1;
            int effect=fx&&(m==6||!e.waterWrites)&&(key<0||key==SKY_WINDOW);
            while(end<mainCount){
                int next=clipID[ids[end]];
                if(next!=key&&!(effect&&(next<0||next==SKY_WINDOW)))break;
                end++;
            }
            if(effect)batchEffects(m,j,end);
            else if(!fx)nearer(m,j,end);
            j=end;
        }
        if(!fx)nearer(m,mainCount,n);
        for(j=0;j<mainCount;){
            int key=clipID[ids[j]],end=j+1;
            while(end<mainCount&&clipID[ids[end]]==key)end++;
            if(key>=0){
                if(spans>=MAX_SPANS)exit(68);
                SpanClip &c=out.clip[spans++];
                c.first=WORD(j);c.length=WORD(end-j);c.slot=WORD(key);
            }
            j=end;
        }
        for(j=0;j<n;j++)out.order[base+j]=WORD(ids[j]);
        out.offset[m+1]=WORD(base+n);out.spans[m+1]=BYTE(spans);
    }
}
