"""Small replacement texture sets for the two additional Neon Rain flights."""
from city import *
import re
sizes,vq,rgb565=[[int(x) for x in s.split(',')] for s in re.findall(r'=\{([0-9,]+)',(D/'src/bank.h').read_text())]
def artwork(i,deep):
 im=Image.new('RGB',(512,512))
 d=ImageDraw.Draw(im)
 def text(y,s,h,col):
  d.text((256,y),s,font=ImageFont.truetype('C:/Windows/Fonts/impact.ttf',h),fill=col,anchor='mm')
 def lit():
  a=np.array(im,dtype=float)
  return rgb(a+.65*np.asarray(im.filter(ImageFilter.GaussianBlur(8)))+.35*np.asarray(im.filter(ImageFilter.GaussianBlur(18))))
 if i==11:
  text(119,'S  O  L  S  T  I  C  E',38,cyan if deep else gold)
  text(236,'LOW TIDE' if deep else 'SKYLINE',113,milk)
  text(352,'R E L A Y    /    0 9' if deep else 'E X P R E S S',45,cyan if deep else pink)
  return lit()
 if i==0:
  if deep:
   v=Y+.06*np.sin(25*X+Y*12)
   rays=(.7+.3*np.sin(90*X+16*Y)+.17*np.cos(210*X+44*Y))*np.exp(-v*5)
   return rgb([2,9,34]+rays[:,:,None]*[45,255,290]+np.exp(-Y*3)[:,:,None]*[0,119,172])
  grad=np.stack([np.interp(Y,[0,.23,.42,.56,.66,1],c) for c in [[9,42,210,255,247,50],[6,16,42,138,78,13],[45,100,113,75,64,65]]],axis=-1)
  for k in (9,19,36,70):
   grad+=cv2.resize(rng.normal(0,7,(k,k//4)),(512,512),interpolation=cv2.INTER_CUBIC)[:,:,None]
  return rgb(grad)
 if i==8:
  im.paste(ink,(0,0,512,512))
  c=cyan if deep else gold
  d.rounded_rectangle((12,12,500,500),35,outline=c,width=9)
  if deep:
   text(190,'09',260,cyan)
   text(382,'ABYSSAL',84,milk)
   text(459,'R E L A Y     S T A T I O N',24,cyan)
  else:
   for x in (105,212,319):
    d.line([(x,55),(x+93,154),(x,253)],gold,35)
   text(350,'EXPRESS',100,milk)
   text(443,'L I N E    /    0 7',36,pink)
  return lit()
 if i==5:
  # Refracted highlights at the water surface.
  p=X*2*np.pi;q=Y*2*np.pi
  f=np.sin(p*4+np.sin(q*5))+np.cos(q*6+np.sin(p*3))+.45*np.cos(p*7+q*8)
  return rgb([2,24,55]+np.exp(-abs(f)*4)[:,:,None]*[30,159,158])
 if i==3:
  im.paste('#102641',(0,0,512,512))
  for y in range(0,512,128):
   d.rectangle((3,y+4,508,y+119),fill='#285070',outline='#557894',width=5)
   for x in range(32,505,55):d.ellipse((x,y+17,x+11,y+28),fill='#011128')
   d.rectangle((45,y+37,452,y+98),fill=ink)
   for x in range(51,412,58):
    d.polygon([(x,y+93),(x+28,y+42),(x+59,y+42),(x+31,y+93)],'#ff8727')
  return im
 if i==24:
  im.paste('#121637',(0,0,512,512))
  for i in range(7):
   d.ellipse((27+i*11,27+i*11,485-i*11,485-i*11),outline=cyan if i%2 else '#156687',width=3)
  for i in range(48):
   a=i*np.pi/24
   d.line([(256+186*np.cos(a),256+186*np.sin(a)),(256+211*np.cos(a),256+211*np.sin(a))],milk,6)
  text(222,'O2',138,cyan);text(352,'D E P T H',42,gold)
  return lit()
def build():
 header=''
 for mode,slots in [('SKY',[0,8,11]),('DEEP',[0,3,5,8,11,24])]:
  data=bytearray((D/'assets/CITY.DAT').read_bytes())
  patch=bytearray()
  for i in slots:
   im=artwork(i,mode=='DEEP')
   levels=[];raw=bytearray();packed=bytearray()
   while True:
    a=np.asarray(im);aligned(raw,pack(a));n=len(a)
    if n==1:a=np.tile(a,(2,2,1))
    levels.append(a.reshape(-1,2,len(a)//2,2,3).transpose(0,2,1,3,4).reshape(-1,12))
    if n==1:break
    im=im.resize((n//2,n//2),Image.Resampling.BOX)
   samples=np.concatenate(levels).astype('f')
   _,labels,book=cv2.kmeans(samples,256,None,(cv2.TERM_CRITERIA_MAX_ITER,9,0),1,cv2.KMEANS_PP_CENTERS)
   packed.extend(pack(book.round().reshape(-1,3)))
   pos=0
   for level in levels:
    aligned(packed,labels[pos:pos+len(level)].astype('u1').tobytes());pos+=len(level)
   for offsets,buf in [(vq,packed),(rgb565,raw)]:
    assert offsets[i+1]-offsets[i]==len(buf)
    data[offsets[i]:offsets[i+1]]=buf
    patch.extend(buf)
   print(mode,i,len(patch),flush=True)
  (D/'assets'/(mode+'.DAT')).write_bytes(patch)
  h=2166136261
  for v in data:h=((h^v)*16777619)&0xffffffff
  header+='static const int '+mode+'slots[]={'+','.join(map(str,slots))+',-1};\n#define '+mode+'HASH '+str(h)+'u\n'
 (D/'src/flighthash.h').write_text(header)
if __name__=='__main__':build()
