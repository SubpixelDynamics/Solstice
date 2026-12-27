// Conservative 160 x 120 coverage buffer for the offline flight compiler.
// Each occupied cell must lie inside a single convex opaque face. Test the
// least favourable corner on each edge with a two-pixel (640 mode) guard.
static float covered[120][160];
static int occluded(const C3D_VTCF *p,int n){
    float x[16],y[16],nearZ=p[0].z,farZ=p[0].z;
    float l=160,r=0,t=120,b=0;
    int i,j,k;
    for(i=0;i<n;i++){
        x[i]=p[i].x*(160.f/width);y[i]=p[i].y*(120.f/height);
        l=min(l,x[i]);r=max(r,x[i]);t=min(t,y[i]);b=max(b,y[i]);
        nearZ=min(nearZ,p[i].z);farZ=max(farZ,p[i].z);
    }
    int left=max(0,int(l-.52f)),right=min(159,int(r+.52f));
    int top=max(0,int(t-.52f)),bottom=min(119,int(b+.52f));
    int hidden=1;
    for(j=top;j<=bottom&&hidden;j++)for(k=left;k<=right;k++){
        if(!covered[j][k]||covered[j][k]+8>=nearZ){hidden=0;break;}
    }
    if(hidden)return 1;
    if(r-l<1.5f||b-t<1.5f)return 0;
    float area=0;
    for(i=0;i<n;i++)area+=x[i]*y[(i+1)%n]-y[i]*x[(i+1)%n];
    if(fabs(area)<5)return 0;
    float sign=area>0?1.f:-1.f;
    for(j=top;j<=bottom;j++)for(k=left;k<=right;k++){
        if(covered[j][k]&&covered[j][k]<=farZ)continue;
        for(i=0;i<n;i++){
            float dx=sign*(x[(i+1)%n]-x[i]),dy=sign*(y[(i+1)%n]-y[i]);
            if(dx*(j+.5f-y[i])-dy*(k+.5f-x[i])<=1.02f*(fabs(dx)+fabs(dy)))break;
        }
        if(i==n)covered[j][k]=farZ;
    }
    return 0;
}
static int skyCells;
static void skyMask(int frame){
    for(int y=0;y<15;y++)for(int x=0;x<20;x++){
        int skip=1;
        for(int j=8*y;j<8*y+8;j++)for(int i=8*x;i<8*x+8;i++)if(!covered[j][i])skip=0;
        if(skip){route.sky[extended][frame][y]|=1u<<x;skyCells++;}
    }
}
