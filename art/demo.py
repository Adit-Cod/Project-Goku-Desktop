"""Render a simulated desktop and cursor using the native animation timeline."""
from PIL import Image, ImageDraw, ImageFilter
import subprocess, math, random, wave, array
import numpy as np

random.seed(42)
W,H=1280,720
def gradient(stops):
    y=np.arange(H)
    return np.repeat(np.array([np.interp(y,[n for n,c in stops],[c[i] for n,c in stops]) for i in range(3)]).T[:,None,:],W,1)
bg=gradient([(0,(17,19,55)),(210,(65,58,126)),(370,(208,102,131)),(517,(255,171,112)),(718,(27,37,73))])
y,x=np.ogrid[:H,:W]
r=np.hypot(x-915,y-368)
bg+=np.exp(-r[:,:,None]/197)*np.array([142,63,5])
bg=Image.fromarray(np.clip(bg,0,255).astype('uint8'))
d=ImageDraw.Draw(bg,'RGBA')
for _ in range(360):
    x,y=random.randrange(W),random.randrange(320)
    a=random.randint(50,180)*(350-y)//350
    d.ellipse((x,y,x+1,y+1),fill=(255,245,224,a))
for x,y in [(155,135),(503,69),(1160,165),(750,247)]:
    for i in range(8):
        d.line((x,y-i,x,y+i),fill=(255,251,247,70-i*8))
        d.line((x-i,y,x+i,y),fill=(255,251,247,70-i*8))
d.ellipse((835,288,995,448),fill='#ffedbe')
for _ in range(48):
    x,y=random.randrange(W),random.randrange(310,438)
    d.polygon([(x-110,y+2),(x+25,y-random.randint(2,7)),(x+150,y+1)],(255,199,155,49))
def ridge(knots,noise,color):
    points=[]
    for (x,y),(u,v) in zip(knots,knots[1:]):
        for j in range(x,u,4):
            points.append((j,y+(j-x)/(u-x)*(v-y)+random.uniform(-noise,noise)))
    d.polygon(points+[(W,knots[-1][1]),(W,H),(0,H)],color)
ridge([(0,361),(210,313),(485,415),(700,361),(800,406),(850,393),(980,432),(1180,319),(1280,346)],4,'#ac597e')
ridge([(0,305),(130,370),(235,336),(276,321),(404,208),(452,202),(512,263),(530,268),(626,363),(840,447),(985,467),(1150,357),(1280,290)],3,'#59427c')
d.polygon([(276,321),(404,208),(452,202),(512,263),(530,268),(626,363),(820,442),(600,383),(502,306),(531,356),(452,256),(435,269),(421,241),(366,292),(379,253)],'#ac668d')
d.polygon([(349,255),(404,208),(452,202),(512,263),(530,268),(562,307),(505,268),(483,249),(502,285),(449,227),(452,247),(431,229),(409,257),(417,233),(376,271),(398,239)],'#ffa684')
d.polygon([(349,255),(404,208),(437,210),(415,219),(409,234),(400,228),(371,256),(382,241)],'#f6bad0')
ridge([(0,367),(220,452),(344,386),(520,456),(672,406),(776,446),(908,502),(1080,435),(1280,345)],3,'#453970')
ridge([(0,394),(194,441),(344,491),(531,470),(761,517),(932,519),(1127,461),(1280,396)],2,'#302857')
lake=bg.crop((0,286,W,520)).transpose(Image.Transpose.FLIP_TOP_BOTTOM).filter(ImageFilter.GaussianBlur(2))
bg.paste(lake,(0,520))
for i in range(730):
    x,y=random.randrange(W),random.randrange(520,H)
    d.line((x,y,x+random.randrange(8,138),y),(36,29,78,random.randrange(22,125)),random.randrange(1,4))
for i in range(105):
    x,y=random.gauss(915,25),random.randrange(531,H)
    d.line((x-15,y,x+15,y),(255,178,123,random.randrange(20,150)),2)
for x in range(0,W,4):
    k=abs(x-680)/680
    ground=640-int(k**3*142)+random.randint(-4,4)
    col='#141632'
    d.rectangle((x,ground,x+4,720),col)
    if random.random()<.35:
        h=int(random.uniform(18,145)*k**1.6)
        for j in range(5):
            b=ground-h+j*h*.17
            w=(.055+j*.024)*h
            d.polygon([(x,b),(x-w,b+.38*h),(x+w,b+.38*h)],col)
d.rectangle((0,669,W,720),'#0c0e22')
d.line((0,669,W,669),'#393454')
for i,c in enumerate(['#68bafb','#ffbf63','#76dfcb','#c1a6ff','#ef9273']):
    x=540+i*50
    if i==0:
        for j in range(4):
            a=x+j%2*12;b=683+j//2*12
            d.rectangle((a,b,a+9,b+9),c)
    elif i==1:
        d.rounded_rectangle((x,684,x+11,693),2,c)
        d.rounded_rectangle((x,687,x+23,704),3,c)
    elif i==2:d.ellipse((x,683,x+21,704),outline=c,width=6)
    else:d.rounded_rectangle((x,683,x+21,704),6,fill=c)
# Compositing only: 3D pixels and positions come from the Windows renderer.
import struct
size=122
frames=subprocess.check_output(['dist/demo',str(size)])
length=4+size*size*4
assert len(frames)==840*length
def center(i):
    return struct.unpack_from('<i',frames,i*length)[0]
chime=wave.open('assets/chime.wav')
samples=array.array('h',chime.readframes(chime.getnframes()))
audio=array.array('h',[0])*(14*44100)
clicks=[90,240,390]
for i in clicks:
    start=i*735
    audio[start:start+len(samples)]=samples
with wave.open('dist/demo.wav','wb') as out:
    out.setparams((1,2,44100,0,'NONE',''))
    out.writeframes(audio.tobytes())
ff=subprocess.Popen(['ffmpeg','-loglevel','error','-y','-f','rawvideo','-pix_fmt','rgb24','-s','1280x720','-r','60','-i','-','-i','dist/demo.wav','-c:v','libx264','-crf','16','-preset','veryfast','-pix_fmt','yuv420p','-c:a','aac','-movflags','+faststart','dist/Goku3D-demo.mp4'],stdin=subprocess.PIPE)
for i in range(840):
    x=center(i)
    frame=bg.copy()
    pixels=frames[i*length+4:(i+1)*length]
    tile=Image.frombytes('RGBa',(size,size),pixels,'raw','BGRa').convert('RGBA')
    frame.paste(tile,(x-size//2,550),tile)
    draw=ImageDraw.Draw(frame,'RGBA')
    for click in clicks:
        t=i-click
        if -30<=t<26:
            cx=center(click)+7
            cy=610
            if t>=0:
                radius=10+t*1.65
                draw.ellipse((cx-radius,cy-radius,cx+radius,cy+radius),outline=(255,255,255,245-t*9),width=2)
            cx+=int(115*(t/30)**2)
            cy+=int(180*(t/30)**2)
            draw.polygon([(cx+u,cy+v) for u,v in [(0,0),(19,17),(11,17),(16,27),(11,29),(6,19),(0,25)]],'white','black')
    if i==132:frame.save('dist/Goku3D-demo.png')
    ff.stdin.write(frame.tobytes())
ff.stdin.close()
assert ff.wait()==0
