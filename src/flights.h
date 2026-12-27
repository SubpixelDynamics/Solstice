// Additional Neon Rain flights. All motion is derived from normalized trial time.
static void aim(V pos,V target,float bankAngle){
    eye=pos;
    V v=target-pos;
    angle=(float)atan2(v.x,v.z);
    float pitch=(float)atan2(v.y,sqrt(v.x*v.x+v.z*v.z));
    float cp=C(pitch),sp=S(pitch),sn=S(angle),cs=C(angle);
    F=V(sn*cp,sp,cs*cp);
    V right(cs,0,-sn),up(-sp*sn,cp,-sp*cs);
    R=right*C(bankAngle)+up*S(bankAngle);
    U=up*C(bankAngle)-right*S(bankAngle);
}
static V airway(float z){
    return V(6*S(z*.048f)+2*S(z*.093f),28+9*C(z*.043f)+4*S(z*.083f),z);
}
static void flyCamera(){
    float z=clockT*330;
    V ship=airway(z+8);
    aim(airway(z)+V(1.45f*S(z*.061f),1.4f,0),ship+V(0,1.13f,0),.19f*S(z*.048f)+.09f*S(z*.093f));
}
static void courier(float z){
    V p=airway(z);
    float bank=.49f*S(z*.048f)+.32f*S(z*.093f);
    V right(C(bank),S(bank),0),up(-S(bank),C(bank),0),axis=(airway(z+1)-airway(z-1))*.5f;
    V nose=p+axis*2.7f,tail=p-axis*1.24f,cockpit=p+up*.69f;
    for(int side=-1;side<=1;side+=2){
        V w=right*(float)side,a=p+w*.61f,b=tail+w*.51f;
        V tip=p+w*2.32f-axis*1.32f+up*.21f,fin=b+up*.89f+w*.42f-axis*.43f;
        face(9,nose,a,b,tail,0xffbd7a);
        face(1,nose,cockpit,tail,a,0x648ac0,.3f,.35f);
        face(10,a,tip,tip-axis*.35f,b,0xff7c30);
        face(9,b,fin,fin+w*.27f,b+w*.46f,0xffae43);
        tube(fin,b,.032f,0xff8628);
        tube(a,tip,.043f,0xffc357);
        tube(a,nose,.024f,0xffad32);
        tube(cockpit,b,.025f,0x32bfff);
        face(9,b,tail,cockpit,a,0xfab065);
        V vane=tip+w*.19f+up*.29f;
        tube(tip,vane,.04f,0xff4922);
        beam(tip-axis*2.75f,tip,.044f,0xff7338);
        tube(cockpit,tail,.027f,0x63ddff);
        tube(tip,b,.036f,0xff2053);
        glow(tip,.3f,.3f,0xff3066);
        V exhaust=tail+w*.48f;
        for(int j=0;j<4;j++){
            V t=exhaust-axis*(j*.35f);
            glow(t,.52f-j*.07f,.32f-j*.04f,0x087eff);
        }
        glow(exhaust,.24f,.22f,0xc7ffff);
        beam(exhaust-axis*3.7f,exhaust,.15f,0x36aaff);
        tube(exhaust-axis*1.8f,exhaust,.046f,0x6cffff);
    }
}
static void routeGate(float z,int index){
    V center=airway(z);
    int n=8+choice[GEOM]*4;
    float phase=clockT*330-z;
    if(extended)emission=reach(-phase,76,139);
    unsigned color=phase>-13?0x5affbf:0xff6326;
    float ca=1.0f,sa=0.0f;
    for(int j=0;j<n;j++){
        float b=(j+1)*2*pi/n,cb=C(b),sb=S(b);
        V x(ca,sa,0),y(cb,sb,0);
        V p=center+x*4.75f,q=center+y*4.75f;
        face(9,p,q,center+y*5.27f,center+x*5.27f,0xaf9cc4);
        tube(p,q,.087f,color);
        if((j&3)==0)glow(p,.69f,.69f,color);
        if(j%2==0)tube(center+x*5.28f,center+y*5.28f,.048f,0xffbb62);
        ca=cb;sa=sb;
    }
    for(int marker=-1;marker<=1;marker+=2){
        V p=center+V(marker*4.35f,0,0);
        unsigned light=phase>(marker>0?-14:-8)?0x40ff90:0xff5544;
        glow(p,1.12f,1.12f,light);glow(p,.41f,.41f,light);
    }
    if(index%2)wall(8,center+V(-1.5f,5,-.12f),center+V(1.5f,5,-.12f),2.5f);
    for(int s=-1;s<=1;s+=2){
        V v=center+V(s*5.f,0,0);
        slab(9,v.x,0,z,.24f,v.y,.32f);
        tube(v,v-V(0,6,0),.08f,color);
    }
}
static void skyway(){
    float z=330*clockT;
    // The skyline is beyond the last gate. A second tier backs the elevated line.
    float horizon=extended?z+59:z;
    for(int tower=-6;tower<=6;tower++){
        float h=18.f+(tower*tower*13+7)%26;
        highrise(tower*9.f,horizon+104+3*S(tower*4.f),4.5f,h,1,0xcca5dd);
    }
    wall(2,V(-75,-20,horizon+111),V(75,-20,horizon+111),44,0x765488,12,4);
    courier(z+8);
    V escort=airway(z+14);
    float sideLane=3.23f*C(z*.036f);
    taxi(escort.x+sideLane,escort.z,escort.y-.49f+.67f*S(z*.11f),1);
    for(int marker=-1;marker<=1;marker+=2){
        V p=escort+V(sideLane+marker*.84f,-.12f,-1.68f);
        beam(p-V(0,0,4),p,.09f,0xfa3288);
    }
    for(int j=0;j<20;j++){
        float d=20+j*18.f;
        if(d>z+(extended?178:85)||d<z-13)continue;
        routeGate(d,j);
        if(j%3==1)crossing(d+6,airway(d+6).y-7.1f,7.8f*fract(clockT*28));
        if(j%3==2)crossing(d+8,airway(d+8).y+5.1f,-7.8f*fract(clockT*24));
    }
    emission=1;
    for(int side=-1;side<=1;side+=2){
        for(int i=-1;i<30;i++){
            float d=i*15.f;
            if(d<z-12||(!extended&&d>z+103))continue;
            float x=side*(20.f+3*C(i*7.3f+side));
            float h=23.f+(i*19+side*11+80)%39;
            highrise(x,d,5.9f,h,i%2?1:2,0xe2b7de);
            if(choice[GEOM]&&i%3==0)highrise(x,d,3.8f,h+6,27,0xffd5a7);
            if(choice[GEOM]>1)highrise(x+side*16,d+6,7,82-h*.72f,2,0xe2a0c9);
            // Keep the tower silhouettes above the moving horizon, even
            // where trains and the back wall already hide street-level details.
            if(extended&&d>z+165)continue;
            if(extended)emission=reach(d-z,80,145);
            float k=x-side*6.05f;
            float elevation=h-12;
            wall((i+side)%3==1?24:(i+side)%3==2?1:8,V(k,elevation,d+side*5.f),V(k,elevation,d-side*5.f),10);
            if(i%2==0){
                float y=airway(d).y-8;
                slab(9,side*11.f,y,d,2,.44f,7.5f);
                tube(V(side*9.f,y,d-7.5f),V(side*9.f,y,d+7.5f),.12f,0xfc2d67);
            }
            taxi(side*10.f,d+15*fract(clockT*5),14+(i%4)*4.f,side);
            emission=1;
        }
        for(int f=0;f<7;f++){
            float d=30*fract(clockT*3+f*.17f)+z;
            V p(side*10.4f,airway(d).y+2*S(f*3.f),d);
            if(choice[REFLECT])beam(p+V(0,0,6),p,.08f,0xff804f);
        }
    }
    for(int b=0;b<(extended?23:15);b++){
        float d=(int)(z/8)*8.f+b*8;
        if(extended)emission=reach(d-z,85,142);
        for(int lane=-1;lane<=1;lane+=2){
            float x=lane*6.2f;
            V a(x,2,d),v(0,0,8);
            tube(a,a+v,.091f,lane<0?0xff3540:0xff9e22);
            if(choice[GEOM]>0){
                float u=8*fract(clockT*lane*10);
                V front(x*.68f,1,d+u);
                for(int car=-1;car<=1;car+=2){
                    V p=front+V(car*.72f,0,0);
                    beam(p+V(0,0,4),p,.32f,lane>0?0xe63742:0x29ceff);
                    glow(p,1.1f,.74f,lane>0?0xff3821:0x55cfff);
                }
            }
        }
        face(5,V(-17,0,d+8),V(17,0,d+8),V(17,0,d),V(-17,0,d),0x686390,3);
        if(choice[REFLECT])puddle(4,d,8,7,0xff7824);
    }
    emission=1;
    int n=atoi(value(PARTICLES))*2;
    for(int r=0;r<n;r++){
        float t=r*2.4f,rad=3+fract(r*.724f)*13;
        V a=eye+V(C(t)*rad,S(t)*rad,fract(r*.412f-z/42)*42);
        beam(a+V(0,0,1.9f),a,.014f,r%2?0xffab74:0x41bced);
    }
}
static void diveCamera(){
    float t=clockT,z=124*t;
    if(z<70){
        aim(V(2*S(z*.12f),5.8f+1.8f*C(z*.117f),z),V(1.5f*S((z+8)*.12f),6.4f+1.7f*C((z+8)*.117f),z+9),.08f*S(z*.17f));
    }else{
        float u=(z-70)/54,a=u*u*3.84f;
        float rad=20-11*S(u*pi*.77f);
        aim(V(1.71f*(1-u)+rad*S(a),5.2f+9*u,90-rad*C(a)),V(0,7.4f,90),-.14f*S(a));
    }
}
static void jelly(V p,float size,float t){
    float r=size*(.88f+.12f*S(t));
    int n=8+2*choice[GEOM];
    V up(0,1,0);
    int warm=p.x<0;
    unsigned c=warm?0xff719e:0x54dfff;
    float ca=1.0f,sa=0.0f;
    for(int i=0;i<n;i++){
        float a=2*pi*i/n,b=2*pi*(i+1)/n,cb=C(b),sb=S(b);
        V x=p+V(r*ca,0,r*sa),y=p+V(r*cb,0,r*sb);
        V top=p+up*(size*.83f);
        V u=x*.72f+top*.28f+up*(.32f*r);
        V v=y*.72f+top*.28f+up*(.32f*r);
        tube(x,y,.025f*size,c);
        beam(x,u,.081f*size,0xbe57fe);beam(u,top,.062f*size,0x65deff);
        face(6,u,v,y,x,warm?0x732655:0x286688);
        if(i%2==0){
            V q=x;
            for(int k=1;k<=5;k++){
                V end=x+V(S(t+k*.91f+a)*.23f,-.38f*k,C(t+k*.64f)*.16f)*size;
                tube(q,end,.019f*size,k<3?0xa64ddc:0x357bc2);q=end;
            }
        }
        ca=cb;sa=sb;
    }
    glow(p+up*(size*.27f),size*1.6f,size,warm?0xa32066:0x433cf7);
    glow(p,size*.65f,size*.51f,0x79ffff);
}
static void manta(V p,float t,float scale){
    V tip=p+V(0,.07f,-1.3f)*scale,tail=p+V(0,0,1.12f)*scale;
    for(int s=-1;s<=1;s+=2){
        V b=p+V(s*.8f,.36f*S(t),-.3f)*scale;
        V c=p+V(s*2.3f,1.1f*S(t-.83f),.63f)*scale;
        face(9,tip,b,c,tail,0x3584aa);
        tube(tip,b,.023f*scale,0x19baff);tube(b,c,.023f*scale,0x33ffe3);
        glow(p+V(.26f*s,.18f,-.9f)*scale,.16f,.16f,0xeaff8a);
    }
    beam(tail+V(.35f*S(t),-.5f,2.6f)*scale,tail,.046f*scale,0x18dfde);
}

static void relay(){
    V core(0,7.5f,90);
    for(int k=0;k<3;k++){
        float tilt=k*pi/3+clockT*4;
        V x(C(tilt),0,S(tilt)),y(0,1,0);
        float r=4.1f+k*.65f;
        int segments=16+choice[GEOM]*6;
        float a0=clockT*5,ca=C(a0),sa=S(a0);
        for(int i=0;i<segments;i++){
            float b=2*pi*(i+1)/segments+a0,cb=C(b),sb=S(b);
            V p=x*ca+y*sa,q=x*cb+y*sb;
            face(3,core+p*r,core+q*r,core+q*(r+.39f),core+p*(r+.39f),0x89baff);
            tube(core+p*r,core+q*r,.078f,k==1?0xff6724:0x1cfff5);
            if(i%4==0)glow(core+p*r,.52f,.52f,0x26dcff);
            ca=cb;sa=sb;
        }
    }
    float power=clamp((clockT-.59f)*5);
    V hub(0,.28f,90);
    for(int section=0;section<32;section++){
        float t=pi*section/16,u=t+pi/16;
        V a(C(t),0,S(t)),b(C(u),0,S(u));
        V l=hub+a*6,r=hub+b*6,down(0,-1.25f,0);
        face(9,l,r,hub+b*1.5f,hub+a*1.5f,0x447891);
        face(3,l,r,r+down,l+down);
        tube(l,r,.085f,power>.5f?0x31ffff:0xff4916);
        tube(hub+a*2,hub+b*2,.093f,0x22bcff);
        if(section%4==0){
            V lead=hub+a*7.9f;
            tube(l,lead,.073f,0xff6737);
            glow(l,1,1,0xff5332);
        }
        if(section%2==0&&power>0){
            V origin=hub+a*2;
            beam(origin,core,.26f*power,0x128aff);
        }
    }
    glow(hub,4,1.7f,0x156dec);
    if(power>0)glow(core,6*power,5*power,0x224aba);
    for(int j=0;j<12;j++){
        float a=j*pi/6;
        V p=core+V(1.32f*C(a),-2,1.32f*S(a)),q=p+V(0,4,0);
        tube(p,q,.043f,0x8fffff);
        beam(p,q,.45f,0x196599);
        if(power>0)beam(core,core+V(C(a)*5,1.3f*S(a*3+clockT*18),S(a)*5),power*.085f,0x22bed9);
    }
    glow(core,3,4,0x11acff);glow(core,1.6f,2.8f,0xaaffff);
    beam(core,core+V(0,18,0),1.18f*power,0x41eaff);
    for(int i=0;i<16;i++){
        float a=2*pi*i/16;
        V v(8*C(a),0,90+8*S(a));
        slab(3,v.x,-2,v.z,.48f,3.7f,.48f);
        glow(v+V(0,1.83f,0),1.3f,1.3f,0xff6522);
    }
}
static void trench(){
    float t=clockT;
    int i;
    for(i=-1;i<12;i++){
        float z=i*12.f;
        if(extended?!inView(V(0,10,z+6),29):fabs(eye.z-z)>59)continue;
        if(extended)emission=reach((float)fabs(eye.z-z-6),42,78);
        face(9,V(-23,-1,z),V(23,-1,z),V(23,-1,z+12),V(-23,-1,z+12),0x385c82,4,1);
        face(5,V(-24,21,z),V(24,21,z),V(24,21,z+12),V(-24,21,z+12),0x68ffff,3,1,t*.38f,t*.19f);
        if(choice[REFLECT])face(13,V(-19,-.91f,z),V(19,-.91f,z),V(19,-.91f,z+12),V(-19,-.91f,z+12),0x11b3df,4,1,t*.7f,t);
        for(int s=-1;s<=1;s+=2){
            float x=18*s+2*S(i*7.f);
            slab(9,x,-2,z,3,9+4*S(i*2.f),5,0x317997);
            if(i%2==0){
                slab(3,x,-2,z,1.54f,20,1.54f);
                tube(V(x,0,z-1.62f),V(x,18,z-1.62f),.16f,0x00dfff);
                glow(V(x,18,z),2,2,0xff6a23);
                wall(24,V(x-2,10,z-1.83f),V(x+2,10,z-1.83f),4);
            }
            int strands=4+choice[GEOM]*3;
            if(extended&&(fabs(z+6-eye.z)>54||!inView(V(s*(i>=6?16.f:9.f),1,z+6),9)))strands=0;
            for(int f=0;f<strands;f++){
                float z0=z+f*12.f/strands;
                V base(s*(6+6*fract(f*.758f+i*.615f)),-1,z0);
                if(i>=6)base.x+=s*7.f;
                float h=1.2f+fract((i*6+f)*.174f)*3;
                V cur=base;
                for(int k=1;k<=3;k++){
                    V next=base+V(.39f*k*S(z0+7*t+k*.61f),h*k/3,0);
                    V w(.12f,0,.09f);
                    face(9,cur-w,cur+w,next+w,next-w,0x37cf9d);
                    cur=next;
                }
                if(f%3==0)glow(cur,.63f,.63f,0x11ffbf);
            }
            if(s==1||i%2==0){
                V a(x*.65f,21,z),b=a+V(-8,-21,4);
                V w(3,0,0);
                face(6,b-w,b+w,a+w*.41f,a-w*.41f,0x148aa6,1,.53f,0,.01f);
            }
        }
    }
    emission=1;
    for(i=0;i<8;i++){
        float z=8+i*8.f;
        if(extended?!inView(V(0,7,z+3),12):(z<eye.z-12||z>eye.z+50))continue;
        int n=12+choice[GEOM]*4;
        V center(0,5,z);
        float ca=1.0f,sa=0.0f;
        for(int j=0;j<n;j++){
            float b=(j+1)*2*pi/n,cb=C(b),sb=S(b);
            V x(ca,sa,0),y(cb,sb,0);
            V p=center+x*5.9f,q=center+y*5.9f,w(0,0,.67f);
            face(3,p,q,center+y*6.5f,center+x*6.5f);
            face(9,p,q,q+w,p+w,0x68bace);
            tube(p,q,.065f,i%3?0x12ffd1:0xff7516);
            if(j%5==0)glow(p,1,1,0x43aaff);
            ca=cb;sa=sb;
        }
        for(int s=-1;s<=1;s+=2){
            slab(9,s*4.83f,1.4f,z+4,.65f,.32f,4);
            tube(V(s*4.2f,1.82f,z),V(s*4.2f,1.82f,z+8),.06f,0xff8514);
        }
        if(i%3==0)wall(8,V(-2,11,z),V(2,11,z),4);
    }
    for(i=0;i<16;i++){
        float z=10+i*6.5f;
        if(extended){
            emission=reach((float)fabs(z-eye.z),23,44);
            if(!emission)continue;
        }else if(fabs(z-eye.z)>26)continue;
        float x=(i%2?1.f:-1.f)*(3.6f+S(i*2.f+5*t));
        if(z>68)x*=3.7f;
        V animal(x,7+2*S(t*10+i*5.f),z);
        if(extended&&!inView(animal,4))continue;
        jelly(animal,.74f+fract(i*.617f)*.66f,i+17*t);
    }
    emission=1;
    for(i=0;i<6;i++){
        float z=23+i*14.f;
        if(extended||fabs(z-eye.z)<35)manta(V(11*S(t*8+i),11+1.2f*S(t*11+i),z),t*32+i,i%2?1.2f:1.65f);
    }
    if(extended)emission=reach(90-eye.z,48,96);
    if(extended||eye.z>10)relay();
    emission=1;
    // The shoal circles the relay in two streams, tails beating out of phase.
    if((extended||eye.z>38)&&choice[GEOM]){
        if(extended)emission=reach(90-eye.z,40,68);
        for(int fish=0;fish<20*choice[GEOM];fish++){
            float h=fract(fish*.618f),a=clockT*8+h*1.25f+(fish%2)*pi;
            float rad=6.6f+1.7f*fract(fish*.391f);
            V v(C(a),0,S(a)),dir(-S(a),0,C(a)),up(0,.074f,0);
            V p=V(0,3+9*(fish%2)+h*1.3f+.43f*S(t*21+fish),90)+v*rad;
            V tail=p-dir*.26f+v*(.084f*S(t*95+fish));
            face(9,p+dir*.32f,p+up,tail,p-up,0x6accff);
            tube(tail,p+dir*.31f,.026f,0x46fff5);
            beam(tail-dir*.16f+up,tail,.086f,0xff9d42);
            glow(p+dir*.18f,.09f,.09f,0xffda81);
        }
    }
    emission=1;
    int countB=atoi(value(PARTICLES))*2;
    for(i=0;i<countB;i++){
        float d=1+fract(i*.731f)*16;
        V p=eye+F*d+R*((fract(i*.174f)-.5f)*d*1.7f)+U*((fract(i*.879f+t*6/d)-.5f)*d*1.3f);
        float r=.016f+.041f*fract(i*.165f);
        glow(p,r,r,0x8bffff);
    }
}

