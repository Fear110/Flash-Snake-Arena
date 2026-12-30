"""Flash Campus V2 · minimax. Published from reviewed source SHA-256 a65d77a9edbb8815f4a547dbc6459b45227b176b7d7a5e692fcda231fa01c97a."""
import voxkit as v
KEY='flash_minimax_v2'
LABEL='MiniMax'
COLOR='#E13E68'
NOTES=('Flash Campus', 'Leader / Mini', 'V2')

PAL=dict(hair='#AB2549',hair_d='#5A1232',hair_hi='#F77683',mid='#821939',tip='#D94261',
         skin='#FFE4D6',eye='#741B36',white='#FAFAFF',shoe='#493043',sole='#271E32',
         navy='#282535',fold='#433E51',tie='#EE302B',canvas='#FFF1DA')
H,D,L,M,T=(PAL[k] for k in ('hair','hair_d','hair_hi','mid','tip'))
W,N,F,B,C=(PAL[k] for k in ('white','navy','fold','tie','canvas'))


def _faces(m,leader,plain):
    for mode in ('open','tight','happy'):
        p=m.part('face_'+mode,(0,.5,7),outline=False)
        def ink(a,b,z,t,c,depth=.09): p.slab(a,b,-3-depth,-3,z,t,c)
        eye='#202048' if plain else PAL['eye']
        for cx in ((-1.5,1.5) if leader else (-1.56,1.56)):
            if mode=='open':
                if leader:
                    ink(cx-.5,cx+.5,8,10,'#8E2436',.11)
                    x=cx+.22 if cx<0 else cx-.22
                    ink(x-.2,x+.2,9.45,9.85,W,.14)
                else: ink(cx-.36,cx+.36,8.05,9.84,eye)
            else:
                ink(cx-.65,cx+.65,8.88,9.19,eye)
                if mode=='happy':
                    for a in (cx-.65,cx+.36): ink(a,a+.29,8.5,8.9,eye,.085)
            x=cx*1.5
            ink(x-.39,x+.39,7.76,8.03,'#FFA5AD')
            ink(x-.15,x-.07,7.8,8.02,'#FFCCD1',.105)
        if mode=='tight': ink(-.36,.36,7.69,7.85,'#AD5968')
        else:
            ink(-.49,.49,7.56,8.13,'#AC465D')
            ink(-.36,.36,7.43,7.85,'#FF8991',.11)


def _outfit(m,plain,small):
    p=m.part('body',(0,.5,3))
    dark,pleat=('#59647A','#748198') if plain else (N,F)
    p.box(-2,2,-1,2,4,7,W).box(-3,3,-2,3,3,4,dark).chamfer(-3,3,-2,3,3,4)
    p.box(-2,2,-1,2,4,5,pleat)
    for x in (-2,0): p.face(x,-2,3,v.FRONT,pleat)
    arms=v.arms(m,W,n=3,cuff=dark)
    for leg in v.legs(m,PAL['shoe'],leg=W,h=3,sole=PAL['sole']):
        x=leg.pivot[0]
        leg.slab(x-.51,x+.51,-.02,1.02,2.48,3,m.skin)
        leg.slab(x-.48,x+.48,-.71,-.45,.98,1.08,'#805462')
    if plain:return
    p.box(-2,2,-1,2,6,7,N).box(-1,1,-1,0,6,7,W)
    p.box(-2,2,-1,2,4,5,C)
    for side,arm in zip((1,-1),arms):
        def panel(a,b,y,y1,z,t,c):
            lo,hi=(a,b) if side==1 else (-b,-a)
            p.slab(lo,hi,y,y1,z,t,c)
        panel(.8,2,-1.1,-.95,6.38,6.5,W)
        panel(.42,1.12,-1.12,-.95,6,6.42,N)
        panel(.2,1.32,-1.19,-.95,5.82,6.2,B)
        panel(.1,.64,-1.22,-.95,5.36,5.94,'#C02125')
        panel(.35,.92,-1.24,-.95,5.12,5.62,B)
        # Canvas sleeves tied at waist, then flaring clear of the running legs.
        panel(.18,1.85,-1.78,-.9,4.18,4.95,C)
        panel(1.05,2,-2.14,-.9,3.92,4.68,'#E6D1BF')
        panel(1.55,2.66,-2.2,-.85,3.42,4,C)
        panel(2.2,3.25,-1.75,1.35,2.8,3.82,C)
        panel(2.65,3.25,-1.78,1,2.54,3.1,'#E6D1BF')
        panel(1.84,2.2,-2.26,-2.1,3.54,3.88,'#FFB324' if side==1 else '#2C8CED')
        if not small:
            panel(2.73,3.12,-1.86,-1.6,2.87,3.19,B if side<0 else '#428DED')
            panel(.7,.8,-2.08,-1.92,3.04,4,'#655867')
        x=arm.pivot[0];arm.slab(x-.5,x+.5,-.025,1.025,5.3,5.46,W)
    p.slab(-.32,.32,-1.35,-.95,5.67,6.15,'#FF6050')
    p.slab(-.25,.64,-2.24,-1,4.08,4.95,'#F6E3CB')
    p.slab(.16,.85,-2.28,-1.8,3.3,4.41,C)
    p.slab(.3,.57,-2.34,-2.18,3.78,4.1,B)
    if not small:
        # Travel brush held upright, bristles within shoulder height.
        br=arms[1]
        br.slab(-3.31,-2.88,-.34,.25,4.2,5.75,'#80402A')
        br.slab(-3.38,-3,-.4,.22,5.55,5.96,'#BEC6DC')
        br.slab(-3.55,-3.02,-.42,.26,5.93,6.44,C)
        br.slab(-3.57,-3.05,-.44,.26,6.21,6.63,B)
        br.slab(-3.56,-3.29,-.43,.24,6.6,6.86,'#FB4F37')


def _crown(m,small):
    p=v.head(m,H,bangs=(-3,-1,0,2),shine=False)
    p.box(-4,4,-3,4,12,14,H).chamfer(-4,4,-3,4,12,14)
    p.box(-3,3,-2,3,14,15,H).chamfer(-3,3,-2,3,14,15)
    p.box(-2,-1,-1,0,15,17,H).box(-1,1,-1,0,16,17,T)
    p.slab(.6,1.4,-1,0,15.55,16.8,M)
    for x,z in zip(range(-3,3),(10,11,10,10,11,11)):
        p.box(x,x+1,-4,-3,z,13,H).put(x,-4,z,M)
        p.face(x,-4,12 if x<0 else 11,v.FRONT,L if x in (-2,0) else T)
    p.slab(-.65,.52,-4.08,-3.6,9.6,11,H)
    p.slab(.12,.91,-4.12,-3.78,9.55,10.04,T)
    p.slab(-2.96,-2.55,-4.04,-2.9,8.55,10.4,H)
    for x,y in ((-3,0),(-2,-1),(-1,-1),(0,-2),(1,-2),(2,-1),(2,0)):
        p.face(x,y,14,v.TOP,L if x==1 else T)
    for sg in (-1,1):
        def lock(a,b,y,y1,z,t,c):
            lo,hi=(a,b) if sg==1 else (-b,-a)
            p.box(lo,hi,y,y1,z,t,c)
        lock(4,5,-2,3,8,12,H)
        lock(4,5,-1,2,12,13,T)
        lock(4,5,-2,0,8,9,M)
        lock(5,6,0,2,9,10,T)
        if not small:lock(5,6,1,3,11,12,H)
    # Pink coral flower-shaped waveform clip with a pearl rim; never hair-dyed.
    p.box(2,4,-4,-2,12,13,M)
    p.slab(.86,4.3,-4.2,-3.5,12.35,13.1,'#FFF2EE')
    for i,h in enumerate((.48,.95,1.5,.95,.48)):
        cx=1.2+i*.68
        p.slab(cx-.36,cx+.36,-4.24,-3.8,12.72-h,12.72+h,W)
        p.slab(cx-.22,cx+.22,-4.4,-4,12.86-h,12.58+h,('#FF5878','#FF8451','#FF416B','#F63575','#D91B65')[i])
    p.slab(2.39,2.73,-4.48,-4,13.27,13.78,'#FFDBA6')


def _curls(m,small):
    p=m.part('hairback',(0,3.5,9))
    bottom=6 if small else 4
    p.box(-4,4,4,5,bottom,12,M)
    for x in range(-4,4):
        z=bottom+(0,1,2,0,1,2,0,1)[x+4]
        p.box(x,x+1,4,5,z,11,H if x%3 else M)
        p.face(x,4,z+1,v.BACK,T).face(x,4,10-(x%2),v.BACK,T)
        if x in (-3,0,3):p.put(x,4,bottom-1,T)
    # Paired S-curves. Build contiguous rows, retaining open outer curls.
    rows=[(3,5),(3,6),(4,6),(4,5),(4,6),(5,7),(5,7),(4,6)]
    if small:rows=[(3,5),(3,6),(4,6),(4,5),(4,6),(4,6)]
    for i,(a,b) in enumerate(rows):
        z=11-i
        for s in (1,-1):
            lo,hi=(a,b) if s==1 else (-b,-a)
            p.box(lo,hi,3,5,z,z+1,H if i%3 else M)
            x=hi-1 if s==1 else lo
            p.face(x,3,z,v.FRONT,T if i%3 else D)
            p.face(x,4,z,v.BACK,L if i in (1,5) else T)
            if i in (1,4):p.face(x,3,z,v.PX if s==1 else v.NX,L)


def build_tier(tier='leader'):
    if tier not in ('base','leader','mini'):raise ValueError(tier)
    plain=tier=='base';small=tier=='mini'
    m=v.Model('base' if plain else 'minimax',hz=7,skin=PAL['skin']);m.pal=PAL.copy()
    _outfit(m,plain,small);_faces(m,tier=='leader',plain)
    if plain:v.head(m,'#ABB7D0',side=False,shine=False)
    else:_crown(m,small);_curls(m,small)
    return m


def build(team=None, *, mini=False):
    # Renderer handles team colours on a fresh model, not on shared mesh data.
    model = build_tier('mini' if mini else 'leader')
    model.key = KEY
    return model
