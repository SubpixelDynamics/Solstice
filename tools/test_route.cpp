// Compare the indexed and procedural geometry and independently rasterize
// visibility with/without the rejection list at 160 x 120 sample centers.
#define main probe_main
#include "../src/probe.cpp"
#undef main
namespace Vault {
static float depth[120][160],reference[120][160];
static int counts[28];
static C3D_VTCF baseline[28][12288];
static void raster(){
    int y,x;
    for(y=0;y<120;y++)for(x=0;x<160;x++)depth[y][x]=65535;
    for(int m=0;m<28;m++){
        if(m==5||m==6||m==13||m==26)continue;
        for(int i=0;i<count[m];i+=3){
            C3D_VTCF *v=list[m]+i;
            float a=v[1].x-v[0].x,b=v[1].y-v[0].y,c=v[2].x-v[0].x,d=v[2].y-v[0].y;
            float det=a*d-b*c;if(fabs(det)<.01)continue;
            int l=int(min(v[0].x,min(v[1].x,v[2].x))*.25f),r=int(max(v[0].x,max(v[1].x,v[2].x))*.25f);
            int t=int(min(v[0].y,min(v[1].y,v[2].y))*.25f),bot=int(max(v[0].y,max(v[1].y,v[2].y))*.25f);
            for(y=t;y<=bot&&y<120;y++)for(x=l;x<=r&&x<160;x++){
                float dx=4*x+2-v[0].x,dy=4*y+2-v[0].y;
                float u=(dx*d-dy*c)/det,w=(dy*a-dx*b)/det;
                if(u>=0&&w>=0&&u+w<=1){
                    float z=v[0].z+u*(v[1].z-v[0].z)+w*(v[2].z-v[0].z);
                    if(z<depth[y][x])depth[y][x]=z;
                }
            }
        }
    }
}
static int checkRoute(){
    FILE *f=fopen("assets/ROUTE.DAT","rb");if(!f)return 1;
    size_t n=fread(&route,1,sizeof(route),f);fclose(f);
    unsigned h=2166136261u;
    for(unsigned i=0;i<n;i++)h=(h^((BYTE*)&route)[i])*16777619u;
    if(h!=ROUTE_HASH)return 2;
    makeCases();preset(0);choice[REFLECT]=1;tune=LATE|SUN|TEX|CLEARZ|LOD;
    int different=0;
    for(renderer=3;renderer<=4;renderer++)for(extended=0;extended<=1;extended++){
        plan();int total=0,saved=0;
        for(int k=0;k<710;k++){
            float time=k<630?k/629.f:k<702?(k-630)/71.f:(k-702+.4f)/8;
            frameIndex=k;diagnostic=LIVE;
            if(!prepare(cases,time))return 3;
            int m;
            for(m=0;m<28;m++){
                counts[m]=count[m];memcpy(baseline[m],list[m],sizeof(C3D_VTCF)*count[m]);
            }
            diagnostic=NO_PVS;if(!prepare(cases,time))return 4;
            for(m=0;m<28;m++){
                if(counts[m]!=count[m]){printf("mismatch k=%d m=%d %d %d\n",k,m,counts[m],count[m]);return 5;}
                for(int j=0;j<count[m];j++){
                    C3D_VTCF &v=list[m][j],&b=baseline[m][j];
                    if(fabs(v.x-b.x)>.02||fabs(v.y-b.y)>.02||fabs(v.z-b.z)>1||fabs(v.s-b.s)>.01||fabs(v.t-b.t)>.01||
                       fabs(v.r-b.r)>.2||fabs(v.g-b.g)>.2||fabs(v.b-b.b)>.2){printf("coord k=%d m=%d j=%d x=%f %f shade=%f %f\n",k,m,j,v.x,b.x,v.r,b.r);return 6;}
                }
            }
            if(renderer==3){raster();memcpy(reference,depth,sizeof(depth));}
            diagnostic=NORMAL;if(!prepare(cases,time))return 7;
            for(m=0;m<28;m++){
                if(count[m]&&!active[m==27?23:m])return 8;
                total+=counts[m]/3;saved+=(counts[m]-count[m])/3;
            }
            if(renderer==3){
                raster();
                if(memcmp(reference,depth,sizeof(depth))){
                    if(different<4)printf("depth mismatch at %d\n",k);
                    different++;
                }
            }
        }
        printf("renderer=%d extended=%d triangles=%d hidden=%d depth mismatches=%d\n",renderer,extended,total,saved,different);
    }
    return different?9:0;
}
}
int main(){_controlfp(_PC_53|_RC_NEAR,_MCW_PC|_MCW_RC);return Vault::checkRoute();}
