// Confirm positions before removing any span. A different clip outcome can
// change the contents of a list even if its vertex count stays constant.
static unsigned positionKey(int m,int first,int length){
    unsigned h=2166136261u;
    for(int j=first;j<first+length;j++){
        // Ignore x87 spill noise in the guard only. No submitted values change.
        // Positive screen coordinates round to 1/16 pixel, depth to one unit.
        const C3D_VTCF &v=vertex(m,j);
        float key[3]={v.x+524288.f,v.y+524288.f,v.z+8388608.f};
        DWORD bits[3];memcpy(bits,key,sizeof(bits));
        h=(h^bits[0])*16777619u;
        h=(h^bits[1])*16777619u;
        h=(h^bits[2])*16777619u;
    }
    return h;
}
static int hiddenTriangles,retainedRuns;
static int reflectedEnd[28],particleStart;
static void measureCoverage(){
    for(int m=0;m<28;m++)for(int i=0;i<count[m];i+=3){
        int group=i<reflectedEnd[m]?1:m==5?2:m==6&&i>=particleStart?4:
                  (m==6||m==13||m==26)?3:0;
        const C3D_VTCF &a=vertex(m,i),&b=vertex(m,i+1),&c=vertex(m,i+2);
        recording->triangles[group]++;
        recording->pixels[group]+=.5*fabs((b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x));
    }
}
static void removeHidden(int inspect=0){
    const Visibility &v=route.visibility;
    int k=frameIndex;
    const HiddenRun *r=v.hidden+v.offset[k];
    for(int m=0;m<28;m++){
        int n=count[m],start=0,dst=0;
        const HiddenRun *end=r+v.runs[k][m];
        if(n!=v.vertices[k][m]){retainedRuns+=int(end-r);r=end;continue;}
        int reflected=inspect?reflectedEnd[m]:0,particles=particleStart;
        for(;r<end;r++){
            if(positionKey(m,r->first,r->length)!=r->signature){retainedRuns++;continue;}
            if(inspect){
                if(r->first<reflected)reflectedEnd[m]-=min(reflected-r->first,int(r->length));
                if(m==6&&r->first<particles)particleStart-=min(particles-r->first,int(r->length));
            }
            int size=r->first-start;
            if(dst!=start&&size)memmove(refs[m]+dst,refs[m]+start,size*sizeof(void*));
            dst+=size;start=r->first+r->length;
        }
        if(dst!=start){
            if(start<n)memmove(refs[m]+dst,refs[m]+start,(n-start)*sizeof(void*));
            count[m]=dst+n-start;
            hiddenTriangles+=(n-count[m])/3;
        }
    }
}
