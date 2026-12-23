from scipy.io.wavfile import write
import numpy as np
from scipy.signal import butter,sosfilt
R=48000
N=R*16
t=np.arange(N)/R
rng=np.random.default_rng(152)
mix=np.zeros((N,2))
def add(signal,pan=0):
    mix[:,0]+=signal*np.sqrt(1-pan)
    mix[:,1]+=signal*np.sqrt(1+pan)
def air(a,b):
    y=sosfilt(butter(3,(a,b),btype='bandpass',fs=R,output='sos'),rng.standard_normal(N))
    return y/y.std()
def envelope(at,attack,decay):
    u=np.maximum(0,t-at)
    return (1-np.exp(-u/attack))*np.exp(-u/decay)
def ramp(a,b):
    u=np.clip((t-a)/(b-a),0,1)
    return u*u*(3-2*u)
def sine(hz):
    return np.sin(2*np.pi*np.cumsum(np.broadcast_to(hz,(N,)))/R)
def note(at,hz,vol,release,pan=0):
    a=envelope(at,.008,release)
    add(a*vol*(sine(hz)+.23*sine(hz*2.012)+.06*sine(hz*3.016)),pan)
def swish(at,width,vol,pan=0):
    g=(t-at)/width
    add(vol*(np.exp(-g*g)*air(165,720)+.45*np.exp(-(g+.375)**2*2)*air(1100,4200)),pan)
def thump(at,vol):
    add(vol*envelope(at,.002,.059)*(sine(71+120*np.exp(-np.abs(t-at)/.017))+.57*air(120,390)))
# subtle open mountain ambience
for sign in [-1,1]:
    add(.0048*air(110,555)*(.7+.25*np.sin(sign*t*1.53)),sign*.8)
# salute, footwork and shadowboxing
swish(1.04,.115,.023)
note(1.288,659.26,.043,.205,.16)
note(1.368,987.767,.031,.247,-.17)
for a in (2.59,2.84,3.627,4.193,4.796,5.41):thump(a,.046)
for i,a in enumerate([3.107,3.491,3.855,4.564]):
    swish(a-.042,.07 if i<3 else .129,.078 if i<3 else .105,.26)
    thump(a,.115 if i<3 else .151)
    swish(a+.101,.081,.017,-.26)
# floating, gently beating harmonics and a landing
swish(5.824,.222,.044)
note(5.865,329.63,.046,1.87,-.38)
note(5.884,331.3,.035,1.56,.38)
note(6.125,493.88,.031,1.3,.08)
note(6.42,739.98,.021,1.37,.37)
note(7.17,987.77,.018,1.02,-.32)
note(8.342,659.26,.02,.772,.18)
swish(9.15,.17,.048)
thump(9.446,.118)
# held note rises and gathers a brighter, faster beating overtone
u=ramp(9.53,12.52)
env=ramp(9.52,9.94)*(1-ramp(12.475,12.632))
freq=172+169*u+42*u**4
note(9.566,587.33,.033,.197)
add(env*(.022+.039*u)*(sine(freq)+.41*sine(freq*1.506)+.35*sine(freq*2.01))*(.84+.154*sine(4+14*u)),-.25)
add(env*(.023+.06*u)*(air(61,287)+.312*air(664,2210)),-.10)
add(ramp(11.59,12.48)*(1-ramp(12.54,12.78))*.086*sine(74+17*u))
# burst and sustained energy rush
thump(12.614,.36)
swish(12.66,.126,.129,.29)
add(.153*envelope(12.602,.008,.36)*air(41,233))
blast=ramp(12.601,12.71)*(1-ramp(13.974,14.537))
add(.05*blast*sine(86+5*sine(8.5))+.029*blast*sine(355+26*sine(12.76)))
for k in [-1,1]:
    add(blast*(.067*air(95,780)+.029*air(1000,3700))*(.85+.15*sine(6.2)),.28+.499*k)
swish(14.35,.206,.064)
note(14.421,659.25,.019,.436)
swish(15.266,.169,.016)
# low-level early reflection
mix[7200:]+=.114*mix[:-7200,::-1]
mix*= (ramp(0,.164)*(1-ramp(15.57,16)))[:,None]
# Cut the cues from the preview timeline, with short fades at both ends.
from pathlib import Path
from scipy.signal import resample_poly
assets=Path(__file__).resolve().parents[1]/'assets'
for name,start,end in [
    ('salute',0,2.30),('boxing',2.30,5.57),('meditate',5.45,9.55),
    ('charge',9.8,12.45),('blast',12.44,15.07)
]:
    cue=resample_poly(mix[round(start*R):round(end*R)].mean(axis=1),1,2)
    fade=np.linspace(0,1,480)
    cue[:480]*=fade
    cue[-480:]*=fade[::-1]
    write(assets/(name+'.wav'),R//2,(np.tanh(1.14*cue)*13500).astype('<i2'))
