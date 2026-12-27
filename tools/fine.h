// Offline 640x480 only. Rasterize static opaque faces at pixel centers.
// Bias depth away by one pixel of slope. A candidate is dropped only if
// its padded bounding box is entirely behind this depth field.
static float fineZ[480][640];
static int fineStart[8192],fineEnd[8192],fineCount,extraFaces,extraMotes,emptyMotes;
// Intersect inward-shifted edge half-planes for a complete convex fan.
// A single opaque face must cover all four corners plus a subpixel guard.
static void deposit(const C3D_VTCF *v,int n){
    const float scale=640.f/1024;
    float x[16],y[16],z[16],top=480,bottom=0;
    int i,points=n/3+2;
    if(n<3||points>16)return;
    for(i=0;i<points;i++){
        int index=i<3?i:3*i-4;
        if(i>=3&&(memcmp(v,v+index-2,sizeof(*v))||
           memcmp(v+index-3,v+index-1,sizeof(*v))))return;
        x[i]=v[index].x*scale;y[i]=v[index].y*scale;z[i]=v[index].z;
        top=min(top,y[i]);bottom=max(bottom,y[i]);
    }
    float dx=0,dy=0,best=0;
    for(i=2;i<points;i++){
        float a=x[i-1]-x[0],b=y[i-1]-y[0],c=x[i]-x[0],d=y[i]-y[0];
        float det=a*d-b*c;
        if(fabs(det)<=fabs(best))continue;
        float e=z[i-1]-z[0],f=z[i]-z[0];
        dx=(e*d-b*f)/det;dy=(a*f-e*c)/det;best=det;
    }
    if(fabs(best)<1.f)return;
    float sign=best>0?1.f:-1.f,bias=0;
    float A[16],B[16],D[16];
    for(i=0;i<points;i++){
        bias=max(bias,z[i]-z[0]-dx*(x[i]-x[0])-dy*(y[i]-y[0]));
        int h=(i+1)%points;
        A[i]=sign*(y[i]-y[h]);B[i]=sign*(x[h]-x[i]);
        for(int q=0;q<points;q++)
            if(A[i]*(x[q]-x[i])+B[i]*(y[q]-y[i])<-.02f)return;
        D[i]=A[i]*x[i]+B[i]*y[i]+.6f*float(fabs(A[i])+fabs(B[i]));
    }
    float z0=z[0]+bias+float(fabs(dx)+fabs(dy))+12.f;
    for(int j=max(0,int(top));j<min(480,int(bottom+1));j++){
        float sy=j+.5f,l=0,r=640;
        for(i=0;i<points;i++){
            float d=D[i]-sy*B[i];
            if(A[i]>0){float left=d/A[i];l=max(l,left);}
            else if(A[i]<0){float right=d/A[i];r=min(r,right);}
            else if(d>0){r=0;break;}
        }
        if(l>=r)continue;
        int end=int(r+.5f);
        for(int t=int(l+.5f);t<end;t++){
            float depth=z0+(sy-y[0])*dy+(t+.5f-x[0])*dx;
            if(depth<fineZ[j][t])fineZ[j][t]=depth;
        }
    }
}
static int behind(const C3D_VTCF *p,int n){
    float l=1024,r=0,t=768,b=0,z=65536;
    for(int i=0;i<n;i++){
        l=min(l,p[i].x);r=max(r,p[i].x);t=min(t,p[i].y);b=max(b,p[i].y);z=min(z,p[i].z);
    }
    int left=max(0,int(l*.625f)-1),right=min(639,int(r*.625f)+1);
    int top=max(0,int(t*.625f)-1),bottom=min(479,int(b*.625f)+1);
    for(int y=top;y<=bottom;y++)for(int x=left;x<=right;x++)if(fineZ[y][x]>=z)return 0;
    return 1;
}
static void bakeMote(int i,V p,float size){
    count[6]=0;sprite(p,size,size*1.6f,0xffcd6a);
    if(!count[6]||behind(list[6],count[6])){
        route.moteSkip[extended][frameIndex][i>>3]|=BYTE(1<<(i&7));
        if(count[6])extraMotes++;else emptyMotes++;
    }
}
static void finePass(int k){
    int first=route.start[extended][k];
    memset(fineZ,0x7f,sizeof(fineZ));
    int j;
    for(j=0;j<fineCount;j++){
        int m=route.face[route.step[first+j]&8191].material;
        if(fineStart[j]<fineEnd[j])deposit(list[m]+fineStart[j],fineEnd[j]-fineStart[j]);
    }
    for(j=0;j<fineCount;j++){
        if(fineEnd[j]==fineStart[j])continue;
        WORD &code=route.step[first+j];
        int m=route.face[code&8191].material;
        if(behind(list[m]+fineStart[j],fineEnd[j]-fineStart[j])){
            code|=16384;extraFaces++;
        }
    }
    frameIndex=k;compiling=0;choice[PARTICLES]=8;motesFX();compiling=1;
}
