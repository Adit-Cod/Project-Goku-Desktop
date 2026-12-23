"""Procedural 3D geometry for the adult desktop runner."""
import numpy as np
from math import *
from functools import lru_cache
from scipy.interpolate import CubicSpline
v=lambda *a: np.array(a,dtype=float)
unit=lambda a:a/np.linalg.norm(a)
def rot(axis,a):
    m=np.eye(3); i,j=(axis+1)%3,(axis+2)%3
    m[i,i]=m[j,j]=cos(a);m[i,j]=-sin(a);m[j,i]=sin(a)
    return m
X=lambda a:rot(0,a)
Y=lambda a:rot(1,a)
Z=lambda a:rot(2,a)
def align(b):
    z=unit(b);x=unit(np.cross(v(0,1,0) if abs(z[0])>.93 else v(1,0,0),z))
    return np.stack([x,np.cross(z,x),z],1)
def ease(x):
    x=min(max(x,0),1)
    return x*x*(3-2*x)
def mix(a,b,t):return a*(1-t)+b*t
@lru_cache(None)
def color(hex):
    return np.array(list(bytes.fromhex(hex)))/255.
skin='ffb57a'; shadow='ce623e'; orange='f15b1c'; deep='ae3017'; navy='0e1b3a'; blue='173567'; cyan='39a5ff'; black='130d22'; white='fff7df'; butter='ffd349'; red='d82a2d'
@lru_cache(None)
def indices(n,m):
    i=np.arange((n-1)*m)
    j=i+1-(i%m==m-1)*m
    return np.stack([i,j,i+m,j,j+m,i+m],1).ravel()
class Model:
 def __init__(s):s.parts=[]
 def mesh(s,p,c,flat=0,norm=None):
    n,m,_=p.shape
    if norm is None:
        u=np.roll(p,-1,1)-np.roll(p,1,1)
        d=p[np.minimum(np.arange(n)+1,n-1)]-p[np.maximum(np.arange(n)-1,0)]
        norm=np.cross(u,d)
        norm/=np.maximum(np.linalg.norm(norm,axis=2,keepdims=True),1e-9)
    verts=np.empty((n*m,10),'f')
    verts[:,:3]=p.reshape(-1,3);verts[:,3:6]=norm.reshape(-1,3)
    verts[:,6:9]=color(c);verts[:,9]=flat
    s.parts.append((verts, indices(n,m)))
 def loft(s,p,M,rings,c,flat=0,n=14):
    a=np.arange(n)*tau/n
    h,w,b,x,y=np.array([list(r)+[0]*(5-len(r)) for r in rings]).T[:,:,None]
    p0=np.stack([x+w*np.cos(a),y+b*np.sin(a),h+0*a],2)
    s.mesh(p0@M.T+p,c,flat)
 def oval(s,p,r,c,M=np.eye(3),flat=0,n=12):
    a=np.linspace(-1.569,1.569,n//2+1)
    s.loft(p,M,zip(np.sin(a)*r[2],np.cos(a)*r[0],np.cos(a)*r[1]),c,flat,n)
 def tube(s,a,b,r,c,flat=0):
    a,b=np.array(a),np.array(b)
    s.loft(a,align(b-a),[(0,r,r),(np.linalg.norm(b-a),r,r)],c,flat,6)
 def band(s,a,b,r,c):
    a,b=np.array(a),np.array(b)
    s.loft(a,align(b-a),[(0,.001,.001),(.008,r,r),(np.linalg.norm(b-a)-.008,r,r),(np.linalg.norm(b-a),.001,.001)],c)
 def spike(s,a,b,d,r,c,aspect=.76,n=9,flat=0):
    a,b,d=map(np.array,(a,b,d))
    m=align(d-a)
    u=np.linspace(0,.998,7)[:,None]
    p=a*(1-u)**2+2*b*u*(1-u)+d*u*u
    rr=r*(1-u)**1.13*(1+1.17*u)
    ang=np.arange(n)*tau/n
    shape=m[:,0]*np.cos(ang[:,None])+m[:,1]*np.sin(ang[:,None])*aspect
    s.mesh(p[:,None,:]+rr[:,None,:]*shape,c,flat)
 def submit(s,p=np.zeros(3),M=np.eye(3)):
    verts=np.concatenate([part[0] for part in s.parts])
    offset=0
    faces=[]
    for points, idx in s.parts:
        faces.append(idx+offset)
        offset+=len(points)
    verts[:,:3]=verts[:,:3]@M.T+p
    verts[:,3:6]=verts[:,3:6]@M.T
    world.append((verts,np.concatenate(faces)))

# Local head coordinates. Artwork follows the curved cheek and brow surfaces.
@lru_cache(None)
def head(gold,yell,shut=0,smile=False):
 h=Model()
 hair='ffba0d' if gold else 'a40932'
 hilite='ffe842' if gold else 'e71a41'
 low='ef7310' if gold else '490e29'
 rings=[(-.765,.01,.01,0,-.295),(-.728,.14,.21,0,-.26),(-.633,.279,.343,0,-.18),(-.482,.462,.49,0,-.1),(-.32,.555,.58,0,-.046),(-.16,.622,.646,0,-.005),(.01,.64,.652),(.20,.636,.632),(.4,.54,.53),(.6,.32,.32),(.66,.01,.01)]
 h.loft(v(0,0,0),np.eye(3),rings,skin,n=40)
 rz,rx,ry,_,dy=np.array([list(q)+[0]*(5-len(q)) for q in rings]).T
 def face(x,z,o):
    return v(x,np.interp(z,rz,dy)-np.interp(z,rz,ry)*sqrt(max(0,1-(x/np.interp(z,rz,rx))**2))-o,z)
 def patch(points,c,offset=.01):
    # Subdivide into a fan on the skin
    pts=np.array(points)
    center=pts.mean(0)
    edge=np.concatenate([np.linspace(a,b,4,endpoint=False) for a,b in zip(pts,np.roll(pts,-1,0))])
    q=np.linspace(center,edge,4);x,z=q[:,:,0],q[:,:,1]
    y=np.interp(z,rz,dy)-np.interp(z,rz,ry)*np.sqrt(np.maximum(0,1-(x/np.interp(z,rz,rx))**2))-offset
    h.mesh(np.stack([x,y,z],2),c,1)
 for k in [-1,1]:
    h.oval((.621*k,.003,-.20),(.142,.11,.212),skin,Y(k*.54))
    h.oval((.657*k,-.084,-.18),(.082,.035,.124),shadow,Y(k*.54))
    h.oval((.65*k,-.113,-.215),(.056,.022,.059),skin)
    if shut==2 or (shut==1 and k==-1):
        patch([(k*x,z) for x,z in [(.074,-.144),(.26,-.18),(.463,-.127),(.278,-.215),(.18,-.207)]],black,.023)
        patch([(k*x,z) for x,z in [(.075,-.074),(.24,.014),(.49,.036),(.35,-.003),(.1,-.107)]],black,.019)
    else:
        patch([(k*x,z) for x,z in [(.036,-.157),(.491,.053),(.484,-.117),(.429,-.192),(.126,-.218),(.074,-.199)]],black)
        patch([(k*x,z) for x,z in [(.071,-.171),(.456,.006),(.45,-.12),(.408,-.169),(.13,-.202)]],'fffdf7',.017)
        px=.191*k
        h.oval(face(px,-.151,.023),(.053,.016,.066),black,Z(k*.27),1)
        h.oval(face(px,-.151,.029),(.045,.019,.059),'00bdb4' if gold else '890729',Z(k*.27),1)
        h.oval(face(px-.012,-.121,.05),(.014,.007,.016),white,flat=1)
        brow=[(.022,-.095),(.286,.045),(.545,.162),(.455,.013),(.056,-.184)]
        patch([(k*x,z) for x,z in brow],black,.052)
        if gold:patch([(k*x,z) for x,z in [(.046,-.106),(.305,.035),(.487,.1),(.44,.036),(.063,-.15)]],hair,.056)
    for a,b in [((.28,-.27),(.415,-.252)),((.363,-.282),(.412,-.274)),((.025,-.113),(.015,-.047))]:
        h.tube(face(a[0]*k,a[1],.014),face(b[0]*k,b[1],.014),.008,shadow,1)
    for x,z,dx,dz in [(.32,-.338,.118,.04),(.348,-.381,.088,.05),(.38,-.40,.053,.037),(.20,-.268,.23,.038),(.14,.028,-.068,.078)]:
        h.tube(face(k*x,z,.012),face(k*(x+dx),z+dz,.012),.009,black,1)
 h.spike([0,-.62,-.206],[0,-.693,-.316],[.014,-.753,-.391],.061,skin)
 patch([(-.061,-.377),(.004,-.416),(.044,-.393)],'823326',.026)
 if yell:
    patch([(-.206,-.524),(-.123,-.453),(.118,-.453),(.206,-.524),(.105,-.664),(-.093,-.664)],black,.018)
    patch([(-.173,-.505),(-.117,-.474),(.102,-.474),(.158,-.505),(.116,-.527),(-.113,-.527)],white,.027)
    patch([(-.095,-.643),(-.052,-.59),(.069,-.59),(.094,-.643)],'f55d66',.028)
 elif smile:
    patch([(-.21,-.471),(-.07,-.51),(.092,-.507),(.198,-.466),(.122,-.564),(.023,-.603),(-.109,-.575)],black,.019)
    patch([(-.178,-.489),(-.061,-.523),(.111,-.514),(.163,-.491),(.108,-.553),(.023,-.579),(-.083,-.552)],white,.026)
 else:
    patch([(-.172,-.525),(-.071,-.495),(.082,-.495),(.173,-.525),(.071,-.518),(-.064,-.518)],black,.018)
    patch([(-.061,-.569),(.065,-.565),(.016,-.583)],shadow,.013)
 h.oval((0,.088,.257),(.763,.746,.685),hair,n=22)
 for k in [-1,1]:
    h.spike([k*.55,-.187,.32],[k*.663,-.28,.03],[k*.55,-.327,-.215],.184,low)
    h.spike([k*.36,.31,-.056],[k*.62,.48,-.425],[k*.828,.6,-.493],.233,low)
    for j in range(3):
        h.spike([k*.3,.36,.25+j*.14],[k*.46,.83,.14+j*.35],[k*(.60-.12*j),1.38-.124*j,-.16+.63*j+gold*.32],.34,hair)
 if not gold:
    spikes=[
    ((-.33,.12,.24),(-.772,.23,.15),(-1.252,.256,.202),.315),
    ((-.28,.14,.45),(-.85,.192,.70),(-1.54,.248,.476),.339),
    ((-.18,.12,.561),(-.473,.20,1.09),(-1.147,.224,1.568),.378),
    ((.04,.108,.54),(.04,.22,1.086),(.158,.199,1.581),.298),
    ((.23,.09,.501),(.64,.21,1.035),(1.36,.226,1.061),.335),
    ((.36,.16,.293),(.945,.267,.475),(1.379,.33,.328),.324),
    ((.36,.21,.027),(.71,.278,-.087),(1.091,.369,-.154),.225)]
 else:
    spikes=[]
    for k in [-1,1]:
        for j in range(3):
            spikes.append(((k*(.42-j*.143),.13,.15+j*.169),(k*(.90-j*.18),.234,.26+j*.44),(k*(1.374-j*.251),.22+.15*j,.648+.474*j),.27+.041*j))
    spikes+=[((.0,.0,.45),(-.133,-.035,1.14),(.172,.14,2.038),.412),((-.24,-.185,.452),(-.465,-.32,.85),(-.516,-.20,1.33),.258)]
 for j,(a,b,c,r) in enumerate(spikes):
    h.spike(a,b,c,r,hair if j%3 else hilite,n=12)
 # tapered foreground bangs
 if gold:
    h.spike([.031,-.364,.435],[.42,-.858,.599],[.231,-.794,-.125],.226,hilite)
    h.spike([-.024,-.438,.42],[-.334,-.72,.377],[-.491,-.53,.025],.176,hair)
    for k in [-1,1]:
        h.spike([k*.34,-.33,.331],[k*.64,-.43,.366],[k*.906,-.364,.91],.19,hilite)
 else:
    h.spike([-.106,-.421,.381],[-.418,-.777,.356],[-.55,-.546,-.064],.209,hair)
    h.spike([.045,-.422,.41],[.41,-.794,.451],[.571,-.596,-.035],.246,hair)
    h.spike([.11,-.468,.50],[-.161,-.832,.313],[.016,-.783,-.226],.24,hair)
 return h
@lru_cache(None)
def torso():
 b=Model()
 shirt='16305a'
 folds='102040'
 b.loft(v(0,0,0),np.eye(3),[(-.21,.127,.159),(-.14,.342,.246),(.06,.379,.253),(.24,.314,.218),(.45,.338,.226),(.653,.423,.26),(.88,.543,.316),(.951,.585,.341),(1.157,.629,.344),(1.315,.55,.273),(1.397,.355,.201),(1.441,.205,.171)],shirt)
 # Neck and angled trapezius, pectorals under fabric
 b.loft(v(0,0,0),np.eye(3),[(1.207,.386,.237),(1.367,.344,.207),(1.489,.207,.174),(1.769,.18,.176)],skin)
 for k in [-1,1]:
    b.oval((k*.303,.035,1.307),(.362,.229,.151),shirt,Y(k*.369))
    # Flatten the front of the pec and square off the undercut.
    b.loft(v(k*.253,-.15,1.06),Y(-k*.12),[
        (-.191,.06,.074),(-.16,.205,.163),(-.122,.253,.202),
        (-.052,.279,.218),(.121,.266,.196),(.19,.18,.143),(.217,.06,.05)],shirt)
    b.oval((k*.512,.0,1.234),(.204,.294,.192),shirt)
    b.spike([k*.447,-.186,1.245],[k*.41,-.283,1.308],[k*.021,-.337,1.131],.063,blue,.58)
    b.spike([k*.528,-.122,1.023],[k*.312,-.328,.822],[k*.017,-.322,.912],.071,folds,.62)
    b.spike([k*.405,-.114,.734],[k*.322,-.239,.594],[k*.063,-.247,.478],.057,folds)
    b.spike([k*.303,-.109,.471],[k*.227,-.244,.361],[k*.066,-.229,.304],.048,folds)
    b.spike([k*.142,-.118,1.539],[k*.12,-.208,1.395],[k*.017,-.282,1.27],.041,'ce6845')
    a=np.arange(42)*tau/42
    wav=.03*np.cos(3*a)+.066*np.sin(16*a)+.053*(np.arange(42)%3==0)
    # Ragged cap sleeve wraps each deltoid
    strip=[]
    for x,w,z in [(.404,.264,1.21),(.506,.294,1.204),(.596,.279,1.188),(.692,.235,1.179)]:
        tip=(x>.65)
        strip.append(np.stack([k*(x+(wav if tip else a*0)),w*np.cos(a),z+w*np.sin(a)],1))
    b.mesh(np.array(strip),shirt)
 b.loft(v(0,0,0),np.eye(3),[(-.298,.1,.073),(-.267,.241,.162),(-.173,.366,.248),(-.014,.403,.269),(.059,.336,.247)],orange)
 # Layered sash and jagged remnant of gi
 b.loft(v(0,0,0),np.eye(3),[(-.057,.352,.236),(.066,.377,.256),(.199,.339,.242),(.263,.348,.251),(.32,.315,.218)],orange)
 b.loft(v(0,0,0),np.eye(3),[(.015,.368,.259),(.05,.386,.266),(.136,.366,.26),(.158,.378,.27),(.221,.363,.252)],navy)
 b.oval([0,-.273,.119],[.123,.081,.099],blue)
 for i in range(19):
    a=i*tau/19
    p=v(.318*cos(a),.232*sin(a),.25)
    b.spike(p,p+v(.041*cos(a),.051*sin(a),.028),p+v(.124*cos(a),.103*sin(a),.083*sin(41*i)),.067,orange,.6)
 b.spike([-.286,-.355,1.145],[-.204,-.397,1.049],[-.158,-.356,1.031],.038,skin,.36)
 return b
@lru_cache(None)
def shoe(k):
 b=Model()
 b.loft(v(0,0,0),np.eye(3),[(-.135,.184,.186),(.07,.16,.156),(.293,.201,.181),(.38,.186,.164)],navy)
 for z,col,r in [(.308,butter,.2),(.066,red,.185),(.014,red,.18)]:
    b.loft(v(0,0,0),np.eye(3),[(z,r,r*.95),(z+.042,r,r*.95)],col)
 b.loft(v(0,0,0),np.eye(3),[(-.218,.023,.05,0,-.11),(-.21,.186,.357,0,-.133),(-.156,.19,.367,0,-.133),(-.066,.19,.34,0,-.116),(.022,.161,.21,0,-.036),(.099,.133,.153)],blue)
 b.loft(v(0,0,0),np.eye(3),[(-.216,.188,.364,0,-.135),(-.176,.197,.378,0,-.135)],butter)
 b.tube([.083*k,-.154,.31],[.063*k,-.175,.076],.021,butter)
 b.tube([.062*k,-.215,.02],[.055*k,-.466,-.112],.02,butter)
 b.oval([k*.16,-.082,.038],[.061,.076,.06],red)
 return b
@lru_cache(None)
def hand(k):
 b=Model()
 b.oval((0,0,.061),(.185,.172,.181),skin)
 for j in range(4):
    b.oval((k*.091,(j-1.5)*.079,.138-.011*abs(j-1)),(.108,.056,.102),skin)
 b.oval((k*-.016,-.146,.095),(.121,.093,.091),skin,Y(-.42*k))
 return b
# Body mechanics. Ground-contact phase occupies 32% of each stride.
cycle=CubicSpline(np.linspace(0,1,13),[
 [-.669,.22,0],[-.339,.216,0],[.0,.216,0],[.34,.223,.07],[.664,.373,.501],[1.012,.62,.958],
 [1.163,1.015,1.351],[.748,1.291,1.46],[.028,1.133,1.06],[-.679,.824,.589],[-1.05,.563,.242],[-1.0,.373,-.089],[-.669,.22,0]],bc_type='periodic')
def leg(bm,k,center,knee,foot):
    bm.oval(knee,[.256,.265,.267],orange)
    axis=unit(knee-center)
    lat=unit(np.cross(axis,v(0,1,0)))*k
    front=unit(np.cross(axis,lat))*k
    # Angular folds in the loose trouser legs
    for q in range(3):
        loc=center+(knee-center)*(.695+q*.104)
        bm.spike(loc+lat*.274,loc+lat*.328+front*.068,loc+lat*(.387-q*.028)-axis*(.062-q*.055),.072,orange)
    bm.spike(center+lat*.205+front*.153,center+lat*.237+front*.223,center+axis*.44+lat*.182+front*.216,.04,deep)
    bm.spike(knee-axis*.147+front*.261,knee-axis*.104+front*.342,knee+lat*.244+front*.195,.031,deep)
    for j,(a,b) in enumerate([(center,knee),(knee,foot)]):
        m=align(b-a); L=np.linalg.norm(a-b)
        if not j:
            rings=[(-.182,.166),(-.096,.26),(.053,.272),(.373,.29),(.651,.287),(.789,.32),(.832,.26),(.947,.299),(1.036,.23),(1.148,.095),(1.176,.001)]
        else:
            rings=[(-.19,.001),(-.171,.166),(-.072,.24),(.018,.298),(.095,.267),(.169,.302),(.292,.272),(.347,.218),(.417,.26),(.523,.231),(.581,.156),(.697,.138)]
        bm.loft(a,m,[(r*L,w,w*.942) for r,w in rings],orange)
        if j:
            bm.band(a+(b-a)*.489,b,.16,navy)

def arm(bm,k,shoulder,elbow,direct):
    m=align(elbow-shoulder)
    axis=unit(elbow-shoulder)
    forward=unit(v(0,-1,0)-axis*np.dot(axis,v(0,-1,0)))
    outside=unit(np.cross(forward,axis))*k
    bm.oval(shoulder+axis*.082,(.235,.231,.268),skin,m)
    bm.oval(shoulder+axis*.342,(.179,.187,.324),skin,m)
    bm.oval(shoulder+axis*.417+forward*.089,(.166,.151,.242),skin,m)
    bm.oval(shoulder+axis*.349-forward*.091,(.155,.145,.259),skin,m)
    bm.oval(elbow,[.134]*3,skin)
    for j in range(3):
        p=shoulder+axis*(.264+.024*j)+forward*.153+outside*.142
        bm.tube(p,p+axis*.044-forward*.056+outside*.022,.007,shadow)
    m=align(direct)
    bm.loft(elbow,m,[(.0,.115,.113),(.112,.172,.157),(.214,.18,.171),(.298,.167,.149),(.481,.113,.109),(.644,.108,.112)],skin)
    bm.oval(elbow+direct*.214+outside*.046,(.141,.139,.211),skin,m)
    bm.band(elbow+direct*.438,elbow+direct*.642,.148,navy)
    bm.band(elbow+direct*.469,elbow+direct*.497,.152,blue)

def draw(action,phase):
 global world
 world=[]
 if action in timelines:
    return special(action,phase)
 stop=float(action not in ('run','sprint'))
 coil=ease(phase) if action=='brace' else 1-ease(phase*3) if action=='burst' else 0
 gold=action in ('sprint','burst','release')
 cry=action=='burst'
 charge=float(gold)*stop*(1-coil)
 t=phase*tau/9
 stretch=sin(pi*phase)**2 if action=='stretch' else 0
 push=action=='pushup'
 rise=.5+.5*cos(tau*phase)
 wave=sin(tau*phase+.58)
 lean=mix(.366+.042*cos(phase*4*pi),.187+.255*coil-.22*charge,stop)
 hip=v(0,0,mix(2.019-.123*cos((phase-.152)*4*pi),1.839-.272*coil+.025*sin(t*9),stop))
 if push:
    # The plank turns about the toes; the hands stay planted below the shoulders.
    lean=pi/2-(.091+.224*rise)
    hip=v(0,.265,.265+1.98*cos(lean))
 M=X(lean)@Z(-.356*wave*(1-stop))
 torso().submit(hip,M)
 bm=Model()
 for k in [-1,1]:
    u=(phase+(k==1)*.5)%1
    y,z,pitch=cycle(u)
    center=hip+v(k*.193,0,0)
    foot=mix(v(k*.195,y*1.232,.204+(z-.216)*1.25),v(k*1.03,-.104,.20),stop)
    if push:
        foot=center+v(0,1.957*sin(lean),-1.957*cos(lean))
    delta=foot-center
    guide=v(k*stop*.931,-1,0) if not push else v(0,0,-1)
    bend=unit(guide-unit(delta)*np.dot(guide,unit(delta)))
    knee=center+.5*delta+bend*sqrt(max(.002,.994**2-np.dot(delta,delta)/4))
    leg(bm,k,center,knee,foot)
    shoeAngle=.15 if push else pitch*(1-stop)
    shoe(k).submit(foot,Z(k*.39*stop*(not push))@X(shoeAngle)@np.diag([.85,.96,.936]))
    shoulder=hip+M@v(.592*k,0,1.194)
    swing=-cos(u*tau+.544)
    ang=mix(1.023*swing-.303,-.177+.806*coil,stop)
    spread=mix(.24,.437-.363*coil+.119*charge,stop)
    if action=='stretch':
        spread=.24+2.62*stretch
        ang=-.23+.12*stretch
    elbow=shoulder+Y(-k*spread)@X(-ang)@v(0,0,-.737)
    if push:
        wrist=v(.607*k,-.894,.201)
        w=wrist-shoulder
        side=v(.42*k,1,0)
        elbow=shoulder+w*.5+unit(side-unit(w)*np.dot(unit(w),side))*sqrt(max(.001,.734**2-np.dot(w,w)*.25))
    reach=mix(1.24+1.132*swing,1.872+.048*charge+.61*coil,stop)
    direct=unit(v(mix(-.176,.566-1.24*coil,stop)*k,-sin(reach),-cos(reach)))
    if action=='stretch':
        direct=unit(v(k*(.12-.32*stretch),-.43,-.8+1.8*stretch))
    if push:direct=unit(wrist-elbow)
    arm(bm,k,shoulder,elbow,direct)
    hand(k).submit(wrist if push else elbow+direct*.704,align(direct)*.88)
    p=hip+M@v(.067*k,-.337,.14)
    p=mix(hip+M@v(k*.34,.106,.112),p,stop)
    if not push:bm.spike(p,p+v(.086*k,.384*(1-stop)-.09*stop,-.196),p+v(.266*k,(.97+.144*k)*(1-stop)-.316*stop,mix(.126*sin(phase*4*pi+k),-.873,stop)),.116,navy,.56)
 bm.submit()
 P=hip+X(lean)@v(0,-.094,1.91)
 tilt=1.05-.12*rise if push else .045+.293*coil-.125*charge+.019*sin(t*9)-stretch*.23
 head(gold,cry).submit(P,X(tilt)@Z(.106*(1-stop))@np.diag([.466,.484,.52]))
 return combine()

def combine():
 offsets=np.cumsum([0]+[len(part[0]) for part in world])
 return np.concatenate([part[0] for part in world]),np.concatenate([f+off for (_,f),off in zip(world,offsets)])

def capsule(m,a,b,r,c):
    a,b=np.array(a),np.array(b)
    m.tube(a,b,r,c)
    m.oval(a,[r]*3,c,n=7)
    m.oval(b,[r]*3,c,n=7)

def palm(m,center,tips,out,k,grip=.0,peace=False):
    z=unit(tips)
    y=unit(out-np.dot(out,z)*z)
    x=unit(np.cross(y,z))*k
    m.oval(center+z*.045,(.145,.073,.161),skin,np.stack([x,y,z],1))
    for j in range(4):
        base=center+x*(.099-j*.066)+z*.14
        curled=peace and j>1
        l=[.196,.223,.193,.152][j]
        f=unit(z+x*(1.4-j)*(.29 if not peace else .12))
        middle=base+l*.57*(y if curled else f)
        tip=middle+l*.43*(-z if curled else unit(f+y*grip))
        capsule(m,base,middle,.036,skin)
        capsule(m,middle,tip,.03,skin)
    capsule(m,center+x*.095,center+x*.185+y*.045+z*.102,.053,skin)

def pulse(t,a,b,c,d):
    return ease((t-a)/(b-a))*(1-ease((t-c)/(d-c)))

def joint(a,b,pole,length):
    d=b-a
    p=unit(pole-unit(d)*np.dot(unit(d),pole))
    return (a+b)*.5+p*sqrt(max(.00025,length**2-np.dot(d,d)*.25))


# Each interval has constant mesh topology. Look is sampled by pointer
# direction, the rest by elapsed time within the original motion study.
timelines = {
    'look': (0, .85), 'salute': (.85, 2.29), 'box': (2.3,5.57),
    'meditate': (5.45,9.55), 'gather': (9.14,12.435),
    'fire': (12.435,14.21), 'recover': (14.21,15.47)
}

def special(action,phase):
 t=mix(*timelines[action],phase)
 def P(*args):return pulse(t,*args)
 look=float(action=='look')
 salute=P(.84,1.25,1.86,2.32)
 fight=P(2.22,2.72,5.18,5.76)
 jab=P(2.97,3.124,3.155,3.39)+P(3.73,3.867,3.92,4.15)
 cross=P(3.31,3.50,3.54,3.76)
 upper=P(4.29,4.59,4.72,5.09)
 duck=P(4.005,4.24,4.32,4.62)
 meditate=P(5.66,6.49,8.65,9.41)
 lift=P(5.53,6.19,8.95,9.57)
 tuck=P(5.90,6.61,8.65,9.29)
 squat=P(5.22,5.56,5.57,5.91)
 prep=P(9.12,9.96,14.47,15.58)
 charge=P(9.48,12.4,12.43,12.74)
 reach=P(12.455,12.72,14.27,15.18)
 flare=P(12.40,12.56,14.14,14.73)
 gold=action in ("fire","recover")
 cry=action=="fire"
 breath=sin(3.5*t)
 sway=sin(1.8*t)
 bounce=fight*sin((t-2.45)*tau*2.3)
 land=P(9.26,9.56,9.57,9.82)
 recoil=P(12.67,12.83,12.87,13.15)
 lean=.043+.153*fight+.132*(cross+jab)+.31*duck-.13*upper+.22*prep+.048*charge+.142*reach-.145*recoil+.262*squat+.15*land
 tilt=.04*sway+.087*salute+.036*fight-.105*prep+.081*reach
 twist=.068*sway-.087*salute-.12*fight+.68*jab-.42*cross+.56*upper-.98*prep+1.045*reach
 hip=v(.07*sway*(1-lift)-.096*salute-.172*charge+.082*reach,.045*breath-.139*(jab+cross)-.243*reach+.213*recoil,2.025+.026*breath-.153*fight+.092*bounce-.293*duck+.127*upper-.445*squat-.642*lift+.092*lift*sin(t*4.23)-.35*prep-.08*reach-.209*land)
 M=Z(twist)@X(lean)@Y(tilt)
 torso().submit(hip,M)
 bm=Model()
 # Keep gaze independent of torso twist and follow the floating pointer.
 nod=.22*P(1.32,1.52,1.54,1.77)
 headpitch=.054+.04*breath-.186*look+nod+.059*fight+.189*duck+.148*meditate+.035*prep+.27*charge-.078*reach+.037*flare*sin(52*t)
 neck=hip+M@v(0,0,1.553)
 H=Z(.021+(phase*2-1)*.87*look-.189*salute+.046*fight+.134*jab-.282*charge+.075*reach)@X(headpitch)@Y(-.054*(phase*2-1)*look+.129*salute-.08*jab)
 facepos=neck+H@v(0,-.098,.36)
 blink=2 if action=='meditate' else int(action=='salute')
 head(gold,cry,blink,action=='salute').submit(facepos,H@np.diag([.466,.484,.52]))
 orb=mix(hip+v(-.943,-.763,.566+.074*sin(t*5)), hip+v(0,-2.172,.91+.036*sin(t*47)*flare),reach)
 for k in [-1,1]:
    center=hip+v(k*.193,0,0)
    foot=v(k*(.523+.171*fight+.04*duck+.271*prep),-k*(.113+.36*fight+.62*prep),.205)
    foot=mix(foot,hip+v(-k*.361,-.794,-.237+.105*k),tuck)
    pole=mix(v(k*(.6+.25*prep),-1,0),v(k,-.38,-.125),tuck)
    knee=joint(center,foot,pole,.994)
    leg(bm,k,center,knee,foot)
    shoe(k).submit(foot,Z(k*(.32-1.81*tuck))@X(-.86*tuck)@Y(-.47*k*tuck)@np.diag([.85,.96,.936]))
    shoulder=hip+M@v(.592*k,0,1.194)
    wrist=hip+M@v(.674*k,-.336,-.133+.061*breath)
    pole=v(k*.35,1,-.66)
    if k==-1:
        wrist=mix(wrist,facepos+H@v(-.535,-.466,-.064),salute)
        pole=mix(pole,v(-1,-.12,-.95),salute)
    else:
        wrist=mix(wrist,hip+v(.47,-.21,.172),salute)
    guard=neck+v(k*.427,-.584-.123*k,-.116+.051*k)
    punch= jab if k==-1 else cross
    guard=mix(guard,shoulder+v(-.158*k,-1.44,.275),punch)
    if k==-1:
        guard=mix(guard,hip+v(-.524,-.597,.563),duck)
        guard=mix(guard,neck+v(-.167,-1.168,.614),upper)
    wrist=mix(wrist,guard,fight)
    pole=mix(pole,v(k*.31,.13,-1),fight)
    wrist=mix(wrist,hip+v(.921*k,-.596,.21+.026*cos(t*4)),meditate)
    pole=mix(pole,v(k*.395,.44,-1),meditate)
    cup=orb+v(.128*k,.075,.414*k)
    cup=mix(cup,orb+v(k*.214,.289,k*.089),reach)
    wrist=mix(wrist,cup,prep)
    pole=mix(pole,v(.871*k,.98,-.46-.39*k),prep)
    length=np.linalg.norm(wrist-shoulder)
    if length>1.445:wrist=shoulder+unit(wrist-shoulder)*1.445
    elbow=joint(shoulder,wrist,pole,.73)
    arm(bm,k,shoulder,elbow,unit(wrist-elbow))
    if action=="salute" and k==-1:
        palm(bm,wrist,H@v(.88,-.052,.49),H@v(.07,-1,.05),k,peace=True)
    elif action=="meditate":
        palm(bm,wrist,v(-.3*k,-1,.03),v(0,0,1),k,.32)
    elif action in ("gather","fire","recover"):
        palm(bm,wrist,mix(v(.37,-.75,-.44*k),v(.7*k,-.32,.95*k),reach),unit(orb-wrist),k,.642*(1-reach))
    else:
        hand(k).submit(wrist,align(wrist-elbow)*.88)
    p=hip+M@v(.067*k,-.32,.14)
    tail=sin(t*5+k)+.23*sin(18*t+k)
    blown=flare*.81
    bm.spike(p,p+M@v(.086*k,-.127,-.197),p+M@v(.278*k+.11*tail,-.316-.39*meditate+.97*blown+.061*tail,-.837+.061*tail+.50*meditate+.68*blown),.119,navy,.56)
 bm.submit()
 # Last unreferenced vertex supplies the energy origin to the renderer.
 points,faces=combine()
 marker=np.zeros((1,10),dtype=points.dtype)
 marker[0,:3]=orb
 return np.concatenate([points,marker]),faces
