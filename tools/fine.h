// Offline 640x480 only. An occluder can change at a subpixel seam.
// Keep the least favorable depth from the continuous projection, the
// integer sample grid and two quarter-pixel setup conventions.
static float fineZ[480][640];
static BYTE finePlanes[8192];
static int fineStart[8192],fineEnd[8192],fineCount,extraFaces,extraMotes,emptyMotes;
static float field[480][640];
static int firstSample(float x){
    // First pixel center >= x. The opposite edge is exclusive.
    int t=int(x);
    return t+(x>t+.5f);
}
static void deposit(const C3D_VTCF *v,int mode){
    const float scale=640.f/1024;
    float x[3],y[3];
    for(int i=0;i<3;i++){
        x[i]=v[i].x*scale;y[i]=v[i].y*scale;
        if(mode==1){x[i]+=.5f;y[i]+=.5f;}
        if(mode>=2){
            float offset=mode==2?.5f:0.f;
            x[i]=int(4*x[i]+offset)*.25f;y[i]=int(4*y[i]+offset)*.25f;
        }
    }
    float a=x[1]-x[0],b=y[1]-y[0],c=x[2]-x[0],d=y[2]-y[0];
    float det=a*d-b*c;
    if(fabs(det)<1.f)return;
    float e=v[1].z-v[0].z,f=v[2].z-v[0].z;
    float dx=(e*d-b*f)/det,dy=(a*f-e*c)/det;
    float z0=v[0].z+float(fabs(dx)+fabs(dy))+12.f;
    int bottom=min(480,firstSample(max(y[0],max(y[1],y[2]))));
    for(int j=max(0,int(min(y[0],min(y[1],y[2]))));j<bottom;j++){
        float sy=j+.5f,l=640,r=0;
        for(int k=0;k<3;k++){
            int h=(k+1)%3;
            if((y[k]>sy)==(y[h]>sy))continue;
            float q=x[k]+(x[h]-x[k])*(sy-y[k])/(y[h]-y[k]);
            l=min(l,q);r=max(r,q);
        }
        int end=min(640,firstSample(r));
        for(int t=max(0,firstSample(l));t<end;t++){
            float z=z0+(sy-y[0])*dy+(t+.5f-x[0])*dx;
            if(z<field[j][t])field[j][t]=z;
        }
    }
}
// Bound each triangle with its three edges expanded by one pixel.
// Compare a lower depth bound against the farthest of all coverage maps.
static int behind(const C3D_VTCF *p){
    float x[3],y[3],l=640,r=0,t=480,b=0,z=65536;
    int i;
    for(i=0;i<3;i++){
        x[i]=p[i].x*.625f;y[i]=p[i].y*.625f;
        l=min(l,x[i]);r=max(r,x[i]);t=min(t,y[i]);b=max(b,y[i]);
        z=min(z,p[i].z);
    }
    int left=max(0,int(l-.5f)),right=min(639,int(r+1.f));
    int top=max(0,int(t-.5f)),bottom=min(479,int(b+1.f));
    float a=x[1]-x[0],c=x[2]-x[0],d=y[1]-y[0],e=y[2]-y[0];
    float det=a*e-d*c,sign=det>0?1.f:-1.f;
    if(fabs(det)<.01f)return 0;
    float f=p[1].z-p[0].z,g=p[2].z-p[0].z;
    float dx=(f*e-d*g)/det,dy=(a*g-f*c)/det;
    float nearZ=p[0].z-1.5f*float(fabs(dx)+fabs(dy))-4.f;
    float A[3],B[3],D[3];
    for(i=0;i<3;i++){
        int j=(i+1)%3;
        A[i]=sign*(y[i]-y[j]);B[i]=sign*(x[j]-x[i]);
        D[i]=A[i]*x[i]+B[i]*y[i]-float(fabs(A[i])+fabs(B[i]));
    }
    for(int row=top;row<=bottom;row++)for(int col=left;col<=right;col++){
        float bound=fineZ[row][col];
        if(bound<z)continue;
        float sx=col+.5f,sy=row+.5f;
        for(i=0;i<3;i++)if(sx*A[i]+sy*B[i]<D[i])break;
        if(i==3&&bound>=nearZ+(sx-x[0])*dx+(sy-y[0])*dy)return 0;
    }
    return 1;
}
// Clipped fans may straddle a depth discontinuity in their bounding
// rectangle. Each emitted triangle can be hidden by a different surface.
static int hiddenFan(const C3D_VTCF *p,int n){
    for(int i=0;i<n;i+=3)if(!behind(p+i))return 0;
    return 1;
}
static void bakeMote(int i,V p,float size){
    count[6]=0;sprite(p,size,size*1.6f,0xffcd6a);
    if(!count[6]||hiddenFan(list[6],count[6])){
        route.moteSkip[extended][frameIndex][i>>3]|=BYTE(1<<(i&7));
        if(count[6])extraMotes++;else emptyMotes++;
    }
}
// Test the reflected geometry against static opaque depth, never against
// the translucent water. Keep the original ordering of all surviving faces.
static void bakeReflection(int m,V a,V b,V c,V d,unsigned col,float us,float vs,float du,float dv){
    int idx=mirrorOrdinal++,before=count[m];
    if(idx>=256)exit(15);
    bakingMirror=0;
    face(m,a,b,c,d,col,us,vs,du,dv);
    bakingMirror=1;
    // Empty even at the compiler's finer area threshold. Keep separate
    // from depth rejections so either change can be measured in isolation.
    if(before==count[m])route.emptyMirror[extended][frameIndex][idx>>3]|=BYTE(1<<(idx&7));
    if(before<count[m]&&hiddenFan(list[m]+before,count[m]-before))
        route.reflection[extended][frameIndex][idx>>3]|=BYTE(1<<(idx&7));
}
// The low 20 bits retain the original sky rectangles and their UVs.
// At most ten disjoint spans can exist per row. In the high bits of
// each band head, flag entire spans behind the static opaque union.
// Use all four setup grids and guard exposed edges by two pixels.
static int skyBefore,skyAfter,spanCount,spanSkip;
static void fineSky(int k){
    unsigned *mask=route.sky[extended][k];
    for(int top=0;top<15;){
        int end=top+1;
        while(end<15&&mask[end]==mask[top])end++;
        int span=0;
        for(int x=0;x<20;){
            if(mask[top]&(1u<<x)){x++;continue;}
            int right=x+1;
            while(right<20&&!(mask[top]&(1u<<right)))right++;
            int hide=1;
            for(int v=max(0,32*top-2);hide&&v<min(480,32*end+2);v++)
                for(int u=max(0,32*x-2);u<min(640,32*right+2);u++)
                    if(fineZ[v][u]>=63968.f){hide=0;break;}
            int cells=(right-x)*(end-top);
            spanCount++;skyBefore+=cells;
            if(hide){mask[top]|=1u<<(20+span);spanSkip++;}
            else skyAfter+=cells;
            span++;x=right;
        }
        top=end;
    }
}
static void finePass(int k){
    int first=route.start[extended][k],partial=0,edges=0;
    memset(fineZ,0,sizeof(fineZ));
    int j;
    for(int mode=0;mode<4;mode++){
        memset(field,0x7f,sizeof(field));
        for(j=0;j<fineCount;j++){
            int m=route.face[route.step[first+j]&FACE_ID].material;
            for(int i=fineStart[j];i<fineEnd[j];i+=3)deposit(list[m]+i,mode);
        }
        for(int y=0;y<480;y++)for(int x=0;x<640;x++)
            if(field[y][x]>fineZ[y][x])fineZ[y][x]=field[y][x];
    }
    fineSky(k);
    for(j=0;j<fineCount;j++){
        if(fineEnd[j]==fineStart[j])continue;
        WORD &code=route.step[first+j];
        int m=route.face[code&FACE_ID].material;
        if(hiddenFan(list[m]+fineStart[j],fineEnd[j]-fineStart[j])){
            code|=16384;extraFaces++;
        }else{
            if(!(code&INSIDE)){
                if(edges>=128)exit(16);
                route.planes[extended][k][edges++]=finePlanes[j];
            }
            int n=(fineEnd[j]-fineStart[j])/3,bits=0;
            if(n<2||n>4)continue;
            for(int i=0;i<n;i++)if(behind(list[m]+fineStart[j]+3*i))bits|=1<<i;
            if(bits){
                if(partial>=128)exit(14);
                code|=8192;
                route.partial[extended][k][partial++]=BYTE((n<<4)|bits);
            }
        }
    }
    frameIndex=k;compiling=0;choice[PARTICLES]=8;motesFX();
    memset(count,0,sizeof(count));
    mirrorOrdinal=0;mirror=bakingMirror=1;
    reflectedWorld();
    mirror=bakingMirror=0;compiling=1;
}
