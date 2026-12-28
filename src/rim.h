// Consecutive ring segments reuse the outer, inner and extruded endpoints.
// Verify the rounded inputs because adjacent VC6 expressions can differ.
struct Endpoint {
    V world,view;
    float x,y,z,w;
    int valid,clipped;
};
static Endpoint rim[2][3];
static int sharing,bank;
static inline void endpoint(Endpoint &e,const V &p){
    if(e.valid&&e.world.x==p.x&&e.world.y==p.y&&e.world.z==p.z)return;
    e.world=p;e.valid=1;
    camera87(p,e.view);e.clipped=pointClip(e.view);
    if(e.clipped)return;
    Point q;q.p=e.view;q.u=q.v=0;
    C3D_VTCF tmp;
    project(tmp,e.view,1.f/e.view.z,q);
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
