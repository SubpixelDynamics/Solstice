// Offline verification of the shipping atlas and the live source masks.
#define main probe_main
#include "../src/probe.cpp"
#undef main
namespace Vault {
static WORD atlas[9][256][256];
static int initAtlas(){
    FILE *f=fopen("assets/VAULT17.DAT","rb");if(!f)return 0;
    WORD book[256][4];
    if(fread(book,1,sizeof(book),f)!=sizeof(book))return 0;
    int n=256;
    for(int level=0;level<9;level++,n>>=1){
        int b=max(1,n/2);
        for(int y=0;y<b;y++)for(int x=0;x<b;x++){
            int index=fgetc(f);if(index<0)return 0;
            for(int k=0;k<4;k++)atlas[level][2*y+k/2][2*x+(k&1)]=book[index][k];
        }
        if(fseek(f,(8-(b*b)%8)%8,SEEK_CUR))return 0;
    }
    int valid=ftell(f)==23912;fclose(f);return valid;
}
// Test a superset of the possible sample footprint. The blended mip pair
// can vary by driver. A non-black candidate rules out a blanket UV crop.
static int blackAtEveryLevel(int j){
    float u=2,v=2,s=-1,t=-1;
    for(int h=0;h<3;h++){
        C3D_VTCF &p=vertex(6,j+h);if(p.w<=0)return 0;
        float x=p.s/p.w,y=p.t/p.w;
        u=min(u,x);s=max(s,x);v=min(v,y);t=max(t,y);
    }
    int n=256;
    for(int l=0;l<9;l++,n>>=1){
        int a=int(floor(u*n))-1,b=int(floor(s*n))+1;
        int c=int(floor(v*n))-1,d=int(floor(t*n))+1;
        for(int y=c;y<=d;y++)for(int x=a;x<=b;x++)
            if(atlas[l][y&(n-1)][x&(n-1)])return 0;
    }
    return 1;
}
static int check(){
    if(!initAtlas())return 1;
    makeCases();preset(0);choice[REFLECT]=1;
    city=0;
    FILE *in=fopen("assets/ROUTE.DAT","rb");if(!in)return 2;
    size_t bytes=fread(&route,1,sizeof(route),in);fclose(in);
    if(bytes!=sizeof(route)-sizeof(route.step)+route.steps*2||!compactRoute()||!checkVisibility())return 3;
    initMaterials();
    for(extended=0;extended<=1;extended++){
        plan();
        int faces[28]={0},removed=0,skipped=0,halosRemoved=0,reflected=0;
        int black=0,tested=0,skyTris=0,sunTris=0;
        double skyArea=0;
        for(int k=0;k<710;k++){
            frameIndex=k;
            float time=k<630?k/629.f:k<702?(k-630)/71.f:(k-702+.4f)/8;
            if(!prepare(cases,time)||!early||early->halos!=haloCount||retainedRuns)return 4;
            for(int j=0;j<count[6];j+=3){
                tested++;if(blackAtEveryLevel(j))black++;
            }
            removed+=early->removed;skipped+=hiddenTriangles;
            for(int i=compactStart[extended][k];i<compactStart[extended][k+1];i++){
                int code=route.step[i];
                if(code&32768){
                    int m=route.face[code&FACE_ID].material;
                    if(m>=28)return 5;
                    faces[m]++;
                }
            }
            for(int h=0;h<1024;h++)if(omitted(early->sprite,h))halosRemoved++;
            for(int r=0;r<256;r++)if(omitted(early->reflection,r))reflected++;
            const unsigned *rows=route.sky[extended][k];
            for(int y=0;y<15;){
                unsigned row=rows[y]&0xfffff,mask=early->sky[y];
                int end=y+1;
                while(end<15&&(rows[end]&0xfffff)==row)end++;
                for(int x=0;x<20;){
                    if(row&(1<<x)){x++;continue;}
                    int right=x+1;while(right<20&&!(row&(1<<right)))right++;
                    int halves=(mask&1)+((mask>>1)&1);
                    skyTris+=halves;skyArea+=512.*(end-y)*(right-x)*halves;
                    mask>>=2;x=right;
                }
                if(mask)return 6;
                y=end;
            }
            sunTris+=(early->sun&1)+(early->sun>>1);
        }
        printf("range %d: %d early / %d total, %d reflected faces, %d halos\n",extended,removed,skipped,reflected,halosRemoved);
        printf("all-mip black triangles %d/%d, sky %d (%.0f pixels/view), sun %d\n",black,tested,skyTris,skyArea/710,sunTris);
        for(int m=0;m<28;m++)if(faces[m])printf("material %d: %d early static faces\n",m,faces[m]);
    }
    return 0;
}
}
int main(){_controlfp(_PC_53|_RC_NEAR,_MCW_PC|_MCW_RC);return Vault::check();}
