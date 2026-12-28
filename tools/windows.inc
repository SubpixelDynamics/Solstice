// Visibility compiler only. Clip a triangle against a candidate rectangle
// to estimate raster work. Runtime geometry and interpolation never change.
struct XY { float a[2]; };
static double clippedArea(int m,int j,const Bounds &b){
    XY p[2][10];
    int n=3;
    for(int h=0;h<3;h++){
        FV &v=*fv(m,j+h);p[0][h].a[0]=v.x;p[0][h].a[1]=v.y;
    }
    int planes[4]={b.l,b.t,b.r,b.b};
    for(int k=0;k<4&&n;k++){
        XY *q=p[k&1],*o=p[1-(k&1)];
        int dim=k&1,used=0;
        for(int i=0;i<n;i++){
            XY &a=q[i],&c=q[(i+1)%n];
            float s=a.a[dim]-planes[k],t=c.a[dim]-planes[k];
            if(k>=2){s=-s;t=-t;}
            if(s>=0)o[used++]=a;
            if((s<0)!=(t<0)){
                o[used].a[dim]=float(planes[k]);
                o[used++].a[1-dim]=a.a[1-dim]+(c.a[1-dim]-a.a[1-dim])*s/(s-t);
            }
        }
        n=used;
    }
    double area=0;
    for(int i=1;i+1<n;i++)area+=fabs((p[0][i].a[0]-p[0][0].a[0])*(p[0][i+1].a[1]-p[0][0].a[1])-
        (p[0][i].a[1]-p[0][0].a[1])*(p[0][i+1].a[0]-p[0][0].a[0]));
    return area*.5;
}
static double sizePx[28][4096],benefit[32];
static int uses[32];
// Keep tight visibility bounds for high-fill opaque surfaces.
static int highFill(int m){return m==2||m==3||m==4||m==9;}
static void initBounds(){
    int slots=0;
    memset(bands,0,sizeof(bands));
    for(int m=0;m<28;m++)for(int i=0;i<count[m];i+=3){
        int t=i/3;
        Bounds &b=box[m][t];b.l=640;b.r=-1;b.t=480;b.b=-1;
        sizePx[m][t]=fabs(edge(*fv(m,i),*fv(m,i+1),*fv(m,i+2)))*.5;
        largeMask[m][t]=sizePx[m][t]>=(highFill(m)?5000.:9000.)&&slots<256?bands+slots++:NULL;
        if(largeMask[m][t]&&(m==1||highFill(m))){
            Outline &o=outlines[slots-1];
            for(int a=0;a<160;a++)o.x[a]=b;
            for(int d=0;d<120;d++)o.y[d]=b;
        }
        large[m][t]=BYTE(sizePx[m][t]>=420.);
    }
}
static Bounds padded(Bounds b){
    b.l=max(0,b.l-4);b.t=max(0,b.t-4);
    b.r=min(640,b.r+5);b.b=min(480,b.b+5);return b;
}
static void saveWindow(Window &w,const Bounds &b,int m,int start,int end,int n){
    w.left=WORD(b.l);w.right=WORD(b.r);w.top=WORD(b.t);w.bottom=WORD(b.b);
    w.material=WORD(m);w.first=WORD(start);w.length=WORD(end-start);w.n=WORD(n);
}
static int outside(const Bounds &b,int l,int t,int r,int d){
    return (r-l)*(d-t)-max(0,min(r,b.r)-max(l,b.l))*max(0,min(d,b.b)-max(t,b.t));
}
// A conservative screen-space lower bound for all earlier depth writers.
// For every touched 2x2 cell, bound depth over the expanded tile and triangle.
// Expand before quantizing to include edge setup and subpixel rounding.
static float nearest[240][320];
static int cells(int m,int j,int deposit){
    float x=640,y=480,r=0,b=0,lo=65535,hi=0;
    for(int h=0;h<3;h++){
        const FV &v=*fv(m,j+h);
        x=min(x,v.x);y=min(y,v.y);r=max(r,v.x);b=max(b,v.y);
        lo=min(lo,v.z);hi=max(hi,v.z);
    }
    const FV &p=*fv(m,j),&q=*fv(m,j+1),&s=*fv(m,j+2);
    float det=edge(p,q,s),sign=det>0?1.f:-1.f;
    float dx=0,dy=0;
    if(fabs(det)>1){
        dx=((q.z-p.z)*(s.y-p.y)-(s.z-p.z)*(q.y-p.y))/det;
        dy=((s.z-p.z)*(q.x-p.x)-(q.z-p.z)*(s.x-p.x))/det;
    }
    float ex[3],ey[3],base[3];
    for(h=0;h<3;h++){
        const FV &a=*fv(m,j+h),&c=*fv(m,j+(h+1)%3);
        ex[h]=(a.y-c.y)*sign;ey[h]=(c.x-a.x)*sign;
        base[h]=float(2.1*(fabs(ex[h])+fabs(ey[h]))-a.x*ex[h]-a.y*ey[h]);
    }
    for(int t=max(0,int(y-1)/2);t<=min(239,int(b+1)/2);t++)
        for(int u=max(0,int(x-1)/2);u<=min(319,int(r+1)/2);u++){
            float px=2*u+1.f,py=2*t+1.f;
            for(h=0;h<3;h++)if(px*ex[h]+py*ey[h]+base[h]<0)break;
            if(h<3)continue;
            if(deposit){
                float bound=lo;
                if(fabs(det)>1){
                    float lower=p.z+dx*(px-p.x)+dy*(py-p.y)-float(3*(fabs(dx)+fabs(dy)));
                    bound=max(bound,lower);
                }
                nearest[t][u]=min(nearest[t][u],bound);
            }
            else{
                float upper=hi;
                if(fabs(det)>1){
                    float z=p.z+dx*(px-p.x)+dy*(py-p.y)+float(3*(fabs(dx)+fabs(dy)));
                    upper=min(hi,z);
                }
                if(nearest[t][u]<upper+16)return 0;
            }
        }
    return 1;
}
// Split large, partly hidden opaque polygons into two clipped draws.
// The hardware still sees the same three corners. Opaque edge overlap
// is harmless under LEQUAL. Blended draws require a proven empty gap.
struct Selection { Window w,extra; double score; };
static int splits[28];
static void partition(int m,int t,Selection &pick,double &best){
    Bands *mask=largeMask[m][t];
    if(!mask)return;
    Bounds byX[40],byY[30],empty={640,480,-1,-1};
    for(int x=0;x<40;x++)byX[x]=empty;
    int fine=m==1||highFill(m);
    for(int y=0;!fine&&y<30;y++){
        byY[y]=empty;
        unsigned __int64 bits=mask->row[y];
        for(x=0;bits;x++,bits>>=1)if(bits&1){
            Bounds &a=byX[x],&b=byY[y];
            b.l=min(b.l,x*16);a.l=x*16;
            a.r=b.r=x*16+15;
            a.t=min(a.t,y*16);a.b=y*16+15;
            b.t=y*16;b.b=y*16+15;
        }
    }
    const Bounds &full=box[m][t];
    for(int axis=0;axis<2;axis++){
        int n=axis?30:40;
        Bounds *line=axis?byY:byX;
        if(fine){
            Outline &o=outlines[mask-bands];
            line=axis?o.y:o.x;n=axis?120:160;
        }
        Bounds suffix[161],l=empty;
        suffix[n]=empty;
        for(int h=n-1;h>=0;h--){
            const Bounds &a=line[h],&b=suffix[h+1];
            Bounds c={min(a.l,b.l),min(a.t,b.t),max(a.r,b.r),max(a.b,b.b)};
            suffix[h]=c;
        }
        for(h=0;h<n-1;h++){
            Bounds &s=line[h];
            if(s.r<0)continue;
            l.l=min(l.l,s.l);l.t=min(l.t,s.t);l.r=max(l.r,s.r);l.b=max(l.b,s.b);
            Bounds r=suffix[h+1];
            if(r.r<0)break;
            Bounds a={max(l.l,full.l),max(l.t,full.t),min(l.r,full.r),min(l.b,full.b)};
            Bounds b={max(r.l,full.l),max(r.t,full.t),min(r.r,full.r),min(r.b,full.b)};
            a=padded(a);b=padded(b);
            if((m==5||m==6)&&b.l<=a.r&&b.t<=a.b)continue;
            // For a shared edge include one four-pixel guard band from
            // the other side in each outline before making the scissors
            // disjoint. The union still covers the padded sample footprint.
            double area=clippedArea(m,3*t,a)+clippedArea(m,3*t,b);
            if(fine){
                Bounds p=a,q=b;
                int seam=4*(h+1);
                const Bounds &next=line[h+1];
                if(axis){
                    p.b=seam;q.t=max(q.t,seam);
                    if(next.r>=0){p.l=min(p.l,max(0,next.l-4));p.r=max(p.r,min(640,next.r+5));}
                    q.l=min(q.l,max(0,s.l-4));q.r=max(q.r,min(640,s.r+5));
                }else{
                    p.r=seam;q.l=max(q.l,seam);
                    if(next.r>=0){p.t=min(p.t,max(0,next.t-4));p.b=max(p.b,min(480,next.b+5));}
                    q.t=min(q.t,max(0,s.t-4));q.b=max(q.b,min(480,s.b+5));
                }
                double disjoint=clippedArea(m,3*t,p)+clippedArea(m,3*t,q);
                if(disjoint<area){area=disjoint;a=p;b=q;}
            }
            double gain=sizePx[m][t]-area-(highFill(m)?7100:7200);
            if(gain>best){
                best=gain;
                Window &w=pick.w;
                saveWindow(w,a,m,w.first,w.first+3,w.n);
                saveWindow(pick.extra,b,m,w.first,w.first+3,w.n);
            }
        }
    }
}
// A clipped edge can quantize differently on the two sides of a seam.
// Keep water writes for the entire view if two triangles can hit one
// sample, even where the opaque layer would have hidden both.
static unsigned short seenWater[480][640];
static unsigned short waterStamp;
static int guardedViews;
static inline int edgePass(int e,int nx,int ny){
    return e>0||(!e&&(nx>0||(!nx&&ny>0)));
}
static int overlap(const C3D_VTCF *p,const C3D_VTCF *q,const C3D_VTCF *r,int mode){
    float snap=mode==0?.5f:mode==1?0.f:mode==2?.9999f:2.5f;
    int ox=int(p->x*4+snap),oy=int(p->y*4+snap);
    int a=int(q->x*4+snap)-ox,b=int(q->y*4+snap)-oy;
    int c=int(r->x*4+snap)-ox,d=int(r->y*4+snap)-oy;
    int det=a*d-b*c;if(!det)return 0;
    int sign=det>0?1:-1,area=det*sign;
    int left=max(0,(ox+min(0,min(a,c)))/4),right=min(639,(ox+max(0,max(a,c)))/4);
    int top=max(0,(oy+min(0,min(b,d)))/4),bottom=min(479,(oy+max(0,max(b,d)))/4);

    for(int y=top;y<=bottom;y++)for(int x=left;x<=right;x++){
        int dx=4*x+2-ox,dy=4*y+2-oy;
        int e1=sign*(dx*d-dy*c),e2=sign*(a*dy-b*dx);
        if(!edgePass(e1,sign*d,-sign*c)||!edgePass(e2,-sign*b,sign*a)||
           !edgePass(area-e1-e2,sign*(b-d),sign*(c-a)))continue;
        if(seenWater[y][x]==waterStamp)return 1;
        seenWater[y][x]=waterStamp;
    }
    return 0;
}
static int needsWaterDepth(){
    for(int mode=0;mode<4;mode++){
        ++waterStamp;
        for(int i=0;i<count[5];i+=3)
            if(keep[5][i/3]&&overlap(fv(5,i),fv(5,i+1),fv(5,i+2),mode))return 1;
    }
    return 0;
}
// Cover a gap with its neighbours only if all its samples fit. For small
// triangles the compiler only tested visibility, so use the entire triangle.
static Bounds requiredBox(int m,int t){
    if(large[m][t])return padded(box[m][t]);
    Bounds b={640,480,-1,-1};
    for(int h=0;h<3;h++){
        FV &v=*fv(m,t*3+h);
        int x=int(v.x),y=int(v.y);
        b.l=min(b.l,x);b.r=max(b.r,x);b.t=min(b.t,y);b.b=max(b.b,y);
    }
    return padded(b);
}
static int fits(const Selection *s,const Bounds &b){
    if(!s||s->extra.length||s->w.material>=28)return 0;
    const Window &w=s->w;
    return w.left<=b.l&&w.top<=b.t&&w.right>=b.r&&w.bottom>=b.b;
}
// A draw may cross another only when a separating axis leaves at least
// four pixels of clearance. This also preserves order for blended surfaces.
static int separated(int m,int a,int b){
    for(int axis=-2;axis<6;axis++){
        float x=axis==-2?1.f:0.f,y=axis==-1?1.f:0.f;
        if(axis>=0){
            int base=axis<3?a:b;
            FV &p=*fv(m,base+axis%3),&q=*fv(m,base+(axis+1)%3);
            x=q.y-p.y;y=p.x-q.x;
        }
        float lo[2],hi[2];
        for(int side=0;side<2;side++){
            for(int h=0;h<3;h++){
                FV &p=*fv(m,(side?b:a)+h);
                float dot=x*p.x+y*p.y;
                if(!h)lo[side]=hi[side]=dot;
                else{lo[side]=min(lo[side],dot);hi[side]=max(hi[side],dot);}
            }
        }
        double pad=4*(fabs(x)+fabs(y));
        if(lo[0]>hi[1]+pad||lo[1]>hi[0]+pad)return 1;
    }
    return 0;
}
// An opaque swap is also safe when the nearer triangle goes first
// and the two full depth ranges have a strict separation. Do not use
// this for reversed batches or for blended materials.
static int closerFirst(int m,int nearIndex,int farIndex){
    if(m!=9&&m!=2&&m!=3&&m!=4&&m!=7)return 0;
    float high=0,low=65535;
    for(int j=0;j<3;j++){
        high=max(high,fv(m,nearIndex+j)->z);
        low=min(low,fv(m,farIndex+j)->z);
    }
    return high+32<low;
}
// The wall pass can move a clipped span across a triangle whose screen
// footprint misses the clip. Keep both parts of a split together. The
// detail pass must keep its original, unclipped list.
static int wallMiss(int j,const Window &w){
    for(int h=0;h<3;h++){
        FV &p=*fv(9,j+h),&q=*fv(9,j+(h+1)%3);
        double x=q.y-p.y,y=p.x-q.x;
        double gap=4*(fabs(x)+fabs(y));
        double lo=1.e30,hi=-1.e30;
        for(int k=0;k<3;k++){
            FV &v=*fv(9,j+k);
            double u=v.x*x+v.y*y;
            lo=min(lo,u);hi=max(hi,u);
        }
        double a=w.left*x,b=w.right*x,c=w.top*y,d=w.bottom*y;
        if(hi+gap<min(a,b)+min(c,d)||lo-gap>max(a,b)+max(c,d))return 1;
    }
    for(int axis=0;axis<2;axis++){
        int lo=axis?w.top:w.left,hi=axis?w.bottom:w.right;
        int above=1,below=1;
        for(h=0;h<3;h++){
            FV &v=*fv(9,j+h);
            float t=axis?v.y:v.x;
            if(t>=lo-4)below=0;
            if(t<=hi+4)above=0;
        }
        if(above||below)return 1;
    }
    return 0;
}
// Two halves of a face share the same projected edge. Opposite third
// vertices stay on opposite sides even with half-pixel setup error.
// Exact shared endpoints mean the raster edge belongs to just one half.
static int adjacentWall(int a,int b){
    for(int i=0;i<3;i++)for(int j=0;j<3;j++){
        const FV &p=*fv(9,a+i),&q=*fv(9,a+(i+1)%3);
        if(&p!=fv(9,b+(j+1)%3)||&q!=fv(9,b+j))continue;
        double dx=q.x-p.x,dy=q.y-p.y;
        int sign=0;
        for(int h=0;h<2;h++){
            const FV &v=*fv(9,h?b+(j+2)%3:a+(i+2)%3);
            double x=v.x-p.x,y=v.y-p.y;
            double e=dx*y-dy*x;
            if(fabs(e)<=fabs(dx)+fabs(dy)+fabs(x)+fabs(y)+2)return 0;
            if(h)return (e>0)!=sign;
            sign=e>0;
        }
    }
    return 0;
}
// Restrict the depth comparison to the part that can actually overlap.
// Expand every projected edge for setup rounding. On each row, depth
// difference is affine, so its minimum is at one of the two ends.
struct WallPlane {
    double x[3],y[3],z,dx,dy,guard,sign;
    int init(int j){
        for(int h=0;h<3;h++){x[h]=fv(9,j+h)->x;y[h]=fv(9,j+h)->y;}
        double a=x[1]-x[0],b=y[1]-y[0],c=x[2]-x[0],d=y[2]-y[0];
        double det=a*d-b*c;
        double extent=fabs(a)+fabs(b)+fabs(c)+fabs(d)+2;
        if(fabs(det)<2*extent)return 0;
        sign=det>0?1.:-1.;
        z=fv(9,j)->z;
        double u=fv(9,j+1)->z-z,v=fv(9,j+2)->z-z;
        dx=(u*d-v*b)/det;dy=(v*a-u*c)/det;
        guard=32.+2*(fabs(dx)+fabs(dy));
        return 1;
    }
    double depth(double u,double v)const{return z+dx*(u-x[0])+dy*(v-y[0]);}
    int intersect(double row,double &l,double &r)const{
        for(int h=0;h<3;h++){
            int k=(h+1)%3;
            double a=sign*(x[k]-x[h]),b=sign*(y[k]-y[h]);
            double q=a*(row-y[h])+2*(fabs(a)+fabs(b));
            if(b>0)r=min(r,x[h]+q/b);
            else if(b<0)l=max(l,x[h]+q/b);
            else if(q<0)return 0;
            if(l>r)return 0;
        }
        return 1;
    }
};
static int wallInFront(int first,int second,const Window &w){
    WallPlane a,b;
    if(!a.init(first)||!b.init(second))return 0;
    for(int part=0;part<2;part++){
        const Window &rect=(&w)[part*MAX_WINDOWS];
        if(!rect.length)break;
        for(int y=int(rect.top)-2;y<=rect.bottom+2;y++){
            double l=rect.left-2,r=rect.right+2,row=y+.5;
            if(!a.intersect(row,l,r)||!b.intersect(row,l,r))continue;
            double x=a.dx>b.dx?r:l;
            if(a.depth(x,row)+a.guard+b.guard>=b.depth(x,row))return 0;
        }
    }
    return 1;
}
static int crossWall(const Window &w,int j,int earlier){
    if(wallMiss(j,w)&&(!(&w)[MAX_WINDOWS].length||wallMiss(j,(&w)[MAX_WINDOWS])))return 1;
    for(int a=w.first;a<w.first+w.length;a+=3)
        if(!separated(9,a,j)&&!adjacentWall(a,j)&&
           !(earlier?closerFirst(9,a,j):closerFirst(9,j,a))&&
           !wallInFront(earlier?a:j,earlier?j:a,w))return 0;
    return 1;
}
// Offline only. Require a depth margin at every common sample, including
// triangle boundaries, across the four setup grids used by the fill audit.
struct Tri { C3D_VTCF v[3]; };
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
static int depthSafe(int a,int b,int &samples,int material=9,int other=0,int closer=0){
    if(!other)other=material;
    Tri t,s;for(int i=0;i<3;i++){t.v[i]=vertex(material,a+i);s.v[i]=vertex(other,b+i);}
    for(int h=0;h<4;h++){
        double bias=h==0?0.:h==1?.5:h==2?.9999:2.5;
        SetupTriangle p,q;p.init(t,bias);q.init(s,bias);
        int l=0,r=640,top=0,d=480;
        for(int u=0;u<2;u++){
            SetupTriangle &e=u?p:q;
            l=max(l,min(e.x[0],min(e.x[1],e.x[2]))/4);
            top=max(top,min(e.y[0],min(e.y[1],e.y[2]))/4);
            r=min(r,max(e.x[0],max(e.x[1],e.x[2]))/4+1);
            d=min(d,max(e.y[0],max(e.y[1],e.y[2]))/4+1);
        }
        for(int y=top;y<d;y++)for(int x=l;x<r;x++){
            double f,g;
            if(p.sample(4*x+2,4*y+2,f)&&q.sample(4*x+2,4*y+2,g)){
                if(!closer&&(material!=9||other!=9)?fabs(f-g)<=16:f+16>=g)return 0;
                if(h==1)samples++;
            }
        }
    }
    return 1;
}
// Build a dependency graph within each draw. Keep the original order
// when a depth tie is possible. Among ready triangles prefer nearer ones.
static int orderWallRange(int *idx,int n){
    if(n<2)return 0;
    int block[WALL_LIMIT]={0},sorted[WALL_LIMIT],rank[WALL_LIMIT];
    int benefit[WALL_LIMIT][WALL_LIMIT];
    float z[WALL_LIMIT];
    for(int i=0;i<n;i++){
        int a=idx[i]*3;
        z[i]=fv(9,a)->z+fv(9,a+1)->z+fv(9,a+2)->z;
        for(int j=0;j<i;j++){
            int b=idx[j]*3,samples=0;
            if(separated(9,a,b)||adjacentWall(a,b)||depthSafe(a,b,samples))
                benefit[i][j]=samples;
            else{block[i]++;benefit[i][j]=-1;}
        }
    }
    for(i=0;i<n;i++){
        int best=-1;
        for(int j=0;j<n;j++)if(!block[j]&&(best<0||z[j]<z[best]))best=j;
        sorted[i]=idx[best];rank[best]=i;block[best]=-1;
        for(j=best+1;j<n;j++)if(benefit[j][best]<0)block[j]--;
    }
    int potential=0;
    for(i=0;i<n;i++)for(int k=0;k<i;k++)
        if(rank[i]<rank[k])potential+=benefit[i][k];
    if(potential)memcpy(idx,sorted,n*sizeof(int));
    return potential;
}
static int orderWallBatches(int *idx,int n,const Window *ws){
    int start=0,prev=-1,potential=0;
    for(int j=0;j<=n;j++){
        int key=-1;
        if(j<n)for(int h=0;h<SKY_WINDOW;h++){
            const Window &c=ws[h];
            if(c.material==9&&idx[j]*3>=c.first&&idx[j]*3<c.first+c.length)key=h;
        }
        if(key!=prev||j==n){
            potential+=orderWallRange(idx+start,j-start);
            prev=key;start=j;
        }
    }
    return potential;
}
static int wallViews,wallSaved;
// Slot p means immediately after p unscissored triangles. Minimise breaks
// in the plain list, then viewport resets, then distance moved.
static void compileWalls(WallOrder &out,const Window *ws){
    const Window *clip[SKY_WINDOW];
    int nr=0;
    for(int i=0;i<SKY_WINDOW;i++)if(ws[i].material==9&&ws[i].length)clip[nr++]=ws+i;
    if(!nr||nr>8)return;
    int n=clip[0]->n/3;
    if(n>WALL_LIMIT)return;
    int plain[256],start[8],old[8],last=0,np=0,breaks=0;
    for(i=0;i<nr;i++){
        const Window &w=*clip[i],&s=(&w)[MAX_WINDOWS];
        while(last<w.first){plain[np++]=last;last+=3;}
        start[i]=np;
        int move=s.length?(s.n%3==1?s.n:0):s.first;
        old[i]=np+(move?(move-1-w.first)/3:0);
        last+=w.length;
    }
    while(last<3*n){plain[np++]=last;last+=3;}
    for(i=0;i<nr;i++)if(old[i]&&old[i]<np&&(!i||old[i]!=old[i-1]))breaks++;
    // Partial order on the clipped runs. Reversing an edge is permitted
    // only if every triangle of the later run can precede the earlier one.
    int before[8]={0};
    for(i=0;i<nr;i++)for(int j=0;j<i;j++){
        const Window &w=*clip[j];
        for(int t=w.first;t<w.first+w.length;t+=3)if(!crossWall(*clip[i],t,1)){
            before[i]|=1<<j;break;
        }
    }
    // Each state records the cheapest way to place a subset of runs
    // after exactly p plain triangles. A new plain batch costs a draw,
    // and an interior batch also costs a change back to the full viewport.
    int lo[8],hi[8];
    for(i=0;i<nr;i++){
        lo[i]=hi[i]=old[i];
        while(lo[i]>0&&crossWall(*clip[i],plain[lo[i]-1],1))--lo[i];
        while(hi[i]<np&&crossWall(*clip[i],plain[hi[i]],0))++hi[i];
    }
    const int draw=65536,state=4096,inf=10000000;
    static int cost[256][256];
    static BYTE lastRun[256][256],parent[256][256];
    int all=(1<<nr)-1;
    for(int mask=0;mask<=all;mask++)
        for(int p=0;p<=np;p++)cost[mask][p]=inf;
    for(mask=0;mask<all;mask++){
        int best=inf,prev=0;
        for(int p=0;p<=np;p++){
            int c=(mask?best:(!p?state:0))+(p&&p<np?draw:0);
            int from=prev;
            if(mask&&cost[mask][p]<=c){c=cost[mask][p];from=p;}
            if(cost[mask][p]<best){best=cost[mask][p];prev=p;}
            if(c>=inf)continue;
            for(i=0;i<nr;i++){
                if((mask&(1<<i))||(before[i]&~mask)||p<lo[i]||p>hi[i])continue;
                int next=mask|(1<<i);
                int value=c+abs(p-start[i]);
                if(value<cost[next][p]){
                    cost[next][p]=value;
                    lastRun[next][p]=BYTE(i);parent[next][p]=BYTE(from);
                }
            }
        }
    }
    cost[all][np]+=state;
    int slot=0;
    for(i=1;i<=np;i++)if(cost[all][i]<cost[all][slot])slot=i;
    int saved=breaks-cost[all][slot]/draw;
    int resets=int(!old[0])+int(old[nr-1]==np)+saved-cost[all][slot]%draw/state;
    int regroup=saved>=0&&resets>=0&&(saved||resets);
    if(!regroup){
        for(i=0;i<nr;i++){
            out.order|=unsigned(i)<<(3*i);
            out.slot[i]=BYTE(old[i]);
        }
        saved=0;
    }else{
    mask=all;
    for(i=nr-1;i>=0;i--){
        int run=lastRun[mask][slot];
        out.order|=unsigned(run)<<(3*i);
        out.slot[i]=BYTE(slot);
        slot=parent[mask][slot];mask^=1<<run;
    }
    }
    int ids[WALL_LIMIT],src=0,dst=0;
    for(i=0;i<nr;i++){
        const Window &c=*clip[(out.order>>(3*i))&7];
        while(src<out.slot[i])ids[dst++]=plain[src++]/3;
        for(int t=0;t<c.length;t+=3)ids[dst++]=(c.first+t)/3;
    }
    while(src<np)ids[dst++]=plain[src++]/3;
    if(dst!=n)exit(31);
    int potential=orderWallBatches(ids,n,ws);
    // Avoid hashing and gathering a whole extra wall list for tiny overlaps.
    if(!regroup&&potential<512){memset(&out,0,sizeof(out));return;}
    for(i=0;i<n;i++)out.triangle[i]=BYTE(ids[i]);
    out.signature=positionKey(9,0,n*3);
    wallViews++;wallSaved+=saved;
}
static int joined,rotations;
static int moveSpan(Selection &s,int m,int destination){
    Window &w=s.w;
    int first=min(destination,int(w.first)),end=max(destination,int(w.first))+w.length;
    if(destination==w.first||end-first>192||w.length>96)return 0;
    int lo=first==w.first?w.first+w.length:first;
    int hi=first==w.first?end:w.first;
    for(int a=w.first;a<w.first+w.length;a+=3)
        for(int b=lo;b<hi;b+=3)if(!separated(m,a,b)&&
            !(destination<w.first?closerFirst(m,a,b):closerFirst(m,b,a)))return 0;
    // For a split use the redundant second count as a move marker.
    // Counts are multiples of three, destinations plus one never are.
    if(s.extra.length)s.extra.n=WORD(destination+1);
    else s.extra.first=WORD(destination+1);
    s.extra.signature=positionKey(m,lo,hi-lo);
    rotations++;return 1;
}
static void joinGap(Selection *left,Selection *right,int m,int n,const int *src){
    int lo=left?left->w.first+left->w.length:0,hi=right?right->w.first:3*n;
    if(lo>=hi||hi-lo>48)return;
    int a=lo,b=hi;
    while(a<hi&&fits(left,requiredBox(m,src[a/3])))a+=3;
    while(b>a&&fits(right,requiredBox(m,src[b/3-1])))b-=3;
    if(a!=b)return;
    if(a>lo)left->w.length+=WORD(a-lo);
    if(b<hi){right->w.first=WORD(b);right->w.length+=WORD(hi-b);}
    joined++;
}
static void buildWindows(Early &e,int k,Window *windows,WallOrder &walls){
    int used=0;
    static int src[4096];
    static void *original[12288];
    static Selection pick[4097],ranked[SKY_WINDOW];
    static double cost[4097];
    e.waterWrites=BYTE(needsWaterDepth());guardedViews+=e.waterWrites;
    memset(nearest,0x7f,sizeof(nearest));
    for(int h=0;h<11;h++){
        int material=opaqueOrder[h];
        for(int a=0;a<count[material];a+=3)cells(material,a,1);
    }

    if(e.waterWrites)for(int w=0;w<count[5];w+=3)cells(5,w,1);
    for(int m=0;m<28;m++){
        if(!count[m])continue;
        int n=0;
        for(int j=0;j<count[m]/3;j++)if(keep[m][j])src[n++]=j;
        // Weighted interval scheduling. Charge each scissor pair an
        // area penalty so the compiler won't fragment small batches.
        const double charge=highFill(m)?3600.:3500.;
        int start=0;double safe=0;
        for(int i=0;i<n;i++){
            cost[i+1]=cost[i];pick[i+1].w.length=pick[i+1].extra.length=0;
            if(m==6||(m==5&&!e.waterWrites)){
                if(!cells(m,src[i]*3,0)){start=i+1;safe=0;}
                else{
                    safe+=sizePx[m][src[i]];
                    double gain=.55*safe-1750;
                    if(gain+cost[start]>cost[i+1]){
                        Bounds full={0,0,640,480};
                        saveWindow(pick[i+1].w,full,m==5?31:30,3*start,3*(i+1),3*n);
                        pick[i+1].score=gain;cost[i+1]=cost[start]+gain;
                    }
                }
            }
            if(largeMask[m][src[i]]){
                Selection two={0};two.w.first=WORD(i*3);two.w.n=WORD(n*3);
                double delta=cost[i+1]-cost[i];
                partition(m,src[i],two,delta);
                if(two.extra.length){
                    two.score=delta;pick[i+1]=two;cost[i+1]=cost[i]+delta;
                }
            }
            if(!large[m][src[i]])continue;
            Bounds bounds=box[m][src[i]];
            double total=0;
            for(int j=i;j>=0&&j>i-16;j--){
                int idx=src[j];
                Bounds v=box[m][idx];
                if(!large[m][idx]){
                    v=requiredBox(m,idx);
                    v.l+=4;v.t+=4;v.r-=5;v.b-=5;
                }
                bounds.l=min(bounds.l,v.l);bounds.t=min(bounds.t,v.t);
                bounds.r=max(bounds.r,v.r);bounds.b=max(bounds.b,v.b);
                total+=sizePx[m][idx];
                if(bounds.l<=0&&bounds.t<=0&&bounds.r>=639&&bounds.b>=479)break;
                if(total<charge||!large[m][idx])continue;
                Bounds pad=padded(bounds);
                double delta=total-charge;
                for(int t=j;t<=i;t++)delta-=clippedArea(m,3*src[t],pad);
                if(cost[j]+delta>cost[i+1]){
                    pick[i+1].extra.length=0;pick[i+1].score=delta;cost[i+1]=cost[j]+delta;
                    saveWindow(pick[i+1].w,pad,m,j*3,(i+1)*3,n*3);
                }
            }
        }
        for(int pos=n;pos>0;){
            Selection candidate=pick[pos];
            Window &w=candidate.w;
            if(!w.length){pos--;continue;}
            pos=w.first/3;
            if(!candidate.extra.length)memset(&candidate.extra,0,sizeof(Window));
            // The wall ordering search has eight slots. Keep the highest
            // scoring eight wall regions and leave the rest for other passes.
            if(m==9){
                int wallsUsed=0,weak=-1;
                for(int h=0;h<used;h++)if(ranked[h].w.material==9){wallsUsed++;weak=h;}
                if(wallsUsed==8){
                    if(ranked[weak].score>=candidate.score)continue;
                    --used;
                    for(h=weak;h<used;h++)ranked[h]=ranked[h+1];
                }
            }
            int slot=used;
            while(slot&&ranked[slot-1].score<candidate.score){
                if(slot<SKY_WINDOW)ranked[slot]=ranked[slot-1];
                slot--;
            }
            if(slot<SKY_WINDOW){
                ranked[slot]=candidate;
                if(used<SKY_WINDOW)used++;
            }
        }
    }
    // Group each material once at compile time. Keep the paired second
    // rectangle at the same relative index as its primary rectangle.
    for(int mat=0;mat<28;mat++){
        int run[SKY_WINDOW],nr=0;
        for(int i=0;i<used;i++)if(matchesWindow(ranked[i].w,mat)){
            int a=nr++;
            while(a&&ranked[run[a-1]].w.first>ranked[i].w.first){run[a]=run[a-1];a--;}
            run[a]=i;
        }
        if(!nr)continue;
        int n=0;
        for(int t=0;t<count[mat]/3;t++)if(keep[mat][t])src[n++]=t;
        for(i=0;i<=nr;i++)joinGap(i?ranked+run[i-1]:NULL,i<nr?ranked+run[i]:NULL,mat,n,src);
        memcpy(original,refs[mat],count[mat]*sizeof(void*));
        for(i=0;i<n;i++)memcpy(refs[mat]+i*3,original+3*src[i],3*sizeof(void*));
        int floor=0;
        for(i=0;i<nr;i++){
            Selection &item=ranked[run[i]];
            Window &c=item.w;
            c.signature=positionKey(mat,c.first,c.length);
            if(item.extra.length)item.extra.signature=c.signature;
            int end=c.first+c.length;
            int bound=i+1<nr?ranked[run[i+1]].w.first:3*n;
            // Only cross a complete gap. Never reuse a crossed interval.
            if(c.first>floor&&bound>end){
                int right=bound-c.length;
                int leftFirst=c.first-floor<=bound-end;
                if(moveSpan(item,mat,leftFirst?floor:right)||moveSpan(item,mat,leftFirst?right:floor)){
                    if((item.extra.length?item.extra.n:item.extra.first)-1==right)end=bound;
                }
            }
            floor=end;
        }
        memcpy(refs[mat],original,count[mat]*sizeof(void*));
    }
    for(int j=0;j<used;j++){
        const Window &w=ranked[j].w;
        int at=j;
        while(at&&windows[at-1].first>w.first){windows[at]=windows[at-1];windows[at+MAX_WINDOWS]=windows[at-1+MAX_WINDOWS];at--;}
        windows[at]=w;uses[w.material]++;
        windows[at+MAX_WINDOWS]=ranked[j].extra;
        if(ranked[j].extra.length){
            splits[w.material]++;benefit[w.material]+=highFill(w.material)?3500:3700;
        }
        benefit[w.material]+=w.material>=30?(ranked[j].score+1750)/.55:ranked[j].score+(highFill(w.material)?3600:3500);
    }
    memcpy(original,refs[9],count[9]*sizeof(void*));
    int dst=0;
    for(int ix=0;ix<count[9]/3;ix++)if(keep[9][ix]){
        memcpy(refs[9]+dst,original+3*ix,3*sizeof(void*));dst+=3;
    }
    compileWalls(walls,windows);
    memcpy(refs[9],original,count[9]*sizeof(void*));
    Bounds bounds={640,480,-1,-1},sunBox=bounds;
    V sun(.39f,.3f,.88f);float den=F.x*sun.x+F.y*sun.y+F.z*sun.z;
    int l=0,t=0,r=0,d=0;
    if(den>.4f&&e.sun!=3){
        float sx=320+382*(R.x*sun.x+R.y*sun.y+R.z*sun.z)/den;
        float sy=240-382*(U.x*sun.x+U.y*sun.y+U.z*sun.z)/den;
        l=max(0,int(sx-186));t=max(0,int(sy-186));r=min(640,int(sx+187));d=min(480,int(sy+187));
    }
    for(int y=0;y<480;y++)for(int x=0;x<640;x++)if(openSky[y][x]){
        if(x>=l&&x<r&&y>=t&&y<d){
            sunBox.l=min(sunBox.l,x);sunBox.r=max(sunBox.r,x);
            sunBox.t=min(sunBox.t,y);sunBox.b=y;
        }
    }
    if(sunBox.r>=0){
        sunBox=padded(sunBox);
        int pixels=outside(sunBox,l,t,r,d);
        if(pixels>10000&&e.sun==0){
            saveWindow(windows[SUN_WINDOW],sunBox,29,0,6,6);
            benefit[29]+=pixels;uses[29]++;
        }
    }
    // Search contiguous sky strips. Avoid changing the original endpoints.
    Bounds visible[150],span[150];int prefix[151]={0},usedStrips=0;
    const unsigned *rows=route.sky[extended][k];
    for(int top=0;top<15;){
        int end=top+1;
        unsigned row=rows[top]&0xfffff,skip=rows[top]>>20,mask=e.sky[top];
        while(end<15&&(rows[end]&0xfffff)==row)end++;
        for(int x=0;x<20;){
            if(row&(1u<<x)){x++;continue;}
            int right=x+1;
            while(right<20&&!(row&(1u<<right)))right++;
            if(!(skip&1)&&(mask&3)!=3){
                Bounds &v=visible[usedStrips],&s=span[usedStrips];
                s.l=x*32;s.t=top*32;s.r=right*32;s.b=end*32;
                v.l=640;v.t=480;v.r=v.b=-1;
                for(int yy=s.t;yy<s.b;yy++)for(int xx=s.l;xx<s.r;xx++)if(openSky[yy][xx]){
                    v.l=min(v.l,xx);v.r=max(v.r,xx);v.t=min(v.t,yy);v.b=yy;
                }
                if(v.r<0||mask&3)v=s;
                prefix[usedStrips+1]=prefix[usedStrips]+((mask&3)?3:6);
                usedStrips++;
            }
            skip>>=1;mask>>=2;x=right;
        }
        top=end;
    }
    int best=10000;
    for(int i=0;i<usedStrips;i++){
        Bounds b=visible[i];
        for(int j=i;j<usedStrips;j++){
            Bounds &v=visible[j];
            b.l=min(b.l,v.l);b.t=min(b.t,v.t);b.r=max(b.r,v.r);b.b=max(b.b,v.b);
            Bounds pad=padded(b);int pixels=0;
            for(int a=i;a<=j;a++){
                Bounds &s=span[a];
                pixels+=outside(pad,s.l,s.t,s.r,s.b);
            }
            if(pixels>best){
                best=pixels;
                saveWindow(windows[SKY_WINDOW],pad,28,prefix[i],prefix[j+1],prefix[usedStrips]);
            }
        }
    }
    if(best>10000){benefit[28]+=best;uses[28]++;}
}
static void reportWindows(){
    printf("wall schedules %d breaks removed %d\n",wallViews,wallSaved);
    printf("joined gaps %d moves %d\n",joined,rotations);
    printf("guarded water views %d\n",guardedViews);
    for(int m=0;m<28;m++)if(splits[m])printf("split material %d count %d\n",m,splits[m]);
    for(int i=0;i<32;i++)if(uses[i])printf("window %d count %d projected saving %.1f/view\n",i,uses[i],benefit[i]/1420.);
}
