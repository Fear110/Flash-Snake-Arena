"""Flash Campus V2 · deepseek. Published from reviewed source SHA-256 20c6a510daff6a4d1780e1adfa7580e2b8e521f7412df2710cdc1735f829dbb5."""
import voxkit as v
KEY='flash_deepseek_v2'
LABEL='DeepSeek'
COLOR='#336CEF'
NOTES=('Flash Campus', 'Leader / Mini', 'V2')

PAL = dict(hair='#496FD2', hair_d='#283F91', hair_hi='#84B9FF', mid='#365AB7', tip='#678EE9',
           skin='#FFE4D6', eye='#202048', navy='#203469', fold='#354F93', white='#FAFAFF',
           shade='#C7D6F6', tie='#3187EC', ice='#A6E6FF', shoe='#493043', sole='#271E32')
H,D,L,M,T = (PAL[k] for k in ('hair','hair_d','hair_hi','mid','tip'))
N,F,W,S,B,I = (PAL[k] for k in ('navy','fold','white','shade','tie','ice'))


def _faces(m,leader):
    for mode in ('open','tight','happy'):
        p = m.part('face_'+mode,(0,.5,7),outline=False)
        def ink(x,x2,z,z2,c,depth=.09):
            p.slab(x,x2,-3-depth,-2.95,z,z2,c)
        for cx in ((-1.5,1.5) if leader else (-1.56,1.56)):
            if mode=='open':
                if leader:
                    ink(cx-.5,cx+.5,8,10,'#2349AB',.11)
                    x=cx+.22 if cx<0 else cx-.22
                    ink(x-.2,x+.2,9.45,9.85,W,.14)
                else:
                    ink(cx-.36,cx+.36,8.05,9.84,PAL['eye'])
            else:
                ink(cx-.65,cx+.65,8.88,9.19,PAL['eye'])
                if mode=='happy':
                    for a in (cx-.65,cx+.36):
                        ink(a,a+.29,8.5,8.9,PAL['eye'],.085)
            x = cx*1.5
            ink(x-.39,x+.39,7.76,8.03,'#FFA5AD')
            ink(x-.15,x-.07,7.8,8.02,'#FFCCD1',.105)
        if mode=='tight':
            ink(-.36,.36,7.69,7.85,'#AD5968')
        else:
            ink(-.49,.49,7.56,8.13,'#AC465D')
            ink(-.36,.36,7.43,7.85,'#FF8991',.11)


def _base(plain,small):
    m = v.Model('base' if plain else 'deepseek',hz=7,skin=PAL['skin'])
    m.pal = PAL.copy()
    body=m.part('body',(0,.5,3))
    dark,pleat = ('#59647A','#748198') if plain else (N,F)
    body.box(-2,2,-1,2,4,7,W).box(-3,3,-2,3,3,4,dark).chamfer(-3,3,-2,3,3,4)
    body.box(-2,2,-1,2,4,5,pleat)
    for x in (-2,0):
        body.face(x,-2,3,v.FRONT,pleat)
    arms=v.arms(m,W,n=3,cuff=dark)
    legs=v.legs(m,PAL['shoe'],leg=W,h=3,sole=PAL['sole'])
    for leg in legs:
        x=leg.pivot[0]
        leg.slab(x-.51,x+.51,-.02,1.02,2.48,3,m.skin)
        leg.slab(x-.48,x+.48,-.71,-.45,.98,1.08,'#805462')
    _faces(m,not plain and not small)
    if plain:
        v.head(m,'#ABB7D0',side=False,shine=False)
        return m
    body.box(-2,2,-1,2,6,7,N).box(-1,1,-1,0,6,7,W)
    for sign,arm in zip((1,-1),arms):
        def patch(a,b,z,z2,c,front=-1.1):
            x0,x1=(a,b) if sign==1 else (-b,-a)
            body.slab(x0,x1,front,-.96,z,z2,c)
        patch(.87,1.99,6.22,6.35,S)
        patch(.43,1.15,6,6.27,N,-1.13)
        patch(.18,.92,5.83,6.11,B,-1.18)
        patch(.15,.55,5.4,5.9,B,-1.17)
        patch(.36,.74,5.13,5.55,'#59B1FF',-1.16)
        x=arm.pivot[0]
        arm.slab(x-.52,x+.52,-.025,1.025,5.3,5.46,W)
    body.slab(-.28,.28,-1.32,-.93,5.69,6.14,I)
    body.slab(-2,2,-2.04,-1.94,3.19,3.3,'#688ACA')
    if not small:
        for x in (-1.6,-.6,.4,1.4):
            body.slab(x,x+.09,-2.06,-1.93,3.03,3.98,'#526CA8')
        body.slab(1.54,1.82,-1.15,-.96,4.04,6.99,'#142448')
        body.slab(1.11,2.64,-2.34,-.85,3.32,4.85,'#162747')
        body.slab(1.14,2.61,-2.41,-2.29,4.09,4.77,'#344D74')
        body.slab(1.74,2.03,-2.48,-2.29,3.95,4.28,'#FFCA74')
    return m


def _crown(m,small):
    p=v.head(m,H,bangs=(-3,-1,2),shine=False)
    p.box(-4,4,-3,4,12,14,H).chamfer(-4,4,-3,4,12,14)
    p.box(-3,3,-2,3,14,15,H).chamfer(-3,3,-2,3,14,15)
    p.boxm(3,4,-3,-1,8,13,M).boxm(4,5,-2,2,9,13,H)
    p.boxm(4,5,-2,0,8,9,T).boxm(4,5,0,2,12,13,M)
    for x,z in zip(range(-3,3),(10,11,10,11,12,11)):
        p.box(x,x+1,-4,-3,z,13,H).put(x,-4,z,M)
        p.put(x,-4,12,T if x in (-3,-2,0) else H)
    # Side-parted locks, stepped reflection band and two narrow tapered tips.
    p.put(-3,-3,13,T).put(-2,-3,13,T).put(-1,-3,13,H)
    p.face(-3,-4,11,v.FRONT,T).face(-2,-4,12,v.FRONT,L)
    p.face(0,-4,11,v.FRONT,T).face(-1,-4,10,v.FRONT,H)
    p.slab(-.75,0,-4.05,-3,9.65,10.5,M)
    p.slab(-3,-2.5,-4,-3,9.5,10.5,T)
    p.slab(-2.5,-1.5,-4.05,-3.9,11.75,12,L)
    for x,y in ((-3,0),(-2,-1),(-1,-1),(0,-2),(1,-2),(2,-1),(2,0)):
        p.face(x,y,14,v.TOP,T if x!=-2 else L)
    for x in (-4,3):
        for y,z in ((-1,12),(0,12),(1,11),(2,10)):
            p.face(x,y,z,v.NX if x<0 else v.PX,T)
    for x in range(-3,3):
        p.face(x,3,12+(x%3==0),v.BACK,T)
        p.face(x,3,11,v.BACK,M if x%2 else H)
    p.box(-2,-1,-1,0,15,17,H).box(-1,1,-1,0,16,17,T)
    p.face(-2,-1,16,v.TOP,L)
    if not small:
        p.slab(.53,1,-.95,-.05,15.56,16.05,H)
    # Paired fin-shaped locks and a fixed-colour spouting whale enamel pin.
    p.boxm(5,6,-1,1,10,11,M).boxm(5,6,-1,1,9,10,S)
    p.box(2,4,-4,-2,12,13,N)
    # Saturated turquoise protected from hair dye. White belly and spout
    # extend over the top edge to stay visible in a high camera.
    sea='#08C9ED';sky='#79F5FF';rim='#153276'
    def pin(a,b,z,t,c,front=-4.5):p.slab(a,b,front,-3.75,z,t,c)
    pin(.75,3.25,11.5,13.25,rim,-4.25)
    pin(1,3,11.75,13.5,sea)
    pin(.75,1.5,12,13,sea)
    pin(1.5,2.5,13.25,13.5,sky,-4.55)
    pin(1,2.75,11.75,12.25,W,-4.6)
    pin(1.25,1.65,12.5,12.9,'#091C51',-4.65)
    pin(2.75,3.75,12,12.75,sea)
    pin(3.5,4,12.5,13.5,sea)
    pin(3,3.75,13.25,13.75,sky,-4.55)
    pin(4,4.5,13,14,sky,-4.55)
    pin(1.75,2.25,13.5,14.25,W)
    pin(1.25,2.75,14,14.5,sky)
    pin(1,1.75,14.25,14.75,W,-4.55)
    pin(2.25,3,14.25,14.75,W,-4.55)


def _locks(m,small):
    back=m.part('hairback',(0,3.5,9))
    for x in range(-4,4):
        z=(6 if small else 4)+(0,1,0,2,1,0,1,0)[x+4]
        y=3 if x in (-4,3) else 4
        back.box(x,x+1,y,5,z,11,M if x%3 else H)
        back.box(x,x+1,y,5,z,z+1,T)
        back.face(x,4,z+2,v.BACK,H if x%2 else T)
        back.face(x,4,9+(x%3==0),v.BACK,T if x%3 else L)
        if x in (-3,0,3):back.face(x,4,z+1,v.BACK,D)
    back.box(-3,3,3,4,7,8,D)
    braid=m.part('tailL',(4.5,.5,8))
    end=6 if small else 3
    for z in range(end,9):
        x=4 if small else (4 if z>=7 else 5)
        braid.box(x,x+2,-1,1,z,z+1,H)
        braid.put(x+(z%2),-1,z,T).put(x+1-(z%2),-1,z,M)
        braid.face(x+(z%2),-1,z,v.FRONT,L if z%3==0 else T)
    braid.cut(4,5,-1,0,8,9)
    if not small:
        for x,z in ((4,7),(6,6),(5,5)):
            braid.slab(x,x+1,-1.25,-.75,z+.08,z+.92,T)
            braid.slab(x+.25,x+.75,-1.3,-1,z+.25,z+.75,L)
    x=4 if small else 5
    braid.box(x,x+2,-1,1,end,end+1,T)
    braid.slab(x-.17,x+2.17,-1.18,.8,end+.84,end+1.5,I)
    braid.slab(x+.7,x+1.3,-1.32,-.94,end+.78,end+1.57,B)


def _fluke(m,small):
    # Curved caudal peduncle behind the skirt; both lobes rise outwards.
    p=m.part('tail',(-1,2,3.5))
    cx=-4 if small else -6
    p.box(-2,0,2,3,2,3,M).box(cx,-1,2,3,2,3,H)
    p.box(cx-1,cx+1,2,3,2,5,H)
    for x in range(cx,0):
        p.face(x,2,2,v.FRONT,L).face(x,2,2,v.BACK,T)
    for s in (-1,1):
        for i in range(2 if small else 3):
            x=cx+i if s>0 else cx-1-i
            z=4+min(i,1)
            p.box(x,x+1,2,3,z,6+i,H).put(x,2,z,L)
            p.face(x,2,5+i,v.TOP,T)


def build_tier(tier='leader'):
    if tier not in ('base','leader','mini'):
        raise ValueError('tier must be base, leader or mini')
    small=tier=='mini'
    m=_base(tier=='base',small)
    if tier!='base':
        _crown(m,small)
        _locks(m,small)
        _fluke(m,small)
    return m


def build(team=None, *, mini=False):
    # Renderer handles team colours on a fresh model, not on shared mesh data.
    model = build_tier('mini' if mini else 'leader')
    model.key = KEY
    return model
