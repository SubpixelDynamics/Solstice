"""Paint and pack the Jade Falls texture set. Run from the Solstice root.
Requires NumPy, SciPy, OpenCV and Pillow. Normal builds use the packed bank.
"""
from city import pack, aligned, rgb, texture, X, Y, D, cv2, np, Image, ImageDraw, ImageFont, ImageFilter
from scipy.spatial import cKDTree
import random, math
rng=np.random.default_rng(370)
random.seed(370)
cv2.setNumThreads(1)
def noise(w,h=None):
 a=rng.normal(size=(h or w,w))
 return cv2.resize(a,(512,512),interpolation=cv2.INTER_CUBIC)
def cloud():
 return sum(noise(k)/(k/4)**.43 for k in (4,8,16,32,64,128,256,512))
def paint(i):
 im=Image.new('RGB',(512,512))
 d=ImageDraw.Draw(im)
 def ellipse(x,y,w,h,c):d.ellipse((x-w,y-h,x+w,y+h),fill=c)
 def blade(x,y,dx,dy,width,col):
  length=math.hypot(dx,dy)
  nx=-dy*width/length;ny=dx*width/length
  points=[(x,y),(x+.36*dx+nx,y+.36*dy+ny),(x+.73*dx+nx*.6,y+.73*dy+ny*.6),(x+dx,y+dy),(x+.68*dx-nx*.5,y+.68*dy-ny*.5),(x+.26*dx-nx*.69,y+.26*dy-ny*.69)]
  d.polygon(points,col)
  d.polygon([points[j] for j in [0,3,4,5]],tuple(int(c*.62) for c in col))
  if width>6:d.line([points[0],points[3]],(187,202,82),2)
 if i==0:
  a=np.stack([np.interp(Y,[0,.28,.51,.64,1],c) for c in [[17,54,255,249,36],[72,170,223,191,105],[109,197,146,92,86]]],axis=2)
  a+=np.maximum(0,noise(9,32)+noise(24,61)*.58)[:,:,None]*[51,41,30]
  for j in range(4):
   skyline=.52+j*.042+noise(19,1)*.034+noise(59,1)*.009+noise(182,1)*.004
   a[Y>skyline]=[[196,177,97],[111,149,97],[58,115,82],[26,77,66]][j]
  return rgb(a)
 if i in (1,2,3,9):
  f=cloud()
  grain=noise(220,15)*14+noise(512)*9+f*21
  g=noise(42,9)
  if i==2:
   grain+=g*28+noise(125,8)*16
   a=[99,63,38]+grain[:,:,None]*[1,.81,.52]
  elif i==1:
   grain+=np.floor(g*2.8)*8
   a=[88,98,73]+grain[:,:,None]*[.85,.86,.8]
  else:
   a=[176,146,94]+grain[:,:,None]*[.89,.78,.61]
   m=64 if i==9 else 128
   y=np.arange(512)[:,None]+noise(38)*1.1
   x=np.arange(512)[None,:]+(y//m)*m+noise(36)*1.4
   edge=np.minimum(y%m,x%(2*m))
   a[edge<6]*=.48;a[edge<3]*=.43;a[(edge>=6)&(edge<9)]+=33
  moss=cloud()+.36*noise(144)
  mask=moss>(-.74 if i==1 else .95 if i==2 else .65 if i==9 else 1.5)
  a[mask]=([56,107,33]+grain[:,:,None]*[.72,.78,.41])[mask]
  return rgb(a)
 if i in (4,7,10):
  dark='#123932';bronze='#a15f26';gold='#ffc457';sea='#19cfac';stone='#808450'
  d.rectangle((0,0,511,511),fill=dark)
  def line(p,c=gold,w=9):
   d.line([(x+4,y+6) for x,y in p],'#041d1e',w+9,joint='curve')
   d.line(p,bronze,w+5,joint='curve');d.line(p,c,w,joint='curve')
  for m in [10,31,478,499]:line([(0,m),(511,m)],gold if m in (10,499) else sea,7)
  if i!=10:
   for j in range(2):
    x=j*256
    for y in [54,350]:
     line([(x+6,y+100),(x+6,y),(x+132,y),(x+132,y+68),(x+52,y+68),(x+52,y+37),(x+92,y+37)],stone if i==4 else gold,16)
     line([(x+146,y+100),(x+244,y+2)],gold,21)
    line([(x,254),(x+128,167),(x+256,254),(x+128,342),(x,254)],gold,21)
    ellipse(x+128,254,46,42,bronze);ellipse(x+128,254,31,30,sea)
    ellipse(x+120,245,10,11,'#d4ffcc')
  else:
   for j in range(9):
    a=j*math.pi/8
    line([(256+int(145*math.cos(a)),245-int(145*math.sin(a))),(256+int(221*math.cos(a)),245-int(196*math.sin(a)))],sea,19)
   for sign in [-1,1]:
    def side(p,c,w):line([(256+sign*x,y) for x,y in p],c,w)
    side([(180,439),(214,369),(214,253),(152,296),(133,346),(145,432)],stone,24)
    side([(10,179),(92,142),(178,154),(212,94),(144,103),(88,133)],gold,27)
    side([(49,234),(151,201),(125,252),(72,263),(49,234)],sea,25)
    ellipse(256+sign*99,230,14,29,dark)
    side([(20,160),(20,274),(109,312),(104,382),(13,382)],gold,22)
    side([(45,382),(73,384),(53,449),(45,382)],'#fff3ab',12)
   ellipse(256,311,59,34,bronze);ellipse(256,300,48,23,dark)
   line([(256,327),(256,379)],gold,11)
  return rgb(np.asarray(im)*(1+cloud()[:,:,None]*.11)+noise(512)[:,:,None]*5)
 if i==5:
  g=noise(20,260)*.55+noise(5,62)
  ripples=np.maximum(g-1.12,0)**2
  return rgb([8,90,82]+g[:,:,None]*[5,15,13]+ripples[:,:,None]*[55,83,68]+cloud()[:,:,None]*[2,11,10])
 if i==8:
  v=noise(88,4)+noise(260,24)*.43+noise(16,3)*.7
  return rgb([114,192,186]+v[:,:,None]*[49,37,28]+((Y**6)*89)[:,:,None])
 if i==11:
  for y,label,pt,c in [(108,'S  O  L  S  T  I  C  E',33,'#b2ffd4'),(239,'JADE FALLS',90,'#ffe391'),(373,'T H E    L O S T    S U N',26,'#ffedc9')]:
   d.text((256,y),label,font=ImageFont.truetype('C:/Windows/Fonts/impact.ttf',pt),fill=c,anchor='mm')
  d.line([(45,322),(468,322)],'#f59932',3)
  return rgb(np.asarray(im)+.6*np.asarray(im.filter(ImageFilter.GaussianBlur(9))))
 if i==23:
  # Branch clusters on a transparent field.
  for k in range(130):
   a=random.random()*6.283;r=math.sqrt(random.random())*180
   x=256+r*math.cos(a);y=256+r*.91*math.sin(a)
   d.line([(256,262),(x,y)],(42,53,23),5)
   for j in range(32):
    col=random.choice([(80,153,39),(164,196,48),(24,99,46),(56,112,20),(115,159,40)])
    l=random.uniform(10,45);b=random.random()*6.283
    blade(x+random.uniform(-23,23),y+random.uniform(-23,23),math.cos(b)*l,math.sin(b)*l,random.uniform(5,14),col)
  return im
 if i==24:
  for j in range(44):
   y=27+10*j
   for s in [-1,1]:
    l=(196*math.sin(math.pi*(j+3)/50)**.72)*random.uniform(.8,1.12)
    blade(256,y,l*s,-12+y*.16,random.uniform(7,14),random.choice([(157,206,50),(67,152,22),(45,113,43),(113,178,53)]))
  d.line([(256,12),(256,501)],'#95a42e',8)
  return im
 if i==25:
  a=np.clip(noise(11,220)-.38,0,1)*np.sin(Y*np.pi)*np.sin(X*np.pi)
  return rgb(a[:,:,None]*[213,249,224])
 if i==14:
  # Fine bark grain, centred on the neutral colour of the detail pass.
  g=np.random.default_rng(278).normal(128,21,(512,512))
  g+=cv2.resize(np.random.default_rng(114).normal(0,17,(40,256)),(512,512))
  return rgb(g[:,:,None]*np.ones(3))
 if i==13 or 15<=i<=22:
  a=(cloud()*.53+noise(20)*.21)
  return rgb([116,121,108]+np.tanh(a)[:,:,None]*[56,43,29])
 return texture(i)

def generate():
 vq=bytearray();raw=bytearray()
 for i in range(27):
  im=paint(i)
  if i in (6,7,9,12,14,26):im=im.resize((256,256),Image.Resampling.LANCZOS)
  levels=[]
  while True:
   a=np.array(im);n=len(a)
   if i in (23,24):a[a[:,:,1]<38]=0
   aligned(raw,pack(a))
   if n==1:a=np.tile(a,(2,2,1))
   levels.append(a.reshape(-1,2,len(a)//2,2,3).transpose(0,2,1,3,4).reshape(-1,12))
   if n==1:break
   im=im.resize((n//2,n//2),Image.Resampling.BOX)
  samples=np.concatenate(levels).astype('f')
  cv2.setRNGSeed(230+i)
  train=samples[::6]
  _,_,book=cv2.kmeans(train,256,None,(cv2.TERM_CRITERIA_MAX_ITER,9,0),1,cv2.KMEANS_PP_CENTERS)
  book=book.round().reshape(-1,3)
  if i in (23,24):book[book[:,1]<38]=0
  labels=cKDTree(book.reshape(256,12)).query(samples)[1].astype('u1')
  vq.extend(pack(book))
  pos=0
  for level in levels:
   aligned(vq,labels[pos:pos+len(level)].tobytes());pos+=len(level)
  print(i,len(vq),flush=True)
 bank=vq+raw
 assert len(bank)==17750664
 h=2166136261
 for b in bank:h=((h^b)*16777619)&0xffffffff
 (D/'assets/JUNGLE.DAT').write_bytes(bank)
 (D/'src/junglehash.h').write_text('#define JUNGLEHASH %du\n'%h)
if __name__=='__main__':generate()

