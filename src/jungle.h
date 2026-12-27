// Jade Falls. A shallow river leading to a terraced sanctuary.
static float river(float z){return z<48?2.8f*S(z*pi/24):0;}
static void jungleTravel(){
    static const float k[][6]={
        {0,3,-3,0,0,0},{0,3,-3,.23f,.04f,0},
        {2,1.1f,4,.12f,.16f,-.05f},{3,1.6f,11,-.10f,.19f,.035f},
        {2,2.5f,18,-.33f,.14f,.08f},{0,1.2f,24,-.32f,.04f,.055f},
        {-2.4f,.85f,31,-.03f,.13f,-.04f},{-2.9f,1.65f,38,.23f,.18f,-.08f},
        {-1,2.1f,45,.24f,.15f,-.05f},{2,1.1f,52,.03f,.21f,.01f},
        {5,2.7f,58,.23f,.32f,.065f},{8,5.2f,63,-.46f,.13f,.15f},
        {6.6f,6.7f,68,-.75f,.19f,.09f},{0,7.5f,69.7f,0,.17f,-.04f},
        {-7,10,66,.59f,-.06f,-.11f},{-10,15,58,.44f,-.36f,-.02f},
        {-10,15,58,.44f,-.36f,-.02f}};
    float t=clockT*14;int j=(int)t;if(j>13)j=13;
    float v[6];for(int i=0;i<6;i++)v[i]=curve(k[j][i],k[j+1][i],k[j+2][i],k[j+3][i],t-j);
    float cp=C(v[4]),sp=S(v[4]),a=v[3];
    V p(v[0],v[1],v[2]);
    aim(p,p+V(S(a)*cp,sp,C(a)*cp),v[5]);
}
static float bushAng=-1e30f,bushCos=1.0f,bushSin=0.0f;
static void bush(V p,float w,float h,unsigned tint){
    if(angle!=bushAng){bushAng=angle;bushCos=C(angle);bushSin=-S(angle);}
    V x=V(bushCos*w,0,bushSin*w),y(0,h,0);
    face(27,p-x+y,p+x+y,p+x-y,p-x-y,tint);
}
static void palm(V p,float h,int quality){
    float phase=p.x+2*p.z;
    V lean(.93f*S(phase),0,.73f*C(phase));
    V crown=p+lean+V(0,h,0);
    static int initTrunk;
    static float p6c[7],p6s[7],p4c[5],p4s[5];
    if(!initTrunk){
        int t;
        for(t=0;t<6;++t){float a=t*2*pi/6;p6c[t]=C(a);p6s[t]=S(a);}
        p6c[6]=C(5*2*pi/6+2*pi/6);p6s[6]=S(5*2*pi/6+2*pi/6);
        for(t=0;t<4;++t){float a=t*2*pi/4;p4c[t]=C(a);p4s[t]=S(a);}
        p4c[4]=C(3*2*pi/4+2*pi/4);p4s[4]=S(3*2*pi/4+2*pi/4);
        initTrunk=1;
    }
    int n=quality?6:4;
    const float *tc=quality?p6c:p4c,*ts=quality?p6s:p4s;
    for(int j=0;j<n;j++){
        V x(tc[j],0,ts[j]),y(tc[j+1],0,ts[j+1]);
        // Reject the back of the tapered trunk, including the lean.
        if(extended){
            V normal=x+y,view=eye-p;
            float t=((mirror?-eye.y:eye.y)-p.y)/h;
            if(normal.x*(view.x-lean.x*t)+normal.z*(view.z-lean.z*t)<
                (.4f-.245f*t)*(normal.x*x.x+normal.z*x.z))continue;
        }
        face(2,crown+x*.155f,crown+y*.155f,p+y*.4f,p+x*.4f,0xdbc693,1,2);
    }
    if(mirror||!quality){bush(crown,3.65f,2.5f,0x98cf90);return;}
    n=5+choice[GEOM]*2;
    for(int i=0;i<n;i++){
        float a=phase+2*pi*i/n;
        V d(C(a),0,S(a)),w(-d.z,0,d.x);
        float size=2.7f+.9f*S(i*7.1f+phase);
        V mid=crown+d*(size*.48f)+V(0,.92f,0);
        V end=crown+d*size+V(0,-.42f+1.05f*S(i*11.f)+.24f*S(clockT*16+a),0);
        unsigned color=i%2?0xffe775:0xbfe3a1;
        // Flatten each blade gradually into one quad at long range.
        if(extended){
            float bend=reach((float)fabs(eye.z-p.z),16.f+i,31.f+i);
            if(!bend){
                face(24,crown-w*.72f,crown+w*.72f,end+w*.61f,end-w*.61f,color);
                continue;
            }
            V flat=(crown+end)*.5f;
            mid=flat+(mid-flat)*bend;
            float root=.72f-.38f*bend,wide=.665f+.245f*bend;
            face(24,crown-w*root,crown+w*root,mid+w*wide,mid-w*wide,color,1,.5f);
            face(24,mid-w*wide,mid+w*wide,end+w*.61f,end-w*.61f,color,1,.5f,0,.5f);
            continue;
        }
        face(24,crown-w*.34f,crown+w*.34f,mid+w*.91f,mid-w*.91f,color,1,.5f);
        face(24,mid-w*.91f,mid+w*.91f,end+w*.61f,end-w*.61f,color,1,.5f,0,.5f);
    }
    bush(crown,.91f,.72f,0x8cc448);
}
static void taper(int mat,V p,float w,float d,float h,float t,unsigned col){
    V a=p+V(-w,0,-d),b=p+V(w,0,-d),c=p+V(w,0,d),e=p+V(-w,0,d);
    V u=p+V(-w*t,h,-d*t),v=p+V(w*t,h,-d*t),l=p+V(w*t,h,d*t),r=p+V(-w*t,h,d*t);
    face(mat,u,v,b,a,col,2,1);face(mat,v,l,c,b,0x9cbe94);face(mat,r,u,a,e,0xcdd58b);
    if(!mirror)face(mat,u,r,l,v,col,2,2);
}
static void cascade(float x,float z,float w,float h){
    int n=5+choice[GEOM]*3;
    for(int i=0;i<n;i++){
        float l=x-w+i*2*w/n,r=l+2*w/n+.14f;
        float y=h,d=z+.16f*S(i*1.87f);
        V a(l,y,d),b(r,y,d),c(r,0,d-1.65f),e(l,0,d-1.65f);
        face(8,a+V(0,.02f,3),b+V(0,.02f,3),b,a,0xbde9db,.27f,.43f,i*.13f,22-clockT*16);
        face(8,a,b,c,e,i%3?0xe3ffff:0x9fd6ef,.27f,2,i*.13f,22-clockT*(16+S(i*1.4f)));
        if(mirror)continue;
        V f(0,0,-.1f);
        face(13,a+f,b+f,c+f,e+f,0xacffff,1,3,0,31-clockT*29);
        glow(e+V(0,.43f,-.44f),2,1.55f,0xaef6ef);
        if(extended)emission=reach(z-eye.z,28,48);
        if(choice[GEOM]&&emission>0)for(int mist=0;mist<4;mist++){
            float rain=fract(clockT*22+i*.341f+mist*.278f);
            V end=e+V(.4f*S(i*16.f+mist),rain*1.4f, -rain*2.3f);
            beam(end+V(0,.17f,0),end,.053f,0xe1ffff);
            glow(end,.33f,.38f,0x89afbd);
        }
        emission=1;
        float t=fract(i*.718f+clockT*9);
        glow(e+V(t,1.6f*t,-1.2f*t),1.2f,1.2f,0x43655f);
        puddle(l,d-2.3f,1.52f,3.8f,0xb0e6e3);
    }
}
static void shrine(){
    for(int i=0;i<5;i++){
        float r=10-i*1.32f;
        taper(3,V(0,i*1.15f,82),r,r*.87f,1.16f,.945f,0xffdf99);
        slab(4,0,i*1.15f+1,82,r,.29f,r*.87f,0xffd580);
    }
    if(!mirror)for(int j=0;j<18;j++)
        slab(3,0,0,71.8f+j*.417f,2.23f,.34f*(j+1),.23f,0xffedba);
    slab(9,0,5.8f,82,4.42f,5.85f,3.6f,0xffdc99);
    wall(10,V(-2.69f,5.97f,78.27f),V(2.69f,5.97f,78.27f),5.42f);
    for(int s=-1;s<=1;s+=2){
        for(int m=0;m<4;m++){
            float span=10-m*1.32f;
            float z=82-span*.87f;
            if(!mirror){
                bush(V(s*(span-1),m*1.15f+1.45f,z),1.86f,1.22f,0x80aa42);
                bush(V(s*(span-2.4f),m*1.15f+1.22f,z-.2f),1.36f,.82f,0xbbcd3b);
            }
        }
        slab(4,s*3.54f,5.75f,78.33f,.76f,5.9f,.62f);
        for(int k=0;k<3;k++){
            float z=67+k*4.f;
            if(k==0&&s>0)continue;
            float x=s*4.f;
            slab(3,x,0,z,.59f,2.55f,.62f);
            slab(7,x,2.4f,z,.79f,.61f,.79f);
            if(!mirror){
                glow(V(x,3.21f,z),1.05f,1.14f,0xff8a18);
                glow(V(x,3.29f,z),.32f,.65f+.12f*S(clockT*98+k),0xffff45);
            }
        }
        if(!mirror){
            V eyeLight(s*1.07f,8.9f,78.11f);
            glow(eyeLight,.72f,.61f,0xfd910c);glow(eyeLight,.23f,.2f,0xffef68);
        }
    }
    slab(7,0,11.37f,82,5.14f,.82f,4.3f);
    taper(3,V(0,12.18f,82),4.63f,3.85f,2.1f,.36f,0xffd87a);
    if(!mirror){
        for(int strand=0;strand<12;strand++){
            float x=-4.4f+strand*.79f;
            float l=fract(strand*.376f)*1.74f+.39f;
            V p(x,12,77.42f);
            bush(p,.72f,.61f,0x8abf43);
            if(fabs(x)>2.3f){
                wall(2,p-V(0,l,0),p+V(.055f,-l,0),l);
                bush(p-V(0,l,0),.34f,l*.63f,0x739d51);
            }
        }
        for(int g=0;g<32;g++){
            float a=2*pi*g/32+clockT*1.45f,b=a+.193f;
            V axis(0,16.75f,82),u(C(a),S(a),0),v(C(b),S(b),0);
            face(7,axis+u*2.3f,axis+v*2.3f,axis+v*2.87f,axis+u*2.87f,0xffcb43);
            tube(axis+u*2.3f,axis+v*2.3f,.054f,0xffb622);
            if(g%2==0)beam(axis+u*4,axis+u*2.86f,.23f,0xffc345);
        }
        glow(V(0,16.75f,81.92f),4.1f,4.1f,0xffc348);
        glow(V(0,16.75f,81.9f),1.57f,1.57f,0xffffa0);
    }
}
static void bridge(float z){
    float x=river(z);
    for(int s=-1;s<=1;s+=2){
        slab(9,x+5.5f*s,0,z,.86f,8,1);
        slab(7,x+5.5f*s,6.3f,z,1.2f,1.1f,1.3f);
        if(!mirror)bush(V(x+5.1f*s,7.94f,z),2.8f,2.3f,0xc7e378);
    }
    slab(4,x,6.5f,z,7,.93f,1.13f);
    if(mirror)return;
    for(int post=-1;post<=1;post+=2){
        wall(10,V(x+5.5f*post-1,4.1f,z-1.16f),V(x+5.5f*post+1,4.1f,z-1.16f),2.06f);
        glow(V(x+5.5f*post,5.7f,z-1.21f),.77f,.58f,0xf77b29);
    }
    for(int i=0;i<26;i++){
        float px=x+i*.49f-6.1f;
        float l=.3f+fract(i*.723f)*1.6f;
        if(i%3==0)bush(V(px,7.58f,z-.71f),1.6f,1.25f,0xb7d756);
        wall(2,V(px,6.52f-l,z-1.19f),V(px+.047f,6.52f-l,z-1.19f),l);
        if(i%2==0)bush(V(px,6.52f-l,z-1.19f),.18f,.53f,0xc7ee63);
    }
}
static void macaw(V p,float t,float scale){
    V tip=p+V(0,.17f,.51f)*scale,base=p-V(0,.07f,.31f)*scale;
    for(int s=-1;s<=1;s+=2){
        V v(s*scale,0,0);
        V a=p+v*.46f+V(0,S(t)*.32f,.12f)*scale;
        V b=p+v*1.11f+V(0,S(t-.83f)*.78f,-.2f)*scale;
        V trailing(0,0,-.36f*scale);
        V knee=a+trailing;
        face(3,tip,a,knee,base,0xff310a);
        V gold=a+(b-a)*.38f;
        face(3,a,gold,gold+trailing,knee,0xffd826);
        face(8,gold,b,b+trailing*.17f,gold+trailing,0x298fff);
        tube(a,gold,.045f*scale,0xffa007);
        tube(tip,a,.041f*scale,0xf43308);
        face(3,p+v*.12f,base,base+trailing*1.48f+v*.12f,base+v*.087f,0xff2c09);
        beam(base+trailing*1.48f+v*.1f,base,.05f*scale,0x2b93ff);
        tube(tip,base,.095f*scale,0xdf1d09);
    }
}
static void lotus(V p,float size,int petals){
    static int initLotus;
    static float lax[8],laz[8],lbx[8],lbz[8],llift[8];
    if(!initLotus){
        for(int k=0;k<8;++k){
            float a=k*pi*.25f,b=a+.79f;
            lax[k]=C(a);laz[k]=S(a);lbx[k]=C(b);lbz[k]=S(b);llift[k]=.29f+.17f*S(k*8.f);
        }
        initLotus=1;
    }
    V up(0,1,0);
    for(int i=0;i<8;i++){
        V x(lax[i],.044f,laz[i]),y(lbx[i],.044f,lbz[i]);
        if(i!=2)face(3,p,p+x*size,p+y*size,p,0x62b748);
        if(petals){
            V tip=p+(x*.36f+up*llift[i])*size;
            V mid=(p+tip)*.5f,w(-x.z*.091f*size,0,x.x*.091f*size);
            face(3,p,mid+w,tip,mid-w,0xff4dae);
            tube(mid,tip,.046f*size,0xff3984);
        }
    }
    float r=extended?.52f*size:.29f;
    if(petals)glow(p+up*(size*.26f),r,r,0xff9b18);
}
static void jungleBackdrop(){
    for(int n=0;n<12;n++){
        float x=n*7.4f-40;
        float h=14.5f+6*S(n*5.f);
        taper(1,V(x,0,99),9,8,h,.48f,0x80af82);
        bush(V(x,h,98),7,4.7f,0x9dbd5f);
        bush(V(x+3,h-3,94),6.2f,5.2f,0x749266);
        palm(V(x,h,97),4+S(n*8.f),0);
    }
    for(int side=-1;side<=1;side+=2){
        float x=side*9.f;
        taper(1,V(x,0,86),5,4,13,.63f,0x80c066);
        bush(V(x,12.6f,84),4.3f,3.52f,0xddea65);
        palm(V(x,12.7f,84),4.3f,1);
        for(int j=0;j<4;j++){
            V a(side*(10.3f+2.6f*j),0,73+.5f*C(j*7.f));
            taper(1,a,1.9f,1.73f,1.2f+.71f*S((float)j),.61f,0x749686);
            bush(a+V(0,.59f,0),1.42f,.85f,0x97b443);
        }
    }
}
static void jungle(){
    int s,j;
    float t=clockT;
    if(!mirror){
        face(1,V(-60,-28,-30),V(60,-28,-30),V(60,-28,126),V(-60,-28,126),0x3b898c,5,5);
        for(j=-2;j<13;j++){
            float z=j*8.f;
            if(extended?!inView(V(0,0,z+4),24):z<eye.z-18)continue;
            face(5,V(-23,0,z),V(23,0,z),V(23,0,z+8),V(-23,0,z+8),0xb6ffff,5,1,t*.2f,t*.31f);
            face(13,V(-14,.014f,z),V(14,.014f,z),V(14,.014f,z+8),V(-14,.014f,z+8),0x69a19d,3,1,-t*.43f,t*.51f);
        }
    }
    int full=!mirror||choice[REFLECT]==2;
    if(full)for(s=-1;s<=1;s+=2){
        for(j=-1;j<16;j++){
            float z=j*6.f;
            if(!extended&&(z<eye.z-14||z>eye.z+(mirror?24:51)))continue;
            float c=river(z),x=c+s*(z<48?5.8f+1.3f*S(j*8.7f+s):16.f);
            if(extended&&!inView(V(x+s*5,9,z),17))continue;
            float distance=(float)fabs(z-eye.z);
            float h=6.5f+3*S(j*1.25f+s);
            taper(1,V(x+s*3.6f,-.2f,z),4.4f,4,2.9f,.6f,0xbebf73);
            if(!mirror){
                taper(1,V(x+s*8.8f,0,z),5.8f,4.5f,12+6*C(j*7.f),.56f,0x94c594);
                bush(V(x+4*s,h+2,z),5.9f,4.7f,0x93c594);
                bush(V(x+8*s,h+7,z+2),6,5,0xb2da82);
            }
            if(!mirror&&z<47&&(extended||distance<23)){
                V crown(x+2*s,h+4.1f,z);
                bush(crown,5.8f,3.9f,0x90bd79);
                bush(crown+V(-s*3.f,1.6f,1),4.6f,2.7f,0xa4c557);
                if(choice[GEOM]>0&&(!extended||distance<32)){
                    for(int cluster=0;cluster<3;cluster++){
                        float dz=z+cluster*1.88f;
                        V p(river(dz)+s*(3.5f+.83f*S(dz*9)),.052f,dz);
                        float size=extended?reach((float)fabs(dz-eye.z),18,30):1;
                        if(size>0&&(!extended||inView(p,1)))lotus(p,(.46f+.19f*S(dz*2))*size,cluster==1);
                    }
                }
            }
            if(z<75){
                if(!extended||inView(V(x,h*.5f,z),h*.5f+5))
                    palm(V(x,.02f,z),h+1,!mirror&&(extended||distance<24));
                if(!mirror){
                    bush(V(x,.91f,z),2.25f,1.87f,0x9dd865);
                    bush(V(x+2*s,2,z+2.8f),3.1f,2.1f,0xc7e990);
                    if(choice[GEOM]>0&&distance<(extended?38:16)){
                        float size=extended?reach(distance,21,38):1;
                        emission=size;
                        for(int k=0;k<4;k++){
                            float d=z+k*1.38f;
                            V a(x-1.25f*s,.072f,d),b=a+V(-.68f*s,1.1f+.5f*S(d),.37f);
                            V w(.44f*size,0,.17f*size);
                            face(24,b-w,b+w,a+w,a-w,0xfff963);
                            if(k%2==0)glow(b,.19f,.21f,0xff5318);
                        }
                        emission=1;
                    }
                }
            }
        }
    }
    if(extended||eye.z<38)bridge(22);
    if(extended||eye.z<57)bridge(44);
    if(!mirror&&(extended||eye.z>22))jungleBackdrop();
    if(extended||eye.z>6){
        for(s=-1;s<=1;s+=2){
            float x=s*13.8f;
            taper(1,V(x,0,83),7.5f,6,15,.79f,0x999451);
            cascade(x,76.35f,4.4f,14.95f);
            if(!mirror){
                bush(V(x,15.7f,80),7.7f,3.7f,0xffec90);
                palm(V(x+s*2,14.7f,80),6.1f,1);
                palm(V(x-s*3,14.7f,80),4.65f,1);
            }
        }
        shrine();
    }
    if(mirror)return;
    for(int k=0;k<12;k++){
        float z0=k*6.9f+5;
        if(extended){
            emission=reach((float)fabs(z0-eye.z),24,48);
            if(emission<=0)continue;
        }else if(z0<eye.z-5||z0>eye.z+29)continue;
        V a(river(z0)-5,1,z0),b=a+V(13,17,4),w(1.9f,0,0);
        face(6,a-w,a+w,b+w*.33f,b-w*.33f,0x765723,1,.49f,0,0);
        V shift(.73f,0,0);
        face(6,a+shift-w*.24f,a+shift+w*.24f,b+shift+w*.1f,b+shift-w*.1f,0x433715,1,.49f,0,0);
        glow(a,3,1.5f,0x423517);
    }
    emission=1;
    for(j=0;j<5;j++){
        float a=clockT*11+j*.63f;
        V p(4.8f*S(a)+river(eye.z+10),3.02f+1.14f*S(a*1.47f)+clamp((t-.55f)*4)*7,13+j*1.25f+t*71);
        macaw(p,t*127+j,1.03f-.085f*j);
    }
    int n=atoi(value(PARTICLES));
    for(j=0;j<n;j++){
        float z=fract(.5241f*j+t*.081f)*95;
        V p(river(z)+5.4f*S(j*71.f+t*2),.6f+4*fract(j*.177f)+.36f*S(t*17+j),z);
        float r=.046f+.08f*fract(j*.951f);
        if(fabs(z-eye.z)<(extended?25:15))glow(p,r,r,extended?dimRGB(0xffed62,reach((float)fabs(z-eye.z),14,25)):0xffed62);
    }
}


