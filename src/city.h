// Neon Rain. Positions are in metres. The camera follows the boulevard,
// swings out over the interchange and banks past the transmitter.
static void cityTravel(){
    static const float key[][6]={
        {0,2,-4,0,.10f,0},{0,2,-4,0,.10f,0},
        {-2,1.25f,4,.17f,.12f,-.03f},{-1,.87f,11,.08f,.065f,-.06f},
        {2,1.6f,18,-.20f,.24f,.04f},{2.6f,2.7f,25,-.18f,.29f,.07f},
        {0,2.2f,32,.12f,.12f,0},{-2,1.3f,40,.18f,.055f,-.05f},
        {-1,1.5f,49,.08f,.18f,-.04f},{1,3.6f,57,-.1f,.27f,.05f},
        {3,6,65,-.13f,.26f,.08f},{6,10,73,-.33f,.16f,.085f},
        {12,15,81,-.78f,-.01f,.04f},{15,19,92,-1.64f,-.22f,-.05f},
        {10,22,103,-2.5f,-.35f,-.1f},{0,24,108,-3.14f,-.33f,0},
        {0,24,108,-3.14f,-.33f,0}};
    float k=clockT*14;int i=(int)k;if(i>13)i=13;
    float v[6];for(int j=0;j<6;j++)v[j]=curve(key[i][j],key[i+1][j],key[i+2][j],key[i+3][j],k-i);
    eye=V(v[0],v[1],v[2]);angle=v[3];
    float cp=C(v[4]),sp=S(v[4]),sn=S(angle),cs=C(angle);
    F=V(sn*cp,sp,cs*cp);
    V right(cs,0,-sn),up(-sp*sn,cp,-sp*cs);
    R=right*C(v[5])+up*S(v[5]);U=up*C(v[5])-right*S(v[5]);
}
static void beam(V a,V b,float radius,unsigned col){
    V d=b-a;
    float x=R.x*d.x+R.y*d.y+R.z*d.z,y=U.x*d.x+U.y*d.y+U.z*d.z;
    float f=radius/(float)sqrt(x*x+y*y+.0001f);
    V w=(R*y-U*x)*f;
    face(26,a-w,a+w,b+w,b-w,col);
}
// Sample the bright centre of the streak texture for continuous neon tubes.
static void tube(V a,V b,float radius,unsigned col){
    V d=b-a;
    float x=R.x*d.x+R.y*d.y+R.z*d.z,y=U.x*d.x+U.y*d.y+U.z*d.z;
    V w=(R*y-U*x)*(radius/(float)sqrt(x*x+y*y+.0001f));
    face(26,a-w,a+w,b+w,b-w,col,.4f,.1f,.3f,.86f);
}
static void highrise(float x,float z,float w,float h,int mat,unsigned tint){
    if(extended&&!inView(V(x,h*.5f,z),h*.5f+1.5f*w))return;
    V a(x-w,0,z-w),b(x+w,0,z-w),c(x+w,0,z+w),d(x-w,0,z+w);
    if(eye.z<z-w)wall(mat,a,b,h,tint,1,h/14);
    if(eye.z>z+w)wall(mat,c,d,h,tint,1,h/14);
    if(eye.x<x-w)wall(mat,d,a,h,0x889ad6,1,h/14);
    if(eye.x>x+w)wall(mat,b,c,h,0xb596c2,1,h/14);
    V up(0,h,0);
    if(!mirror&&choice[GEOM]>0&&h>12&&fabs(eye.z-z)<(extended?84:58)){
        unsigned col=mat==2?0xfa255b:0x19d5ff;
        if(extended)col=dimRGB(col,reach((float)fabs(eye.z-z),52,84));
        for(int side=-1;side<=1;side+=2){
            V v=V(x+w*side,0,z+(eye.z<z?-w:w));
            if(mat==27||h>28)tube(v+V(0,h*.35f,0),v+up,.072f,col);
        }
        tube(a+up,b+up,.105f,col);tube(b+up,c+up,.105f,col);
        tube(c+up,d+up,.105f,col);tube(d+up,a+up,.105f,col);
    }
    if(eye.y>h)face(9,a+up,b+up,c+up,d+up);
}
static void puddle(float x,float z,float w,float l,unsigned col){
    float y=.028f;
    face(13,V(x-w,y,z+l),V(x+w,y,z+l),V(x+w,y,z-l),V(x-w,y,z-l),col);
}
static void avenue(int j,int side){
    float s=(float)side,x=7.8f*s,z=j*10.f-10;
    int k=(j*13+side*7+23)%4;
    static const unsigned colors[]={0x31dfff,0xff2977,0xff8a33,0xab55ff};
    unsigned col=colors[k];
    float distance=(float)fabs(z-eye.z);
    int nearBlock=distance<(extended?51:33);
    if(!mirror||choice[REFLECT]==2){
        highrise(x+4.96f*s,z,4.95f,14.f+((j*7+side*9+21)%5)*4,k&1?2:1,0xa3acd8);
        if((extended||nearBlock)&&!mirror){
            slab(9,x-s*.9f,.0f,z,1.04f,.25f,5);
            slab(9,x-s*.4f,3.6f,z,.81f,.36f,5);
        }
        V a(x-.2f*s,.24f,z+4.93f*s),b(x-.2f*s,.24f,z-4.93f*s);
        if(k==2||k==0)wall(3,a,b,3.36f,k==2?0xffdbb8:0x94b2ff,2);
        else{
            wall(9,a,b,3.36f);
            for(int si=-1;si<=1;si+=2){
                float z1=z+si*2.45f;
                wall(k==1?8:24,V(x-.25f*s,.37f,z1+1.51f*s),V(x-.25f*s,.37f,z1-1.51f*s),2.93f);
            }
        }
        if(extended)emission=reach(distance,30,51);
        if(!mirror&&nearBlock){
            for(int edge=0;edge<2;edge++){
                V start(x-s*1.26f,3.64f+edge*.25f,z-4.98f);
                tube(start,start+V(0,0,9.96f),.062f,col);
            }
            for(int l=-3;l<=3;l++){
                float lz=z+l*1.35f;
                if(k==2||k==0){
                    V c(x-s*1.18f,3.14f,lz);
                    glow(c,.70f,.80f,col);glow(c,.32f,.44f,0xff982d);
                    glow(c,.20f,.34f,0xffe666);
                    tube(c+V(0,.29f,0),c+V(0,.51f,0),.025f,0xff6a15);
                }else{
                    V b1(x-s*1.96f,.29f,lz);
                    tube(b1,b1+V(0,0,.84f),.044f,col);
                }
            }
        }
        if(nearBlock&&choice[GEOM]&&!mirror){
            float trim=extended?reach(distance,34,51):1;
            for(int r=-2;r<=2;r++)slab(9,x-.34f*s,.25f,z+r*2.43f,.17f*trim,3.35f,.095f*trim);
            for(int n=0;n<2;n++){
                float p=z+n*5-3;
                slab(9,5.87f*s,.25f,p,.059f*trim,4.58f,.059f*trim);
                slab(9,5.23f*s,4.75f,p,.72f,.13f*trim,.13f*trim);
                glow(V(4.6f*s,4.67f,p),.82f,.82f,0xff9151);
                glow(V(4.6f*s,4.67f,p),.29f,.19f,0xfffba3);
                if(choice[REFLECT])puddle(s*4.3f,p,1.5f,4,0xff8148);
            }
        }
        if(choice[GEOM]>1&&!mirror&&nearBlock&&side==1){
            for(int q=0;q<=4;q++){
                float t=q/4.f;
                V start(-7.7f,9,z+1),mid(0,-2.5f,1);
                for(int cable=0;cable<2;cable++){
                    V a1=start+V(15.4f*t,0,cable*.34f)+mid*S(pi*t);
                    float t2=t+.25f;
                    if(q<4)wall(9,a1,start+V(15.4f*t2,0,cable*.34f)+mid*S(pi*t2),.033f);
                }
            }
        }
    }
    emission=1;
    // Cantilevered, double-sided vertical neon and changing shop adverts.
    float u=k*.25f+.006f;
    V p(5.6f*s,4.3f,z-2.5f),q(7.6f*s,4.3f,z-2.5f);
    if((q.x-p.x)*F.z<0){V t=p;p=q;q=t;}
    face(4,p+V(0,7,0),q+V(0,7,0),q,p,0xffffff,.238f,.99f,u,.005f);
    if(!mirror&&nearBlock){
        if(extended)emission=reach(distance,30,51);
        glow(V(s*6.48f,7.6f,z-2.68f),1.85f,5.2f,col);
        if(choice[REFLECT])puddle(s*3.65f,z-3,3,6,col);
    }
    emission=1;
    if((j+side+1)%3==0||j==1||j==5){
        V a(7.42f*s,4.2f,z+4.8f*s),b(7.42f*s,4.2f,z-4.8f*s);
        wall((j+side+2)%4<2?8:24,a,b,9.6f);
    }
}
static void crossing(float z,float h,float offset){
    if(!mirror){
        slab(9,0,h,z,21,.64f,1.55f);
        for(int s=-1;s<=1;s+=2)slab(9,s*(city==2?13.8f:6.4f),0,z,.38f,h,.67f);
    }
    for(int j=-3;j<4;j++){
        float x=j*7.8f+offset;
        V a(x-3.82f,h+.65f,z-1),b(x+3.82f,h+.65f,z-1);
        wall(7,a,b,2.36f);
        if(!mirror){
            V up(0,2.36f,0),d(0,0,2);
            face(9,a+up,b+up,b+up+d,a+up+d);
            wall(7,b+d,a+d,2.36f);
            glow(V(x,h+.9f,z-1.12f),3.8f,.92f,0xed186a);
        }
    }
}
static void taxi(float x,float z,float y,int dir){
    float dz=dir*1.65f;
    // Bevelled body and smoked, sloped glass. Vehicles travel in both directions.
    V tail(x,y,z-dz),nose(x,y,z+dz),up(0,1,0),sideways(1,0,0);
    unsigned paint=dir>0?0xe7548b:0x2ad3fe;
    V a=tail+up*.53f,b=nose+up*.40f,c=V(x,y+.95f,z-.64f*dir),d=V(x,y+.95f,z+.47f*dir);
    face(10,a-sideways*.91f,a+sideways*.91f,tail+sideways*.74f,tail-sideways*.74f);
    face(9,b-sideways*.92f,b+sideways*.92f,nose+sideways*.78f,nose-sideways*.78f);
    face(9,c-sideways*.67f,c+sideways*.67f,d+sideways*.67f,d-sideways*.67f,paint);
    face(9,nose-sideways*.78f,nose+sideways*.78f,tail+sideways*.74f,tail-sideways*.74f,0x412b68);
    V e=V(x,y+.58f,z-dir*1.16f),f=V(x,y+.51f,z+dir*1.15f);
    face(9,a-sideways*.91f,a+sideways*.91f,e+sideways*.91f,e-sideways*.91f,paint);
    face(9,b-sideways*.92f,b+sideways*.92f,f+sideways*.91f,f-sideways*.91f,paint);
    face(7,c-sideways*.67f,c+sideways*.67f,e+sideways*.91f,e-sideways*.91f,0x39629b,1,.29f,0,.2f);
    face(7,d-sideways*.67f,d+sideways*.67f,f+sideways*.91f,f-sideways*.91f,0x37619d,1,.29f,0,.2f);
    for(int s=-1;s<2;s+=2){
        V w=sideways*(float)s;
        face(9,a+w*.91f,b+w*.92f,nose+w*.78f,tail+w*.74f,paint);
        face(7,c+w*.67f,d+w*.67f,f+w*.91f,e+w*.91f,0x5773a0,1,.29f,0,.2f);
        tube(a+w*.91f,b+w*.92f,.033f,paint);
        tube(e+w*.91f,c+w*.67f,.045f,paint);
        tube(c+w*.67f,d+w*.67f,.05f,paint);
        unsigned col=dir>0?0xff2253:0x7cdfff;
        V p=(dir>0?tail:nose)+V(s*.62f,.32f,-.06f);
        glow(p,1.08f,.66f,col);glow(p,.28f,.17f,0xfffddd);
        tube(p-w*.22f,p+w*.22f,.09f,dir>0?0xff2143:0xbfffff);
        if(dir>0)beam(p-V(0,0,2),p,.09f,col);
        if(y<2&&choice[REFLECT])puddle(p.x,p.z,1,3.2f,col);
    }
}
static void beacon(){
    highrise(0,91,3.25f,7,27,0xffffff);
    highrise(0,91,1.5f,23,27,0xffffff);
    if(mirror)return;
    // Radio mast and a pair of sweeping festival searchlights.
    for(int mast=-1;mast<=1;mast+=2){
        V root(mast*1.16f,23,91);
        tube(root,root+V(0,3.8f,0),.052f,0x57ddff);
        glow(root+V(0,3.8f,0),.52f,.52f,0xff2651);
        V start(mast*8.f,1.13f,91);
        V top=start+V(mast*(9+19*S(clockT*14)),36,6*C(clockT*14));
        V w=R*3.4f;
        face(6,top-w,top+w,start+R*.13f,start-R*.13f,0x482880,1,.5f,0,0);
        glow(start,1.4f,1.4f,0x8986ff);
    }
    int n=12+choice[GEOM]*8;
    float step=2*pi/n;
    for(int k=0;k<4;k++){
        float phase=clockT*16+k*pi*.5f;
        unsigned col=k%2?0xff286b:0x20dfff;
        float ca=1.0f,sa=0.0f,ya=14+3.4f*S(phase);
        for(int j=0;j<n;j++){
            float t2=(j+1)*step,cb=C(t2),sb=S(t2),yb=14+3.4f*S(t2+phase);
            V a(6*ca,ya,91+6*sa);
            V b(6*cb,yb,91+6*sb);
            tube(a,b,.093f,col);beam(a,b,.27f,col);
            if(!(j%4))glow(a,.86f,.86f,col);
            ca=cb;sa=sb;ya=yb;
        }
    }
    {
        int s=-1;
        beam(V(0,23,91),V(0,42,91),.6f,0x77ddff);
        glow(V(0,23,91),4,4,0x28caff);
        glow(V(0,23,91),1.2f,1.2f,0xfaffff);
        wall(8,V(3.5f*s,3,87.6f),V(-3.5f*s,3,87.6f),6);
        wall(24,V(-3.5f*s,3,94.4f),V(3.5f*s,3,94.4f),6);
    }
}

static float fract(float v){return v-(float)floor(v);}
static void metropolis(){
    for(int s=-1;s<=1;s+=2){
        for(int j=0;j<=8;j++){
            float z=j*10.f-10;
            if(extended?!inView(V(s*10.f,14,z),21):((z-eye.z)*F.z<-18||fabs(z-eye.z)>(mirror?35:86)))continue;
            avenue(j,s);
        }
        if(!mirror){
            int rows=choice[GEOM]==0?1:2;
            for(int layer=0;layer<rows;layer++){
                for(int b=0;b<=15;b++){
                    float z=b*11.f-25+layer*4;
                    if(!extended&&((z-eye.z)*F.z<-34||fabs(z-eye.z)>82))continue;
                    float h=14.f+(b*13+s*7+layer*19+17)%34;
                    float x=s*(25.f+layer*13+(b*3)%5);
                    if(extended&&!inView(V(x,h*.5f,z),h*.5f+9))continue;
                    highrise(x,z,5,h,b%2?1:2,0x9d98cb);
                    if(choice[GEOM]>0){
                        highrise(x,z,2.4f,h+3,27,0x94bacc);
                        beam(V(x,h+3,z),V(x,h+7,z),.19f,0xff3758);
                        glow(V(x,h+7,z),.7f,.7f,0xff1455);
                    }
                }
            }
        }
    }
    if(!mirror){
        // Deep backdrop below the mirrored street and the elevated plaza.
        face(9,V(-90,-36,190),V(90,-36,190),V(90,-36,-80),V(-90,-36,-80),0x554c96,6,8);
        wall(1,V(-60,-38,122),V(60,-38,122),38,0x403169,8,4);
        wall(2,V(60,-38,-24),V(-60,-38,-24),38,0x343058,8,4);
        for(int side=-1;side<=1;side+=2){
            float edge=side*6.f;
            wall(9,V(edge,0,72),V(side*26.f,0,72),.4f);
            for(int block=0;block<4;block++){
                float z=78.f+block*11;
                highrise(side*20.f,z,3.4f,5.f+block%3*1.6f,2,0x9cc4fe);
                if(choice[GEOM])slab(9,side*20.f,0,z,3.7f,.57f,4);
            }
        }
        if(extended||eye.z>4){
            int n=32+choice[GEOM]*8;
            float ca=1.0f,sa=0.0f;
            for(int j=0;j<n;j++){
                float b=2*pi*(j+1)/n,cb=C(b),sb=S(b);
                V p(9*ca,.69f,91+9*sa),q(9*cb,.69f,91+9*sb);
                V u(12*ca,.69f,91+12*sa),v(12*cb,.69f,91+12*sb);
                face(9,p,q,v,u,0x746792);
                tube(p,q,.094f,0xff3377);tube(u,v,.085f,0x44edff);
                if(j%3==0){glow(u,.9f,.9f,0x38dfff);glow(p,.92f,.92f,0xff2a69);}
                ca=cb;sa=sb;
            }
        }
        for(int end=0;end<2;end++)for(int n=-3;n<=3;n++)
            highrise(n*9.f,end?124.f:-29.f,4.2f,13.f+(n*n*7+end*6)%21,1,0x867bab);
        for(int j=-2;j<=14;j++){
            float z=j*8.f;
            if(!extended&&fabs(eye.z-z)>96)continue;
            float w=z<72?6.f:25.f;
            face(5,V(-w,0,z+8),V(w,0,z+8),V(w,0,z),V(-w,0,z),0xffffff,w==6?1.f:4.f);
        }
        for(j=0;j<=choice[GEOM];j++){
            float z=85-115*fract(clockT*1.5f+j*.37f);
            taxi(-3.67f,z,.42f,-1);
        }
        taxi(1.55f+1.2f*S(clockT*11),10+clockT*86,.47f+.1f*S(clockT*32),1);
        for(j=0;j<6;j++)
            taxi((j-2.5f)*5.4f,68+48*fract(j*.38f+clockT*1.65f),7.f+j*1.45f,1);
    }
    if(!mirror||choice[REFLECT]==2){
        if(extended||fabs(eye.z-16)<38)crossing(16,7.2f,7.8f*fract(clockT*20));
        if(extended||fabs(eye.z-45)<66)crossing(45,8,-7.8f*fract(clockT*20));
        beacon();
    }
    if(mirror)return;
    if(choice[REFLECT]&&eye.y<8){
        for(int stripe=0;stripe<(extended?10:6);stripe++){
            float z0=((float)floor(eye.z/5)+stripe)*5;
            if(extended)emission=reach(z0-eye.z,21,42)*reach(eye.y,5,8);
            for(int side=-1;side<=1;side+=2){
                float x0=side*4.9f;
                tube(V(x0,.04f,z0),V(x0,.04f,z0+1.8f),.022f,0x7feeff);
            }
        }
    }
    emission=1;
    int drops=395*atoi(value(PARTICLES))/100;
    for(int i=0;i<drops;i++){
        float z=1.1f+fract(i*.3457f)*10;
        float x=fract(i*.73421f+clockT*.8f)-.5f;
        float y=fract(i*.51873f-clockT*(4+16/z))-.5f;
        V p=eye+F*z+R*(x*1.7f*z)+U*(y*1.32f*z);
        beam(p,p+R*.022f-U*.18f,.010f,i%3?0x586c99:0x997aa7);
        if(i%3==0&&eye.y<6){
            float t=fract(i*.712f+clockT*48);
            float sx=11*(fract(i*.3921f)-.5f),sz=eye.z+fract(i*.623f)*10;
            V a(sx,.05f,sz);
            beam(a,a+V(.06f*t,.13f*t,0),.026f,0x829dd4);
        }
    }
}
