import voxkit as v
KEY='flash_terra_v2'
LABEL='Terra'
COLOR='#699649'
NOTES=('Flash Campus','Leader / Mini','V2')
ROLE='Terra'
PAL=dict(hair='#E3F0E6',hair_d='#52796E',hair_hi='#FAFFF6',mid='#93B9AB',tip='#B7D7C9',skin='#FFE4D6',eye='#103732',navy='#153E3A',fold='#305B51',white='#FFFCFA',shade='#CEE0DD',tie='#138967',ice='#FFD879',shoe='#623F38',sole='#352B32')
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
                    ink(cx-.5,cx+.5,8,10,'#699649',.11)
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
    m = v.Model('base' if plain else ROLE.lower(),hz=7,skin=PAL['skin'])
    m.pal = PAL.copy()
    body=m.part('body',(0,.5,3))
    dark,pleat = ('#59647A','#748198') if plain else (N,F)
    body.box(-2,2,-1,2,4,7,W).box(-3,3,-2,3,3,4,dark).chamfer(-3,3,-2,3,3,4)
    body.box(-2,2,-1,2,4,5,pleat)
    for x in (-2,0):
        body.face(x,-2,3,v.FRONT,pleat)
    arms=v.arms(m,'#A1CA7A' if ROLE=='Sol' else W,n=3,cuff=dark)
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
        patch(.36,.74,5.13,5.55,'#44AC86',-1.16)
        x=arm.pivot[0]
        arm.slab(x-.52,x+.52,-.025,1.025,5.3,5.46,W)
    body.slab(-.28,.28,-1.32,-.93,5.69,6.14,I)
    body.slab(-2,2,-2.04,-1.94,3.19,3.3,'#477066')
    if ROLE=='Terra':
        body.box(-2,2,-1,2,4,7,'#B9CE8C')
        body.slab(-1.83,-.22,-1.72,-.97,4.16,6.01,'#155445')
        body.slab(-1.75,-.3,-1.68,-1.12,5.98,6.09,'#FFEBC4')
        body.slab(-1.66,-1.54,-1.77,-1.69,4.23,5.94,I)
        body.slab(-1.16,-.72,-1.78,-1.68,5.08,5.48,I)
    if ROLE=='Sol':
        body.box(-2,2,-1,2,4,6,W)
        for x in [-2,1]:body.box(x,x+1,-1,2,4,7,'#A1CA7A')
        for x in (-1.62,-.6,.4,1.4):body.slab(x,x+.12,-2.09,-1.95,3,4,'#749879')
        body.slab(-2,2,-2.11,-1.98,3.6,3.71,'#8FAC87')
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
    if ROLE!='Astra':
        p.box(-1,0,-1,0,15,17,H).box(0,2,-1,0,16,17,T)
    # Enamel knot on a stepped backing
    x=-2.65 if ROLE=='Astra' else 2.52
    p.slab(x-1.13,x+1.13,-4.26,-2.84,11,13.3,W)
    p.slab(x-1.37,x+1.37,-4.26,-2.84,11.3,13,W)
    for j,row in enumerate(['0011100','0110110','1101011','1011101','1101011','0110110','0011100']):
        for k,c in enumerate(row):
            if c=='1':
                a=x+(k-3.5)*.3;z=11.1+j*.3
                p.slab(a,a+.32,-4.34,-4.21,z,z+.32,'#087556')
    if ROLE=='Astra':
        p.box(-5,-3,-3,-2,10,12,B).box(-5,-4,-3,-2,9,10,N)
    if ROLE=='Sol':
        p.boxm(5,6,0,2,9,11,B).boxm(6,7,0,2,8,10,H).boxm(5,7,0,2,7,8,T)
        p.boxm(5,6,-1,0,9,10,N)

def _locks(m,small):
    back=m.part('hairback',(0,3.5,9))
    for x in range(-4,4):
        z=(5 if small else 4)+(0,1,0,2,1,0,1,0)[x+4]
        y=3 if x in (-4,3) else 4
        back.box(x,x+1,y,5,z,11,M if x%3 else H)
        back.box(x,x+1,y,5,z,z+1,T)
        back.face(x,4,z+2,v.BACK,H if x%2 else T)
        back.face(x,4,9+(x%3==0),v.BACK,T if x%3 else L)
        if x in (-3,0,3):back.face(x,4,z+1,v.BACK,D)
    back.box(-3,3,3,4,7,8,D)
    for side,tag in [(1,'tailL'),(-1,'tailR')]:
        curl=m.part(tag,(side*4.5,.5,9))
        for z in range(5 if small else 3,9):
            x=4+int(z in (4,5,7));a=x if side==1 else -x-2
            curl.box(a,a+2,0,3,z,z+1,H if z%2 else T)
            curl.put(a+(z%2),0,z,M)
        curl.put(4 if side==1 else -5,0,7,H)

def _braid(m,small):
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
    braid.slab(x-.17,x+2.17,-1.18,.8,end+.84,end+1.5,B)
    braid.slab(x+.7,x+1.3,-1.32,-.94,end+.78,end+1.57,B)
def build_tier(tier='leader'):
    if tier not in ('base','leader','mini'):
        raise ValueError('tier must be base, leader or mini')
    small=tier=='mini'
    m=_base(tier=='base',small)
    if tier!='base':
        _crown(m,small)
        if ROLE=='Terra':_braid(m,small)
        if ROLE=='Astra':_locks(m,small)
    return m

def build(team=None, *, mini=False):
    m=build_tier('mini' if mini else 'leader');m.key=KEY;return m
