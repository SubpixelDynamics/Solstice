// Per-material visibility runs over Dawn's live CIF pointer lists.
// Each record is [source vertex count, record words, start, length, ...].
// The two ranges share one bank, checked byte for byte during compilation.
#include "veil_id.h"
static WORD skips[VEIL_BYTES/2];
static const WORD *runsByView[710][28];
static int loadVeil(){
    char file[MAX_PATH];
    if(!GetModuleFileNameA(NULL,file,sizeof(file))||!strrchr(file,'\\')||strlen(file)>MAX_PATH-14)return 0;
    strcpy(strrchr(file,'\\')+1,"VEIL.DAT");
    FILE *f=fopen(file,"rb");if(!f)return error("visibility file",errno);
    size_t bytes=fread(skips,1,sizeof(skips),f);
    int extra=fgetc(f);fclose(f);
    unsigned hash=2166136261u;
    for(unsigned i=0;i<bytes;i++)hash=(hash^((BYTE*)skips)[i])*16777619u;
    if(bytes!=VEIL_BYTES||extra!=EOF||hash!=VEIL_HASH)return error("visibility checksum",hash);
    unsigned at=0;
    for(int k=0;k<710;k++)for(int m=0;m<28;m++){
        if(at+2>VEIL_BYTES/2)return error("visibility header",at);
        const WORD *s=skips+at;
        if(s[0]>12288||s[0]%3||s[1]<2||(s[1]&1)||at+s[1]>VEIL_BYTES/2)return error("visibility bounds",at);
        int last=0;
        for(int j=2;j<s[1];j+=2){
            if(s[j]<last||s[j]%3||!s[j+1]||s[j+1]%3||s[j]+s[j+1]>s[0])return error("visibility range",at);
            last=s[j]+s[j+1];
        }
        runsByView[k][m]=s;at+=s[1];
    }
    note("VEIL bytes=%u hash=%08X",bytes,hash);
    return at==VEIL_BYTES/2;
}
static unsigned veilFallback[710];
static int filterVeil(){
    if(frameIndex<0||frameIndex>=710)return error("visibility view",frameIndex);
    // A clipping decision can differ between host and guest. Check the
    // entire stream before moving any pointer, then use Dawn on disagreement.
    const WORD **view=runsByView[frameIndex];
    for(int slot=0;slot<28;slot++)if(view[slot][0]!=count[slot]){
        veilFallback[frameIndex]++;
        return 1;
    }
    for(int m=0;m<28;m++){
        int n=count[m];
        if(!(pathFlags&((m==5||m==6||m==13||m==26)?TIDE:STONE)))continue;
        const WORD *s=view[m];
        if(s[1]==2)continue;
        void **v=refs[m];
        int dst=s[2],src=dst+s[3];
        for(int j=4;j<s[1];j+=2){
            int length=s[j]-src;
            memmove(v+dst,v+src,length*sizeof(void*));
            dst+=length;src=s[j]+s[j+1];
        }
        if(src<n)memmove(v+dst,v+src,(n-src)*sizeof(void*));
        count[m]=dst+n-src;
    }
    return 1;
}
