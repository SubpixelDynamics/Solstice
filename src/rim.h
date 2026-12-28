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
    if(e.valid&&((pathFlags&PULSE)?!memcmp(&e.world,&p,sizeof(V)):
        e.world.x==p.x&&e.world.y==p.y&&e.world.z==p.z))return;
    e.world=p;e.valid=1;e.shaded=0;
    camera87(p,e.view);e.clipped=pointClip(e.view);
    if(e.clipped)return;
    Point q;q.p=e.view;q.u=q.v=0;
    C3D_VTCF tmp;
    if(pathFlags&PULSE)insideProjection(tmp,e.view,1.f/e.view.z);else project(tmp,e.view,1.f/e.view.z,q);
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
static void __fastcall pulseTransform(int id,Cached &s){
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
static inline void pulseVertex(int id,C3D_VTCF &v,const Tint &t,float u,float w,int lit){
    Cached &s=transformed[id];
    if(s.frame!=stamp)pulseTransform(id,s);
    v.x=s.sx;v.y=s.sy;v.z=s.sz;v.w=s.hw;v.a=s.alpha;
    v.s=u*s.hw;v.t=w*s.hw;
    if(lit){
        float sh=s.shade;
        v.r=t.r*sh;v.g=t.g*(sh*.96f);v.b=t.b*(.62f+sh*.38f);
    }else{v.r=t.r;v.g=t.g;v.b=t.b;}
}
static void __fastcall pulseQuad(int id){
    const Surface &f=route.face[id];
    const Tint &t=tints[id];
    int m=f.material;
    if(count[m]+6>12288){overflow=1;return;}
    C3D_VTCF *v=list[m]+count[m];
    pulseVertex(f.index[0],v[0],t,f.du,f.dv,m!=7);
    pulseVertex(f.index[1],v[1],t,t.u,f.dv,m!=7);
    pulseVertex(f.index[2],v[2],t,t.u,t.v,m!=7);
    pulseVertex(f.index[3],v[3],t,f.du,t.v,m!=7);
    if(!emitFullQuad(m,v))expandQuad(m,v);
    fastFaces++;
}

// Fused transformation lookup, projection copy and shading for the
// common, fully interior static surfaces. Boundary faces keep the clipper.
static void denseQuad(const Surface &f){
    int m=f.material;
    if(renderer==4){
        const V &a=route.point[f.index[0]].world;
        if(m==2)m=a.x<0?15:16;
        else if(m==3&&a.y<.12f&&f.us==2)m=a.x<0?17:18;
    }
    if(count[m]+6>12288){overflow=1;return;}
    const Tint &t=tints[&f-route.face];
    C3D_VTCF *out=list[m]+count[m];
    for(int i=0;i<4;i++){
        const Cached &s=*cachedIndex<1>(f.index[i]);
        C3D_VTCF &v=out[i];
        v.x=s.sx;v.y=s.sy;v.z=s.sz;v.w=s.hw;v.a=s.alpha;
        v.s=(i==1||i==2?t.u:f.du)*s.hw;
        v.t=(i>=2?t.v:f.dv)*s.hw;
        v.r=t.r;v.g=t.g;v.b=t.b;
        if(m!=7){
            float sh=s.shade;
            v.r*=sh;v.g*=sh*.96f;v.b*=.62f+sh*.38f;
        }
    }
    expandQuad(m,out);fastFaces++;
}

// The front of each ring has a single grayscale tint, unit UVs and no
// lighting. Fully visible faces need only their fog and endpoint values.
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
