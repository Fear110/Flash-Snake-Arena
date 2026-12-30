"""Flash Campus V2 · longcat. Published from reviewed source SHA-256 cad3686c4a6ffff94e38d7af9d7a59e3574cb37b2321f11dfa40eba09480a8ea."""
import voxkit as v
KEY='flash_longcat_v2'
LABEL='LongCat 龙猫'
COLOR='#E3A41B'
NOTES=('Flash Campus', 'Leader / Mini', 'V2')

PAL=dict(hair='#FFCB58',hair_d='#B96825',hair_hi='#FFF2AD',mid='#E99632',tip='#FFDF84',
         skin='#FFE3D3',eye='#432835',iris='#468729',white='#FFFCF6',coal='#26242C',fold='#473A34',
         brass='#F2B941',leaf='#52C12E',forest='#24772A',fur='#FFF4E4',rose='#F49588')
H,D,L,M,T=(PAL[k] for k in ('hair','hair_d','hair_hi','mid','tip'))
W,N,F,G,B,I,U=(PAL[k] for k in ('white','coal','fold','brass','leaf','forest','fur'))


def _faces(m,leader):
    for mode in ('open','tight','happy'):
        p=m.part('face_'+mode,(0,.5,7),outline=False)
        def ink(x,b,z,t,c,d=.09):p.slab(x,b,-3-d,-3,z,t,c)
        for cx in ((-1.5,1.5) if leader else (-1.56,1.56)):
            if mode=='open' or (mode=='happy' and cx<0):
                if leader:
                    ink(cx-.5,cx+.5,8,10,PAL['iris'],.11)
                    ink(cx-.5,cx+.5,9.53,10,'#214325',.12)
                    x=cx+.22 if cx<0 else cx-.22
                    ink(x-.2,x+.2,9.45,9.85,W,.14)
                else:ink(cx-.36,cx+.36,8.05,9.84,PAL['eye'])
            else:
                ink(cx-.65,cx+.65,8.88,9.19,PAL['eye'])
                if mode=='happy':
                    for a in (cx-.65,cx+.36):ink(a,a+.29,8.5,8.95,PAL['eye'],.085)
            x=cx*1.5
            ink(x-.39,x+.39,7.76,8.03,'#FFA5AD')
            ink(x-.15,x-.07,7.8,8.02,'#FFCCD1',.105)
        if mode=='tight':ink(-.36,.36,7.69,7.85,'#AD5968')
        else:
            ink(-.52,.52,7.54,8.13,'#AC465D')
            ink(-.4,.4,7.4,7.78,'#FF8991',.11)
            ink(.18,.39,7.89,8.13,W,.125)


def _school(m,plain,small):
    p=m.part('body',(0,.5,3))
    dark,fold=('#59647A','#748198') if plain else (N,F)
    p.box(-2,2,-1,2,4,7,W).box(-3,3,-2,3,3,4,dark).chamfer(-3,3,-2,3,3,4)
    p.box(-2,2,-1,2,4,5,fold)
    for x in (-2,0):p.face(x,-2,3,v.FRONT,fold)
    arms=v.arms(m,W,n=3,cuff=dark)
    legs=v.legs(m,'#493043' if plain else G,leg=W,h=3,sole='#271E32' if plain else '#CD7C1E')
    for leg in legs:
        x=leg.pivot[0]
        leg.slab(x-.51,x+.51,-.02,1.02,2.48,3,m.skin)
        leg.slab(x-.45,x+.45,-.99,-.13,.96,1.05,'#805462' if plain else W)
        if not plain:
            leg.slab(x-.51,x+.51,-.02,1.02,2.15,2.31,G)
            leg.slab(x-.42,x+.42,-1.02,-.95,.33,.71,W)
    if plain:return
    p.box(-2,2,-1,2,6,7,N).box(-1,1,-1,0,6,7,W)
    for sign,arm in zip((1,-1),arms):
        def patch(a,b,z,t,c,front=-1.1):
            x,y=(a,b) if sign>0 else (-b,-a)
            p.slab(x,y,front,-.95,z,t,c)
        patch(.88,1.94,6.3,6.46,G)
        patch(.48,1.18,6,6.28,N,-1.13)
        patch(.22,1.2,5.85,6.15,I,-1.18)
        patch(.18,.67,5.35,5.94,B,-1.21)
        patch(.42,.92,5.09,5.56,B,-1.22)
        x=arm.pivot[0];arm.slab(x-.5,x+.5,-.03,1.03,5.37,5.52,G)
    p.slab(-.33,.33,-1.38,-.91,5.63,6.28,G)
    p.slab(-.2,.03,-1.42,-1.35,6,6.17,L)
    p.slab(-.06,.06,-1.43,-1.35,5.67,5.88,N)
    # Woven lines in honey and muted bronze, also visible from behind.
    for x in (-1.5,-.5,.5,1.5):
        p.slab(x-.05,x+.05,-2.04,-1.95,3,4,'#C6974C')
    p.slab(-2,2,-2.07,-1.96,3.35,3.47,'#E9B759')
    if not small:
        p.slab(-2,2,-2.07,-1.96,3.64,3.71,'#A57A43')
        for a,b in ((-3.03,-2.97),(2.97,3.03)):p.slab(a,b,-1,2,3.35,3.47,'#C6974C')


def _crown(m,small):
    p=v.head(m,H,bangs=(-3,-1,0,2),shine=False)
    p.box(-4,4,-3,4,12,14,H).chamfer(-4,4,-3,4,12,14)
    p.box(-3,3,-2,3,14,15,H).chamfer(-3,3,-2,3,14,15)
    p.boxm(3,4,-3,-1,8,13,M).boxm(4,5,-2,2,8,13,H)
    p.boxm(4,5,-2,1,7,8,T).boxm(4,5,-1,1,13,14,M)
    p.boxm(3,4,-1,2,13,14,H)
    # Broad outward pointing ears with pale fur inside and peach borders.
    for left,right,z,t,c in [(2,5,13,15,H),(3,5,15,16,H),(4,5,16,17,M)]:
        p.boxm(left,right,-1,1,z,t,c)
    for s in (-1,1):
        def side(a,b,y,e,z,t,c):
            x,x1=(a,b) if s>0 else (-b,-a)
            p.slab(x,x1,y,e,z,t,c)
        side(2.65,4.74,-1.24,-.94,14,15.16,PAL['rose'])
        side(3.55,4.74,-1.24,-.94,15,15.87,PAL['rose'])
        side(4.14,4.74,-1.24,-.94,15.7,16.5,PAL['rose'])
        side(2.76,4.48,-1.32,-1.1,14,14.87,U)
        side(3.65,4.48,-1.32,-1.1,14.7,15.44,U)
        side(4.2,4.48,-1.32,-1.1,15.38,15.83,W)
        side(3.22,4.1,-3.1,-1.9,8.46,11.5,T)
        side(3.55,4.1,-3.14,-2.1,9.36,10.1,H)
    for x,z in zip(range(-3,3),(10,11,10,10,11,11)):
        p.box(x,x+1,-4,-3,z,13,H).put(x,-4,z,M if x in (-3,0,2) else T)
        p.face(x,-4,12,v.FRONT,L if x in (-2,0) else T)
    p.slab(-.36,.56,-4.08,-3,9.57,10.55,T)
    p.slab(-2.55,-1.38,-4.07,-3.87,11.77,12.02,L)
    p.box(-1,0,-1,0,15,18,H).box(0,2,-1,0,17,18,T)
    p.slab(1.58,2,-1,0,16.46,17.1,H)
    for x,y in ((-2,-1),(-1,-2),(0,-2),(1,-1),(1,0)):p.face(x,y,14,v.TOP,T if x!=0 else L)
    # The green double-ear enamel badge has fixed colours even after hair dye.
    def pin(a,b,z,t,c,f=-4.5):p.slab(a,b,f,-3.72,z,t,c)
    pin(1.27,4.38,10.93,13.1,I)
    pin(1.27,2.28,12.75,13.75,I)
    pin(3.37,4.38,12.75,13.75,I)
    pin(1.43,4.22,11.08,12.92,B,-4.58)
    pin(1.66,3.99,11.33,12.69,W,-4.65)
    pin(1.66,2.12,12.6,13.14,W,-4.65)
    pin(3.53,3.99,12.6,13.14,W,-4.65)
    for x in (2.14,3.14):pin(x,x+.38,11.71,12.46,'#2D2421',-4.78)


def _mane(m,small):
    p=m.part('hairback',(0,3.5,9))
    for x in range(-4,4):
        z=(5 if small else 3)+(1,0,1,0,0,2,0,1)[x+4]
        p.box(x,x+1,4,5,z,12,H if x%3 else M)
        p.put(x,4,z,T).face(x,4,z+1,v.BACK,M)
        p.face(x,4,9+(x%3==0),v.BACK,L if x in (-2,2) else T)
    p.boxm(4,5,2,5,5 if small else 4,11,H)
    p.boxm(4,5,2,5,9,10,T)
    if not small:
        p.boxm(5,6,2,4,4,7,T).boxm(5,6,2,4,8,9,H)
        p.boxm(4,5,2,4,3,4,M)
    else:p.boxm(4,5,2,4,4,5,T)
    p=m.part('tail',(1,2,3.5))
    end=6 if small else 8
    p.box(1,end,2,3,2,3,M).box(end-1,end+1,2,3,3,5,H)
    p.box(end,end+1,2,3,4,7,H).put(end,2,6,T)
    p.box(end-1,end+1,2,3,7,8,U)
    p.face(end,2,7,v.TOP,W)
    if not small:p.put(end-1,2,8,W)
    for x in range(2,end):p.face(x,2,2,v.FRONT,H)


def build_tier(tier='leader'):
    if tier not in ('base','leader','mini'):raise ValueError(tier)
    plain=tier=='base';small=tier=='mini'
    m=v.Model('base' if plain else 'longcat',hz=7,skin=PAL['skin']);m.pal=PAL.copy()
    _school(m,plain,small);_faces(m,tier=='leader')
    if plain:v.head(m,'#ABB7D0',side=False,shine=False)
    else:_crown(m,small);_mane(m,small)
    return m


def build(team=None, *, mini=False):
    # Renderer handles team colours on a fresh model, not on shared mesh data.
    model = build_tier('mini' if mini else 'leader')
    model.key = KEY
    return model
