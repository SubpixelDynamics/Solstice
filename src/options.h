#include "bank.h"
enum { PRESET,MODE,FORMAT,TEXCAP,MIPS,BIAS,PERSP,GEOM,LIGHTS,DETAIL,REFLECT,PARTICLES,FOG,COPIES,BUDGET,LOOP,ROWS };
struct Choice { const char *label,*flag,*items[17]; };
static const Choice menu[ROWS]={
 {"Profile","--preset",{"4","8","rgb","custom"}},
 {"Resolution","--mode",{"320x240","400x300","512x384","640x480","800x600","1024x768"}},
 {"Texture format","--format",{"rgb565","vq"}},
 {"Texture cap","--size",{"64","128","256","512","mixed"}},
 {"Mipmapping","--mips",{"off","on"}},
 {"LOD bias","--bias",{"0","1","2","3","4","5","6","7","8","9","10","11","12","13","14","15"}},
 {"Perspective","--perspective",{"0","1","2","3","4","5","6","7","8","9"}},
 {"Geometry","--geometry",{"low","medium","high","extreme"}},
 {"Lightmaps","--lights",{"0","1","3","9"}},
 {"Detail textures","--detail",{"off","on"}},
 {"Reflections","--reflection",{"off","reduced","full"}},
 {"Particles","--particles",{"0","25","50","75","100","150","200","300","400"}},
 {"Distance fog","--fog",{"off","on"}},
 {"Resident sets","--sets",{"1","2"}},
 {"Texture limit","--budget",{"auto","256","512","1024","1536","2048","2240","3072","4096","5120","6144"}},
 {"Run mode","--run",{"single","repeat","stress"}}
};
static int choice[ROWS],dims[27],active[27],mapCount,slot,lightCount,autoShow,interactive;
static unsigned estimate,allocated,limit;
static const char *value(int i){return menu[i].items[choice[i]];}
static void preset(int n){
 static const int defaults[ROWS]={0,3,1,3,1,8,3,2,3,1,2,4,1,0,0,0};
 memcpy(choice,defaults,sizeof(choice));choice[PRESET]=n;
 if(n==1){choice[COPIES]=1;choice[GEOM]=3;choice[PARTICLES]=6;}
 if(n==2){choice[FORMAT]=0;choice[TEXCAP]=4;}
}
static int change(int i,int n){
 if(i==PRESET){if(n>=3)return 0;preset(n);}
 else {choice[i]=n;if(i!=LOOP)choice[PRESET]=3;}
 return 1;
}
static int levelBytes(int n,int vq){
 int b=vq?(n==1?1:n*n/4):n*n*2;return (b+7)&~7;
}
static void plan(){
 sscanf(value(MODE),"%dx%d",&width,&height);
 lightCount=atoi(value(LIGHTS));estimate=0;mapCount=0;
 limit=1024u*atoi(value(BUDGET));
 for(int i=0;i<27;i++){
    active[i]=(i==12||i==14)?choice[DETAIL]:i==13?lightCount>0:(i>=15&&i<=22)?i<14+lightCount:1;
    if(!active[i])continue;
    int cap=choice[TEXCAP]==4?(i<5||i==11?256:i==6||i==26?64:128):atoi(value(TEXCAP));
    int size=dims[i]=cap<original[i]?cap:original[i],bytes=0;
    do{bytes+=levelBytes(size,choice[FORMAT]);size/=2;}while(size&&choice[MIPS]);
    estimate+=(bytes+511)&~511;mapCount++;
 }
 estimate*=choice[COPIES]+1;mapCount*=choice[COPIES]+1;
}
static unsigned required(){
 return estimate+width*height*6u+(choice[FORMAT]?2048u*mapCount:0);
}
static void configure(Test *c){
 plan();c->id=820+choice[PRESET];strcpy(c->name,"solstice_bench");
 c->format=choice[FORMAT]?20:4;c->size=512;c->mips=choice[MIPS];c->filter=c->mips?5:2;
 c->perspective=choice[PERSP];c->residents=27*(choice[COPIES]+1);
 if(choice[LOOP])repeats=choice[LOOP]==1?3:10;
 note("BENCH preset=%s frames=%d repeats=%d estimate=%u nominal_with_buffers_and_books=%u",value(PRESET),frames,repeats,estimate,required());
 for(int i=0;i<ROWS;i++)note("OPTION %s %s",menu[i].flag,value(i));
}
static int bankIndex(int m){return slot+m;}


