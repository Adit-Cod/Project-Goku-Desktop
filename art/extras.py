"""Generate a low-amplitude rising three-note chime and the Windows icon."""
from PIL import Image
import math
import struct
import wave

import subprocess

# Use the red-haired charging pose, rendered by the native software renderer.
raw = subprocess.check_output(['dist/demo','540','106'])
image = Image.frombytes('RGBa',(540,540),raw[4:],'raw','BGRa').convert('RGBA')
icon = image.crop((194,109,346,261))
icon.save('assets/goku.ico', sizes=[(n,n) for n in [16,24,32,48,64,128]])
with wave.open('assets/chime.wav','wb') as out:
    out.setparams((1,2,44100,0,'NONE',''))
    for i in range(26460):
        t=i/44100
        sample=0
        for start,hz in [(0,523.25),(.085,784),(.145,1046.5)]:
            u=t-start
            if u>0:
                sample+=math.sin(math.tau*hz*u)*min(1,u*100)*math.exp(-11*u)
        out.writeframesraw(struct.pack('<h',int(1700*sample*min(1,(.6-t)*30))))
