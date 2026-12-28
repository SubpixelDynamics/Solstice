// Live, screen-space experiments for the accelerated triangle-list path.
// Storage is bounded system RAM. All pointers expire at the next prepare.
typedef C3D_VTCF FV;
static const int opaqueOrder[]={1,2,3,4,7,8,9,10,11,24,27};
static void *fillRefs[12288];
static FV *fv(int m,int i){return (FV*)refs[m][i];}
static float cross2(const FV &a,const FV &b,const FV &p){
    return (b.x-a.x)*(p.y-a.y)-(b.y-a.y)*(p.x-a.x);
}
// Geometric area before depth or texture rejection. Populated only in
// the untimed comparison, excluding the separate sky, detail and UI calls.
static int auditPass=-1;
static double areaSum[2];
static int fullRejects,splitWalls,childRejects;
static int drawList(void **r,int n){
    if(auditPass>=0)for(int h=0;h<n;h+=3){
        areaSum[auditPass]+=.5*fabs(cross2(*(FV*)r[h],*(FV*)r[h+1],*(FV*)r[h+2]));
    }
    for(int j=0;j<n;j+=batchSize){
        if(recording)recording->calls++;
        int size=min(n-j,batchSize);
        double start=currentMaterial?nowMS():0.;
        C3D_EC ec=api.RenderPrimList(r+j,size);
        if(currentMaterial)measureDraw(r+j,size,nowMS()-start);
        if(ec)return error("direct RenderPrimList",ec);
    }
    tris+=n/3;
    return 1;
}
// Stable counting sort. Greater reciprocal depth is nearer. Original
// per-material bias follows the material even when the order changes.
static int fillOpaque(){
    static int offsets[11][17];
    static void *ordered[11][12288];
    int bands=fill==F_LOCAL?16:fill==F_LARGE?2:4;
    int i,j,m,b;
    if(fill==F_PREPASS){
        // CIF has no colour write mask. Preserve destination through blending.
        if(!val(C3D_ERS_TMAP_EN,0)||!val(C3D_ERS_FOG_EN,0)||
           !val(C3D_ERS_ALPHA_SRC,0)||!val(C3D_ERS_ALPHA_DST,1))return 0;
        for(i=0;i<11;i++){
            m=opaqueOrder[i];if(!drawList(refs[m],count[m]))return 0;
        }
        return val(C3D_ERS_ALPHA_SRC,1)&&val(C3D_ERS_ALPHA_DST,0)&&
               val(C3D_ERS_TMAP_EN,1)&&val(C3D_ERS_FOG_EN,choice[FOG])&&
               val(C3D_ERS_Z_MODE,C3D_EZMODE_TESTON)&&val(C3D_ERS_Z_CMP_FNC,C3D_EZCMP_EQUAL);
    }
    for(i=0;i<11;i++){
        m=opaqueOrder[i];
        int bin[4096],next[16]={0};
        for(j=0;j<count[m];j+=3){
            const FV &a=*fv(m,j),&v=*fv(m,j+1),&c=*fv(m,j+2);
            if(fill==F_LARGE)b=fabs(cross2(a,v,c))>=8192?0:1;
            else{
                float w=a.w+v.w+c.w;
                b=fill==F_LOCAL?15-min(15,int(w*48)):(w>.24f?0:w>.12f?1:w>.06f?2:3);
            }
            bin[j/3]=b;next[b]+=3;
        }
        int pos=0;
        for(b=0;b<bands;b++){
            int n=next[b];offsets[i][b]=next[b]=pos;pos+=n;
        }
        offsets[i][bands]=pos;
        for(j=0;j<count[m];j+=3){
            int &k=next[bin[j/3]];
            memcpy(ordered[i]+k,refs[m]+j,3*sizeof(void*));k+=3;
        }
    }
    int passes=fill==F_LOCAL?1:bands;
    for(b=0;b<passes;b++)for(i=0;i<11;i++){
        m=opaqueOrder[i];
        int first=offsets[i][b],n=offsets[i][passes==1?bands:b+1]-first;
        if(!n)continue;
        if(!val(C3D_ERS_LOD_BIAS_LEVEL,m>=7?choice[BIAS]/2:choice[BIAS])||
           !state(C3D_ERS_TMAP_SELECT,&pool[bankIndex(m==11?28:m==27?23:m)].handle)||
           !drawList(ordered[i]+first,n))return 0;
    }
    return 1;
}

struct Cover {FV *v[3];float z,sign,margin[3];};
static Cover covers[32];
static int coverCount;
static void buildCovers(int walls){
    coverCount=0;
    for(int i=0;i<(walls?6:11)&&coverCount<32;i++){
        int m=opaqueOrder[i];
        for(int j=0;j<count[m]&&coverCount<32;j+=3){
            Cover &c=covers[coverCount];
            float area=cross2(*fv(m,j),*fv(m,j+1),*fv(m,j+2));
            if(fabs(area)<6000)continue;
            c.sign=area>0?1.f:-1.f;c.z=0;
            for(int k=0;k<3;k++){
                FV *a=c.v[k]=fv(m,j+k),*b=fv(m,j+(k+1)%3);
                c.z=max(a->z,c.z);
                c.margin[k]=float(2*(fabs(a->x-b->x)+fabs(a->y-b->y)));
            }
            coverCount++;
        }
    }
}
static int coveredByOpaque(const FV &a,const FV &b,const FV &c){
    float z=min(a.z,min(b.z,c.z));
    for(int i=0;i<coverCount;i++){
        const Cover &r=covers[i];
        if(z<r.z+32)continue;
        for(int k=0;k<3;k++){
            FV &u=*r.v[k],&v=*r.v[(k+1)%3];
            if(r.sign*cross2(u,v,a)<=r.margin[k]||r.sign*cross2(u,v,b)<=r.margin[k]||
               r.sign*cross2(u,v,c)<=r.margin[k])break;
        }
        if(k==3)return 1;
    }
    return 0;
}
static FV halfEdge(const FV &a,const FV &b){
    FV c;
#define MID(field) c.field=(a.field+b.field)*.5f
    MID(x);MID(y);MID(z);MID(w);MID(s);MID(t);MID(r);MID(g);MID(b);MID(a);
#undef MID
    return c;
}
static int drawCovered(int m,int n){
    static FV mid[12288];
    int used=0,allocated=0;
    buildCovers(m==9);
    for(int j=0;j<n;j+=3){
        FV *a=fv(m,j),*b=fv(m,j+1),*c=fv(m,j+2);
        if(coveredByOpaque(*a,*b,*c)){if(auditPass==1)fullRejects++;continue;}
        // Only split when a whole child can be removed. Reserve space for
        // all remaining input so a saturated list falls back to intact faces.
        if(m==9&&used+n-j+9<=12288&&fabs(cross2(*a,*b,*c))>4096){
            FV *x=mid+allocated,*y=x+1,*z=x+2;
            *x=halfEdge(*a,*b);*y=halfEdge(*b,*c);*z=halfEdge(*c,*a);
            FV *parts[]={a,x,z,x,b,y,z,y,c,x,y,z};
            int skip=0;
            for(int h=0;h<12;h+=3)if(coveredByOpaque(*parts[h],*parts[h+1],*parts[h+2]))skip|=1<<h;
            if(skip){
                allocated+=3;
                if(auditPass==1){
                    splitWalls++;
                    for(h=0;h<12;h+=3)if(skip&(1<<h))childRejects++;
                }
                for(h=0;h<12;h+=3)if(!(skip&(1<<h))){
                    memcpy(fillRefs+used,parts+h,3*sizeof(void*));used+=3;
                }
                continue;
            }
        }
        fillRefs[used++]=a;fillRefs[used++]=b;fillRefs[used++]=c;
    }
    return drawList(fillRefs,used);
}
