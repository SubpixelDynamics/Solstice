#ifndef PROBE_MODEL_H
#define PROBE_MODEL_H
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

/* Independent of Windows and the private SDK: also compiled by the host tests. */
static unsigned logtwo(unsigned n) { unsigned r=0; while(n>1) {n>>=1; ++r;} return r; }
static unsigned char patternIndex(unsigned x,unsigned y,unsigned w,unsigned h)
{
    unsigned dx=w/8,dy=h/8;
    return (unsigned char)((x/(dx?dx:1)+8*(y/(dy?dy:1)))&255);
}
static unsigned short bookColor(unsigned i)
{
    if(!i) return 0;
    return (unsigned short)((((i*3+7)&31)<<11)|(((i*5+13)&63)<<5)|((i*11+3)&31));
}
static unsigned short convert565(unsigned short c,int fmt)
{
    if(fmt==3) return (unsigned short)(0x8000|((c>>1)&0x7fe0)|(c&31));
    if(fmt==15) return (unsigned short)(0x8000|((c>>4)&0xf00)|((c>>3)&0xf0)|((c>>1)&15));
    return c;
}
static unsigned expandWord(unsigned short c,int fmt)
{
    unsigned r,g,b;
    if(fmt==3) {r=(c>>10)&31;g=(c>>5)&31;b=c&31; r=(r<<3)|(r>>2);g=(g<<3)|(g>>2);b=(b<<3)|(b>>2);}
    else if(fmt==15) {r=((c>>8)&15)*17;g=((c>>4)&15)*17;b=(c&15)*17;}
    else {r=(c>>11)&31;g=(c>>5)&63;b=c&31;r=(r<<3)|(r>>2);g=(g<<2)|(g>>4);b=(b<<3)|(b>>2);}
    return (r<<16)|(g<<8)|b;
}
enum { DRAW, TEXTURE, STATES, PRESSURE, RECOVER, CLEARTEST, UPLOAD, PRIMITIVE };
struct Test {
    int id,kind,tier,format,size,tiled,placed,mips,filter,light,blend,depth,fog,texop;
    int triangles,batch,switches,blit,perspective,dither,api,clamp;
    int pattern,motion,residents,effects,scene,gradient,interval;
    char name[96];
};
static Test cases[512];
static int caseCount;
static Test *add(int id,const char *name,int kind=TEXTURE,int tier=0)
{
    Test *t=&cases[caseCount++]; memset(t,0,sizeof(*t));t->id=id;t->kind=kind;t->tier=tier;
    t->format=4;t->size=128;t->triangles=2;t->batch=6;t->dither=-1;t->pattern=-1;t->interval=1;
    strncpy(t->name,name,sizeof(t->name)-1);return t;
}
static void makeCases(void)
{
    caseCount=0;
    Test *t=add(810,"solstice_zenith",TEXTURE,0);
    t->format=20;t->size=512;t->filter=5;t->mips=1;t->light=1;t->perspective=3;t->depth=1;
    t->scene=2;t->motion=1;t->effects=1;t->residents=27;t->pattern=0;
    t->batch=192;t->triangles=0;
}
static int parseNumber(const char *s,int lo,int hi,int *out)
{
    char *end;long v;if(!s||!*s)return 0;v=strtol(s,&end,10);
    if(*end || v<lo || v>hi)return 0;*out=(int)v;return 1;
}
#endif
