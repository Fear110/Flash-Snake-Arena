"""Flash Campus V2 · ling. Published from reviewed source SHA-256 16bc8846668af6f6abc8ad170b615027ed9079c28a33f8317c1a5d78b1f09be5."""
import voxkit as v
KEY='flash_ling_v2'
LABEL='Ling 百灵'
COLOR='#12AA8D'
NOTES=('Flash Campus', 'Leader / Mini', 'V2')

PAL = dict(hair='#8CD1BC', hair_d='#397876', hair_hi='#D7F7D8', mid='#5DA7A0', tip='#ACE6CD',
           skin='#FFE4D6', eye='#42272A', iris='#934D23', navy='#153D37', fold='#275354', white='#FAFAFF',
           shade='#D5ECED', tie='#2145A4', ice='#537FDF', shoe='#493043', sole='#271E32')
H,D,L,M,T = (PAL[k] for k in ('hair','hair_d','hair_hi','mid','tip'))
N,F,W,S,B,I = (PAL[k] for k in ('navy','fold','white','shade','tie','ice'))
GOLD='#EAB85A'


def _faces(m,leader):
    for mode in ('open','tight','happy'):
        p=m.part('face_'+mode,(0,.5,7),outline=False)
        def ink(x,x2,z,z2,c,depth=.09):
            p.slab(x,x2,-3-depth,-3,z,z2,c)
        for cx in ((-1.5,1.5) if leader else (-1.56,1.56)):
            if mode=='open':
                if leader:
                    ink(cx-.5,cx+.5,8,10,PAL['iris'],.11)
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
        else:
            ink(-.49,.49,7.56,8.13,'#AC465D')
            ink(-.36,.36,7.43,7.85,'#FF8991',.11)


def _uniform(m,plain,small):
    b=m.part('body',(0,.5,3))
    dark,pleat=('#59647A','#748198') if plain else (N,F)
    b.box(-2,2,-1,2,4,7,W).box(-3,3,-2,3,3,4,dark).chamfer(-3,3,-2,3,3,4)
    b.box(-2,2,-1,2,4,5,pleat)
    for x in (-2,0):b.face(x,-2,3,v.FRONT,pleat)
    arms=v.arms(m,W,n=3,cuff=dark)
    for leg in v.legs(m,PAL['shoe'],leg=W,h=3,sole=PAL['sole']):
        x=leg.pivot[0]
        leg.slab(x-.51,x+.51,-.02,1.02,2.48,3,m.skin)
        leg.slab(x-.48,x+.48,-.71,-.45,.98,1.08,'#805462')
    if plain:return
    b.box(-2,2,-1,2,6,7,N).box(-1,1,-1,0,6,7,W)
    for sign,arm in zip((1,-1),arms):
        def trim(a,end,z,top,c,y=-1.1):
            x0,x1=(a,end) if sign==1 else (-end,-a)
            b.slab(x0,x1,y,-.96,z,top,c)
        trim(.9,2,6.4,6.55,S)
        trim(.55,1.2,6.18,6.42,N,-1.11)
        trim(.18,1.2,5.86,6.23,B,-1.18)
        trim(.14,.52,5.22,5.96,B,-1.23)
        trim(.29,.7,5.02,5.45,'#2E60BD',-1.24)
        x=arm.pivot[0]
        arm.slab(x-.5,x+.5,-.04,1.04,5.47,5.63,S)
    b.slab(-.29,.29,-1.31,-.93,5.73,6.2,GOLD)
    b.slab(-.18,.18,-1.34,-1.24,5.81,6.12,B)
    # Woven skirt and white sailor stripes continue around the back.
    for side in (-1,1):
        y0,y1=(-2.05,-1.96) if side<0 else (2.96,3.05)
        b.slab(-2,2,y0,y1,3.28,3.39,'#527878')
        for x in (-1.55,-.55,.45,1.45):
            b.slab(x,x+.1,y0-.01,y1+.01,3.02,3.98,'#467371')
    b.slab(-1.9,1.9,1.98,2.05,6.24,6.37,S)
    if small:return
    # Book fastened clear of the swinging sleeve. Gold quill, ivory pages, blue bookmark.
    b.slab(.91,2.64,-2.39,-1.61,3.68,5.98,'#17392E')
    b.slab(.91,1.95,-1.79,-.93,4,5.98,'#1D4538')
    b.slab(1.05,2.57,-2.28,-1.72,5.96,6.08,'#F4E4B6')
    b.slab(1.1,1.24,-2.44,-2.32,3.75,5.93,'#B18B48')
    b.slab(1.32,1.55,-2.46,-1.88,5.71,6.11,B)
    for i in range(4):
        x,z=1.55+.14*i,4.24+.22*i
        b.slab(x,x+.25,-2.46,-2.35,z,z+.3,GOLD)


def _pin(p):
    # Porcelain disc in a stepped silver bezel. Cobalt lark glyph is independent of hair dye.
    rim='#56839F';blue='#174DE4'
    def badge(x,r,z,t,c,y):p.slab(x,r,y,-3.79,z,t,c)
    badge(1,4,11,13.5,rim,-4.19)
    badge(1.5,3.5,10.5,14,rim,-4.19)
    badge(1.25,3.75,11,13.5,W,-4.31)
    badge(1,4,11.5,13,W,-4.32)
    badge(1.75,3.25,10.75,13.75,W,-4.33)
    for x,r,z,t in [(1.5,2,11.75,12.75),(1.75,3.25,11.25,11.75),(3,3.5,11.75,12.75),
                    (2,3,12.5,13),(1.75,2.25,12.75,13.25),(2,2.5,13,13.5),(2.75,3.5,13,13.25)]:
        badge(x,r,z,t,blue,-4.43)


def _hair(m,small):
    p=v.head(m,H,bangs=(-3,-1,0,2),shine=False)
    p.box(-4,4,-3,4,12,14,H).chamfer(-4,4,-3,4,12,14)
    p.box(-3,3,-2,3,14,15,H).chamfer(-3,3,-2,3,14,15)
    # Front fringe arcs away from the eye highlights; short locks frame both cheeks.
    for x,z in zip(range(-3,3),(10,11,10,10,11,10)):
        p.box(x,x+1,-4,-3,z,13,H).put(x,-4,z,M if x in (-3,2) else H)
        p.face(x,-4,12 if x in (-3,0,1) else 11,v.FRONT,L if x in (-2,0) else T)
    p.slab(-.5,.5,-4.05,-3.85,9.6,10.75,M)
    for x in (-4,3):
        p.box(x,x+1,-3,-2,8,13,M)
        p.face(x,-3,11,v.FRONT,T).face(x,-3,9,v.FRONT,H)
        p.box(x,x+1,-2,-1,6,9,M).put(x,-2,6,T)
    p.box(-5,-4,-1,2,9,12,H).put(-5,0,8,T)
    for x,y in ((-3,0),(-2,-1),(-1,-1),(0,-2),(1,-2),(2,-1),(2,0)):
        p.face(x,y,14,v.TOP,T if x!=-2 else L)
    for x in range(-3,3):
        p.face(x,3,12+(x%3==0),v.BACK,T)
        p.face(x,3,11,v.BACK,M if x%2 else H)
    p.box(-2,-1,-1,0,15,17,H).box(-1,1,-1,0,16,17,T)
    p.face(-2,-1,16,v.TOP,L)
    p.slab(.5,1,-1,0,15.45,16.1,M)
    _pin(p)
    # Low waterfall layer under the high side ponytail.
    back=m.part('hairback',(0,3.5,9))
    for x in range(-4,4):
        z=(5 if small else 3)+(1,0,1,2,1,0,1,1)[x+4]
        back.box(x,x+1,4,5,z,11,M if x%3 else H)
        back.put(x,4,z,T).face(x,4,9+(x%3==0),v.BACK,T if x%3 else L)
    # Root joins head at +X. Solid overlapping sections yield a two-wave profile.
    q=m.part('tailL',(4,1.5,12.5))
    q.box(4,6,0,3,11,14,H).box(4,5,0,2,14,15,T)
    q.box(4,5,0,3,11,13,M)
    q.box(5,7,1,4,8,13,H).box(5,6,0,1,9,11,M)
    q.box(4,6,1,4,6,9,H)
    q.put(6,1,11,T).put(5,0,12,L).put(6,1,8,M)
    q.face(5,1,12,v.TOP,L).face(6,2,12,v.TOP,T)
    q.face(4,1,7,v.FRONT,M).face(5,1,6,v.FRONT,T)
    if small:
        q.box(5,7,2,4,5,7,T)
    else:
        q.box(5,8,2,4,4,7,H).box(5,7,2,4,3,4,M)
        q.box(4,6,2,4,2,4,T).put(4,2,3,H)
        q.box(7,8,2,3,6,8,T).put(6,2,7,M)
        q.face(6,2,5,v.FRONT,L).face(7,2,5,v.FRONT,T)
        q.face(5,3,5,v.BACK,L).face(6,3,6,v.BACK,T)


def build_tier(tier='leader'):
    if tier not in ('base','leader','mini'):raise ValueError('tier must be base, leader or mini')
    plain=tier=='base';small=tier=='mini'
    m=v.Model('base' if plain else 'ling',hz=7,skin=PAL['skin']);m.pal=PAL.copy()
    _uniform(m,plain,small);_faces(m,tier=='leader')
    if plain:v.head(m,'#ABB7D0',side=False,shine=False)
    else:_hair(m,small)
    return m


def build(team=None, *, mini=False):
    # Renderer handles team colours on a fresh model, not on shared mesh data.
    model = build_tier('mini' if mini else 'leader')
    model.key = KEY
    return model
