"""Flash Campus V2 · ernie. Published from reviewed source SHA-256 73af8d83c20eea93c25b68e5b8a5d6e980d9dfdf2825c7962c5276d73e5ec512."""
import voxkit as v
KEY='flash_ernie_v2'
LABEL='ERNIE 文心'
COLOR='#1F47B8'
NOTES=('Flash Campus', 'Leader / Mini', 'V2')

PAL = dict(hair='#233F90', hair_d='#101E54', hair_hi='#638CE3', mid='#1A3074', tip='#375FB4',
           skin='#FFE4D6', eye='#202048', navy='#152849', fold='#233C62', white='#FAFAFF',
           shade='#C7D6F6', tie='#80B8EB', ice='#BDE8FF', shoe='#493043', sole='#271E32')
H,D,L,M,T = (PAL[k] for k in ('hair','hair_d','hair_hi','mid','tip'))
N,F,W,S,B,I = (PAL[k] for k in ('navy','fold','white','shade','tie','ice'))


def _faces(m,leader,plain):
    for mode in ('open','tight','happy'):
        p=m.part('face_'+mode,(0,.5,7),outline=False)
        def ink(x,x2,z,z2,c,depth=.09):
            p.slab(x,x2,-3-depth,-3,z,z2,c)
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
            x=cx*1.5
            ink(x-.39,x+.39,7.76,8.03,'#FFA5AD')
            ink(x-.15,x-.07,7.8,8.02,'#FFCCD1',.105)
        if mode=='tight':
            ink(-.36,.36,7.69,7.85,'#AD5968')
        elif plain or mode=='happy':
            ink(-.49,.49,7.56,8.13,'#AC465D')
            ink(-.36,.36,7.43,7.85,'#FF8991',.11)
        else:
            ink(-.38,.38,7.66,7.82,'#95435D')
            ink(.29,.50,7.75,7.97,'#95435D',.10)


def _base(plain,small):
    m=v.Model('base' if plain else 'ernie',hz=7,skin=PAL['skin'])
    m.pal=PAL.copy()
    body=m.part('body',(0,.5,3))
    dark,pleat=('#59647A','#748198') if plain else (N,F)
    body.box(-2,2,-1,2,4,7,W).box(-3,3,-2,3,3,4,dark).chamfer(-3,3,-2,3,3,4)
    body.box(-2,2,-1,2,4,5,pleat)
    for x in (-2,0): body.face(x,-2,3,v.FRONT,pleat)
    arms=v.arms(m,W,n=3,cuff=dark)
    legs=v.legs(m,PAL['shoe'],leg=W,h=3,sole=PAL['sole'])
    for leg in legs:
        x=leg.pivot[0]
        leg.slab(x-.51,x+.51,-.02,1.02,2.48,3,m.skin)
        leg.slab(x-.48,x+.48,-.71,-.45,.98,1.08,'#805462')
    _faces(m,not plain and not small,plain)
    if plain:
        v.head(m,'#ABB7D0',side=False,shine=False)
        return m
    body.box(-2,2,-1,2,6,7,N).box(-1,1,-1,0,6,7,W)
    # Broad pastel scarf over the double-striped sailor collar; woven skirt.
    for sign,arm in zip((1,-1),arms):
        def patch(a,b,z,z2,c,front=-1.1):
            x0,x1=(a,b) if sign==1 else (-b,-a)
            body.slab(x0,x1,front,-.96,z,z2,c)
        patch(.87,1.99,6.22,6.35,S)
        patch(.43,1.15,6,6.27,N,-1.13)
        patch(.24,1.24,5.75,6.08,B,-1.18)
        patch(.10,.65,5.32,5.86,I,-1.17)
        patch(.36,.95,5.02,5.52,B,-1.16)
        if not small:
            patch(1.5,1.81,5.05,6.99,'#536A8D',-1.21)
            patch(1.5,1.81,5.42,5.6,S,-1.24)
            patch(1,1.48,6.51,6.59,W)
        x=arm.pivot[0]
        arm.slab(max(2,x-.5) if sign==1 else x-.52,min(-2,x+.5) if sign==-1 else x+.52,-.025,1.025,5.3,5.46,W)
    body.slab(-.28,.28,-1.32,-.93,5.69,6.14,'#5699CF')
    body.slab(-.18,.18,-1.35,-1.2,5.82,6.06,I)
    body.slab(-2,2,-2.04,-1.94,3.23,3.33,'#38547D')
    if not small:
        body.slab(-2,2,-2.04,-1.94,3.72,3.79,'#304C73')
        for x in (-1.6,-.6,.4,1.4):
            body.slab(x,x+.09,-2.06,-1.93,3.03,3.98,'#456391')
    return m


def _badge(p):
    # White stepped medallion with a blue hexagonal cube and three white facets.
    def enamel(a,b,z,t,c,depth):
        p.slab(a,b,depth,-3.75,z,t,c)
    enamel(1,4,11.75,14.25,D,-4.18)
    enamel(1.5,3.5,11.25,14.75,S,-4.28)
    enamel(.75,4.25,12,14,W,-4.32)
    enamel(1.25,3.75,11.5,14.5,W,-4.35)
    enamel(1.5,3.5,11.35,14.65,W,-4.37)
    enamel(1.25,3.75,12.25,13.75,'#1263C2',-4.42)
    enamel(1.75,3.25,12,14,'#137BD0',-4.45)
    enamel(2.25,2.75,11.75,14.25,'#188CDB',-4.47)
    enamel(1.75,2.25,12.5,13.5,W,-4.5)
    enamel(2.0,2.65,13.35,13.65,W,-4.53)
    enamel(2.75,3.25,12.5,13.25,I,-4.54)
    enamel(2.5,3,12.25,13,I,-4.56)


def _crown(m,small):
    p=v.head(m,H,bangs=(-3,-1,0,2),shine=False)
    p.box(-4,4,-3,4,12,14,H).chamfer(-4,4,-3,4,12,14)
    p.box(-3,3,-2,3,14,15,H).chamfer(-3,3,-2,3,14,15)
    # Crescent-shaped flyaway and a side-swept fringe with a shallow V part.
    p.box(-2,-1,-1,0,15,17,H).box(-1,1,-1,0,16,17,T)
    p.slab(.5,1,-.98,-.02,15.42,16.1,H)
    p.face(-2,-1,16,v.TOP,L)
    for x,z in zip(range(-3,3),(10,11,10,10,11,10)):
        p.box(x,x+1,-4,-3,z,13,H).put(x,-4,z,M)
        p.face(x,-4,11 if x<=-2 else 12,v.FRONT,T)
    p.slab(-.75,.6,-4.05,-3,9.75,10.5,M)
    p.slab(-2.5,-1.5,-4.08,-3.9,11.5,11.75,L)
    p.slab(-1,.5,-4.08,-3.9,12,12.25,L)
    for x,y in ((-3,0),(-2,-1),(-1,-1),(0,-2),(1,-2),(2,-1),(2,0)):
        p.face(x,y,14,v.TOP,T if x!=-2 else L)
    for x in (-4,3):
        for y,z in ((-1,12),(0,12),(1,11),(2,10)):
            p.face(x,y,z,v.NX if x<0 else v.PX,T)
    for x in range(-3,3):
        p.face(x,3,12+(x%3==0),v.BACK,T)
        p.face(x,3,11,v.BACK,M if x%2 else H)
    p.boxm(3,4,-3,-2,8,13,M).boxm(4,5,-2,3,8,13,H)
    p.boxm(4,5,-2,-1,7,9,M)
    p.boxm(4,5,0,2,12,13,T)
    for z in range(9,12):
        p.face(4,-1,z,v.PX,M if z%2 else T)
    _badge(p)


def _locks(m,small):
    # Curtain united across the back; return panels run behind the sleeves.
    p=m.part('hairback',(0,3.5,9))
    for x in range(-5,5):
        z=(5 if small else 2)+(1,0,1,0,1,1,0,1,0,1)[x+5]
        c=(M,H,T,H,M,H,H,T,H,M)[x+5]
        p.box(x,x+1,4,5,z,11,c)
        p.put(x,4,z,T).face(x,4,9+(x%3==0),v.BACK,T if x%3 else L)
        p.face(x,4,z+1,v.BACK,M)
    for x in (-5,4):
        p.box(x,x+1,1,4,6 if small else 3,8,M)
        p.box(x,x+1,3,4,8,11,H)
        p.box(x,x+1,0,1,6 if small else 4,8,H)
        p.face(x,0,6,v.FRONT,T)
        if not small:
            p.box(x,x+1,-1,0,4,7,M)
            p.face(x,-1,5,v.FRONT,T)


def build_tier(tier='leader'):
    if tier not in ('base','leader','mini'):
        raise ValueError('tier must be base, leader or mini')
    small=tier=='mini'
    m=_base(tier=='base',small)
    if tier!='base':
        _crown(m,small)
        _locks(m,small)
    return m


def build(team=None, *, mini=False):
    # Renderer handles team colours on a fresh model, not on shared mesh data.
    model = build_tier('mini' if mini else 'leader')
    model.key = KEY
    return model
