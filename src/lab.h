// Shared by untimed readback and timed submission. S,T are premultiplied by W.
static Texture pool[81];
static const int materials[]={6,2,1,5,6,2,1,5,6,2,1,5,1,2,3,4};
static void fixture(const Test *c,int step)
{
    int j;
    quad(vertices,16,16,(float)width-16,(float)height-16,30000,0xffffff,255,1,1);
    for(j=0;j<6;++j){
        C3D_VTCF &v=vertices[j];float x=v.s,y=v.t;
        if(c->gradient){
            v.r=x*255;v.g=y*255;v.b=128+32*(x-y);v.a=(c->fog||c->blend)?255*x:255;
        }else if(c->pattern==6&&(c->motion||c->id<210)){
            float shift=c->motion?step*0.25f:0;
            v.w=y?1.0f:0.125f;
            v.x=width*0.5f+(x-0.5f)*(width-32)*(y?1.0f:0.125f)+shift;
            v.s=(x*3+shift/128)*v.w;v.t=((1-y)*12+shift/128)*v.w;
        }
    }
    if(c->gradient&&c->depth)
        quad(vertices+6,16,16,(float)width-16,(float)height-16,c->id==456?30001.0f:29999.0f,0x20c040,255,1,1);
}
// Four projected strips (floor, right wall, ceiling, left wall), six bays,
// four panels per bay. Draw adjacent surfaces before their equal-Z overlays.
static int hall(const Test *c,int step)
{
    static const float cx[]={-1,1,1,-1,-1},cy[]={1,1,-1,-1,1};
    int i,j,pass;
    for(pass=0;pass<=6;++pass){
        // Opaque and additive layers first, masked foreground last before the depth-tested fog overlay.
        if(pass==6){
            if(c->id!=519&&c->id!=539)break;
            if(!val(C3D_ERS_TMAP_EN,0))return 0;
        }
        int bit=pass==5?64:pass?(1<<(pass-1)):0;
        if(pass&&!(c->effects&bit))continue;
        if(c->fog&&pass&&!val(C3D_ERS_FOG_EN,pass==5))return 0;
        if(!val(C3D_ERS_Z_MODE,pass&&pass!=5?C3D_EZMODE_TESTON:C3D_EZMODE_TESTON_WRITEZ)||
           !val(C3D_ERS_Z_CMP_FNC,pass&&pass!=5?C3D_EZCMP_EQUAL:C3D_EZCMP_LEQUAL)||
           !val(C3D_ERS_TMAP_TEXOP,pass==5?1:0)||
           !val(C3D_ERS_ALPHA_SRC,pass==1||pass==2?2:pass==3||pass==6?4:1)||
           !val(C3D_ERS_ALPHA_DST,pass==3||pass==6?5:pass==4?1:0))return 0;
        for(i=0;i<(pass==5?6:96);++i){
            int side=i/24,bay=(i/4)%6,panel=i%4;
            if((pass==2&&bay>=3)||(pass==3&&side)||(pass==4&&bay%3))continue;
            int material=pass==5?14+i%2:pass==4?12:pass==3?5:pass==2?13:pass==1?12:i%12;
            if(pass!=6&&!state(C3D_ERS_TMAP_SELECT,&pool[material].handle))return 0;
            float pan=step*0.003f;
            // Refine high-curvature near lighting, keeping coincident overlays split identically.
            int parts=(pass!=5&&(c->effects&16)&&bay<2)?2:1;
            for(int half=0;half<parts;++half){
            if(pass==5){
                float x=(0.13f+i*0.13f-pan)*width;
                quad(vertices,x,height*0.43f,x+width*0.11f,height*0.79f,9000,0xffffff,255,1,1);
            }else{
                quad(vertices,0,0,1,1,1,0xffffff,255,1,1);
                for(j=0;j<6;++j){
                    C3D_VTCF &v=vertices[j];v.s=(v.s+half)/parts;float u=(panel+v.s)*0.25f,d=bay+v.t;
                    float w=1/(1+0.85f*d+pan);
                    v.x=width*(0.5f+((1-u)*cx[side]+u*cx[side+1]-pan)*0.49f*w);
                    v.y=height*(0.5f+((1-u)*cy[side]+u*cy[side+1])*0.49f*w);
                    v.w=w;v.z=15000+6000*d;
                    float light=(c->effects&16)&&!pass?255-20*d-180*(u-0.5f)*(u-0.5f):pass==4?48.0f:255.0f;
                    v.r=v.g=v.b=light;v.a=pass==3?72.0f:c->fog?255-32*d:255.0f;
                    if(pass==6){v.r=32;v.g=64;v.b=192;v.a=32*d;}
                    v.s=(pass==3?1-v.s+pan:v.s)*(pass==2?4:1)*w;v.t=v.t*(pass==2?4:1)*w;
                }
            }
            if(!submit(0,6))return 0;
            }
        }
    }
    return 1;
}

