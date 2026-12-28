// Compile triangle visibility only. No transforms, vertices, colours or
// depth samples are stored. Compile against Dawn's exact pointer stream.
#define main probe_main
#include "../src/probe.cpp"
#undef main
namespace Vault {
static float zbuf[480][640];
static BYTE keep[28][4096];
static int tested[28],omitted[28],runs[28];
static double area[28],saved[28];
static float edge(const FV &a,const FV &b,const FV &c){
    return (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
}
// Rasterize opaque depth first. Deposit with exclusive edges and audit
// with inclusive edges. Keep anything within a depth or setup tie.
static int sampleTriangle(int m,int i,int mode,int check){
    float x[3],y[3],z[3];
    for(int j=0;j<3;j++){
        const FV &v=*fv(m,i+j);
        x[j]=v.x;y[j]=v.y;z[j]=v.z;
        if(mode==1){x[j]+=.5f;y[j]+=.5f;}
        if(mode>=2){
            float bias=mode==2?.5f:mode==3?0.f:.9999f;
            x[j]=int(x[j]*4+bias)*.25f;y[j]=int(y[j]*4+bias)*.25f;
        }
    }
    float a=x[1]-x[0],b=y[1]-y[0],c=x[2]-x[0],d=y[2]-y[0];
    float det=a*d-b*c;
    if(fabs(det)<.01f)return 0;
    float dx=((z[1]-z[0])*d-(z[2]-z[0])*b)/det;
    float dy=((z[2]-z[0])*a-(z[1]-z[0])*c)/det;
    float guard=4.f+.5f*float(fabs(dx)+fabs(dy));
    int low=max(0,int(min(y[0],min(y[1],y[2]))));
    int high=min(479,int(max(y[0],max(y[1],y[2]))));
    for(int row=low;row<=high;row++){
        float sy=row+.5f,left=641,right=-1;
        for(int j=0;j<3;j++){
            int k=(j+1)%3;
            if(sy<min(y[j],y[k])||sy>max(y[j],y[k]))continue;
            if(y[j]==y[k]){
                left=min(left,min(x[j],x[k]));right=max(right,max(x[j],x[k]));
            }else{
                float v=x[j]+(x[k]-x[j])*(sy-y[j])/(y[k]-y[j]);
                left=min(left,v);right=max(right,v);
            }
        }
        if(left>right)continue;
        float pad=check?.003f:-.003f;
        if(!check&&(sy<=min(y[0],min(y[1],y[2]))||sy>=max(y[0],max(y[1],y[2]))))continue;
        int start=max(0,int(left+.5f-pad)),end=min(639,int(right-.5f+pad));
        float base=z[0]+(sy-y[0])*dy+(check?-guard:guard);
        for(int col=start;col<=end;col++){
            float zz=base+(col+.5f-x[0])*dx;
            float &target=zbuf[row][col];
            if(check){if(zz<=target)return 1;}
            else if(zz<target)target=zz;
        }
    }
    return 0;
}
static int compileVis(){
    makeCases();preset(0);choice[REFLECT]=1;tune=LATE|SUN|TEX|CLEARZ|LOD;
    renderer=3;visibility=3;pathFlags=SWIFT|SKY_SPANS;
    if(!loadRoute())return 2;
    FILE *out=fopen("VEIL.DAT","wb");if(!out)return 3;
    for(extended=0;extended<=1;extended++){
        plan();
        for(int k=0;k<710;k++){
            frameIndex=k;
            float time=k<630?k/629.f:k<702?(k-630)/71.f:(k-702+.4f)/8;
            if(!prepare(cases,time))return 4;
            memset(keep,0,sizeof(keep));
            for(int mode=0;mode<5;mode++){
                memset(zbuf,0x7f,sizeof(zbuf));
                for(int j=0;j<11;j++){
                    int m=opaqueOrder[j];
                    for(int i=0;i<count[m];i+=3)sampleTriangle(m,i,mode,0);
                }
                for(int m=0;m<28;m++)for(int i=0;i<count[m];i+=3)
                    if(!keep[m][i/3]&&sampleTriangle(m,i,mode,1))keep[m][i/3]=1;
            }
            for(int m=0;m<28;m++){
                WORD record[4098];int n=2;
                record[0]=WORD(count[m]);
                for(int i=0;i<count[m];i+=3){
                    float size=.5f*float(fabs(edge(*fv(m,i),*fv(m,i+1),*fv(m,i+2))));
                    area[m]+=size;tested[m]++;
                    if(keep[m][i/3])continue;
                    saved[m]+=size;omitted[m]++;
                    if(!i||keep[m][i/3-1]){record[n++]=WORD(i);record[n++]=0;runs[m]++;}
                    record[n-1]+=3;
                }
                record[1]=WORD(n);
                if(fwrite(record,2,n,out)!=n)return 5;
            }
        }
    }
    for(int m=0;m<28;m++)if(tested[m])printf("%d: %d/%d runs %d area %.3f/%.3f\n",m,omitted[m],tested[m],runs[m],saved[m]/1420,area[m]/1420);
    return fclose(out)!=0;
}
}
int main(){_controlfp(_PC_53|_RC_NEAR,_MCW_PC|_MCW_RC);return Vault::compileVis();}
