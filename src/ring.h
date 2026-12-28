// Consecutive ring segments reuse the outer, inner and extruded endpoints.
// Verify the rounded inputs because adjacent VC6 expressions can differ.
struct Endpoint {
    V world,view;
    float x,y,z,w;
    int valid,clipped;
    int shaded;
    float red,green,blue,alpha;
};
static Endpoint rim[2][3];
static int sharing,bank;
static inline void endpoint(Endpoint &e,const V &p){
    if(e.valid&&!memcmp(&e.world,&p,sizeof(V)))return;
    e.world=p;e.valid=1;e.shaded=0;
    camera87(p,e.view);e.clipped=pointClip(e.view);
    if(e.clipped)return;
    C3D_VTCF tmp;
    insideProjection(tmp,e.view,1.f/e.view.z);
    e.x=tmp.x;e.y=tmp.y;e.z=tmp.z;e.w=tmp.w;
}
// Project only new endpoints. Lighting and fog still pass through face()
// to preserve its x87 rounding for the two different ring materials.
static Endpoint *corners[4];
static void sharedRing(int m,const V &a,const V &b,const V &c,const V &d,Point *q){
    if(m==24)bank^=1;
    Endpoint *left=rim[bank^1],*right=rim[bank];
    int edge=m==24?1:2;
    endpoint(left[0],a);endpoint(right[0],b);
    endpoint(right[edge],c);endpoint(left[edge],d);
    corners[0]=left;corners[1]=right;
    corners[2]=right+edge;corners[3]=left+edge;
    for(int i=0;i<4;i++)q[i].p=corners[i]->view;
}

// The interior path runs only for static surfaces already classified
// inside. Write directly to the current-view cache on a miss.
static void __fastcall interiorTransform(int id,Cached &s){
    const LightPoint &v=route.point[id];
    camera87(v.world,s.p);
    s.shade=sharedLight(id);
    s.clip=0;
    C3D_VTCF out;
    insideProjection(out,s.p,1.f/s.p.z);
    s.sx=out.x;s.sy=out.y;s.sz=out.z;s.hw=out.w;
    s.alpha=255.f*(1.f-.74f*clamp((s.p.z-12.f)*(1.f/55.f)));
    s.frame=stamp;
}
static inline void interiorVertex(int id,C3D_VTCF &v,const Tint &t,float u,float w,int lit,int corner){
    Cached &s=transformed[id];
    if(s.frame!=stamp)interiorTransform(id,s);
    v.x=s.sx;v.y=s.sy;v.z=s.sz;v.w=s.hw;v.a=s.alpha;
    v.s=u*s.hw;v.t=w*s.hw;
    if(lit){
        LitColor &color=litColors[t.color[corner]];
        if(color.frame!=stamp){
            float sh=s.shade;
            color.r=t.r*sh;color.g=t.g*(sh*.96f);color.b=t.b*(.62f+sh*.38f);
            color.frame=stamp;
        }
        v.r=color.r;v.g=color.g;v.b=color.b;
    }else{v.r=t.r;v.g=t.g;v.b=t.b;}
}
static void __fastcall interiorQuad(int id){
    const Surface &f=route.face[id];
    const Tint &t=tints[id];
    int m=f.material;
    if(count[m]+6>12288){overflow=1;return;}
    C3D_VTCF *v=list[m]+count[m];
    interiorVertex(f.index[0],v[0],t,f.du,f.dv,m!=7,0);
    interiorVertex(f.index[1],v[1],t,t.u,f.dv,m!=7,1);
    interiorVertex(f.index[2],v[2],t,t.u,t.v,m!=7,2);
    interiorVertex(f.index[3],v[3],t,f.du,t.v,m!=7,3);
    if(!emitFullQuad(m,v))expandQuad(m,v);
    fastFaces++;
}

static int frontRing(unsigned col){
    if(corners[0]->clipped||corners[1]->clipped||corners[2]->clipped||corners[3]->clipped)return 0;
    if(count[24]+6>12288){overflow=1;return 1;}
    C3D_VTCF *out=list[24]+count[24];
    float tint=float(col&255);
    for(int i=0;i<4;i++){
        const Endpoint &e=*corners[i];
        C3D_VTCF &v=out[i];
        v.x=e.x;v.y=e.y;v.z=e.z;v.w=e.w;
        v.s=(i==1||i==2)?e.w:0;
        v.t=i>=2?e.w:0;
        v.r=v.g=v.b=tint;
        v.a=.74f*clamp((e.view.z-12.f)*(1.f/55.f));
    }
    for(i=0;i<4;i++)out[i].a=255.f*(1.f-out[i].a);
    expandQuad(24,out);
    return 1;
}

// Unclipped side of the gold ring. The front already transformed its two
// outer endpoints. Adjacent sides share rounded fog and colour too.
// Empty inline assembly keeps VC6 from folding the float argument
// into the caller's extended-precision expression.
static float finishFog(float f){
    __asm { }
    return 255.f*(1.f-f);
}
static float ringShade(float z){
    __asm { }
    float sunlit=clamp((z-7.f)*.18f);
    return .42f+.43f*sunlit+.13f*C(z*1.35f+clockT*7.f);
}
static inline void tintSide(Endpoint &e,float sh){
    e.red=255.f*sh;e.green=189.f*(sh*.96f);e.blue=108.f*(.62f+sh*.38f);
}
static int sideRing(){
    if(corners[0]->clipped||corners[1]->clipped||corners[2]->clipped||corners[3]->clipped)return 0;
    if(count[1]+6>12288){overflow=1;return 1;}
    C3D_VTCF *out=list[1]+count[1];
    for(int i=0;i<4;i++){
        Endpoint &e=*corners[i];
        C3D_VTCF &v=out[i];
        v.x=e.x;v.y=e.y;v.z=e.z;v.w=e.w;
        v.s=(i==1||i==2)?e.w:0;
        v.t=i>=2?e.w:0;
        if(!e.shaded){
            const V &p=e.view;
            float z=eye.z+F.z*p.z+R.z*p.x+U.z*p.y;
            tintSide(e,ringShade(z));
            e.alpha=.74f*clamp((p.z-12.f)*(1.f/55.f));
            e.shaded=1;
            e.alpha=finishFog(e.alpha);
        }
        v.r=e.red;v.g=e.green;v.b=e.blue;v.a=e.alpha;
    }
    expandQuad(1,out);
    return 1;
}
