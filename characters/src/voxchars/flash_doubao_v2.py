"""Flash Campus V2 · doubao. Published from reviewed source SHA-256 f7b389edc090c01671b4b0f4303cbe52d39cb330fb231fd5a3935ebfc354b008."""
import voxkit as v
KEY='flash_doubao_v2'
LABEL='豆包 Coze'
COLOR='#186CB3'
NOTES=('Flash Campus', 'Leader / Mini', 'V2')

PAL = dict(hair='#714A42', hair_d='#392129', hair_hi='#BE8971', mid='#563438', tip='#916054',
           skin='#FFE4D6', eye='#38212A', iris='#61312A', white='#FAFAFF', blue='#234895',
           navy='#142959', trim='#4369C0', silver='#99ACCA', sole='#D0D6E4', shade='#E4EAF7')
H,D,L,M,T=(PAL[k] for k in ('hair','hair_d','hair_hi','mid','tip'))
W,B,N,R,S,Q=(PAL[k] for k in ('white','blue','navy','trim','silver','shade'))


def _face(m, leader, plain):
    for mode in ('open','tight','happy'):
        p=m.part('face_'+mode,(0,.5,7),outline=False)
        def ink(a,b,z,t,col,depth=.09):
            p.slab(a,b,-3-depth,-2.95,z,t,col)
        eye='#202048' if plain else PAL['eye']
        for cx in ((-1.5,1.5) if leader else (-1.56,1.56)):
            if mode=='open':
                if leader:
                    ink(cx-.5,cx+.5,8,10,PAL['iris'],.11)
                    x=cx+.22 if cx<0 else cx-.22
                    ink(x-.2,x+.2,9.45,9.85,W,.14)
                else:
                    ink(cx-.36,cx+.36,8.05,9.84,eye)
            else:
                ink(cx-.65,cx+.65,8.88,9.19,eye)
                if mode=='happy':
                    for a in (cx-.65,cx+.36):
                        ink(a,a+.29,8.5,8.9,eye,.085)
            x=cx*1.5
            ink(x-.39,x+.39,7.76,8.03,'#FFA5AD')
            ink(x-.15,x-.07,7.8,8.02,'#FFCCD1',.105)
        if mode=='tight':
            ink(-.36,.36,7.69,7.85,'#AD5968')
        elif mode=='happy' or plain:
            ink(-.49,.49,7.56,8.13,'#AC465D')
            ink(-.36,.36,7.43,7.85,'#FF8991',.11)
        else:
            # Short closed smile from the Q portrait.
            ink(-.39,.39,7.53,7.7,'#AD5968')
            ink(.27,.51,7.61,7.82,'#AD5968',.10)


def _neutral(m):
    body=m.part('body',(0,.5,3))
    body.box(-2,2,-1,2,4,7,W).box(-3,3,-2,3,3,4,'#59647A').chamfer(-3,3,-2,3,3,4)
    body.box(-2,2,-1,2,4,5,'#748198')
    for x in (-2,0):body.face(x,-2,3,v.FRONT,'#748198')
    v.arms(m,W,n=3,cuff='#59647A')
    for leg in v.legs(m,'#493043',leg=W,h=3,sole='#271E32'):
        x=leg.pivot[0]
        leg.slab(x-.51,x+.51,-.02,1.02,2.48,3,m.skin)
        leg.slab(x-.48,x+.48,-.71,-.45,.98,1.08,'#805462')
    v.head(m,'#ABB7D0',side=False,shine=False)


def _bob(m,small):
    # A single rigid bob: the inward-curled tips stop just above both shoulders.
    p=v.head(m,H,shine=False)
    p.box(-3,3,-3,-1,11,12,m.skin)
    p.box(-3,3,-2,3,14,15,H).chamfer(-3,3,-2,3,14,15)
    p.box(-3,-2,-3,-2,9,13,M).box(-2,-1,-3,-2,11,13,H)
    p.box(2,3,-3,-2,11,13,M)
    p.box(-4,-3,-3,-2,7,12,H).box(-3,-2,-4,-3,9,12,H)
    p.box(-2,-1,-4,-3,11,13,T).box(-1,0,-4,-3,12,13,H)
    p.box(2,3,-4,-3,11,13,H)
    # Visible ear on the tucked side, and a swept asymmetric fringe.
    p.put(3,-2,9,m.skin).put(3,-2,8,'#F2B497')
    p.slab(3.05,3.83,-2.52,-1.91,8.35,9.75,m.skin)
    p.slab(3.19,3.59,-2.58,-2.4,8.66,9.32,'#EDA697')
    p.slab(-2.75,-2.31,-3.65,-2.89,8.42,9.4,T)
    p.slab(-1.28,-.5,-3.42,-2.91,11.6,12.3,H)
    p.slab(1.61,2.33,-3.32,-2.91,11.48,12.22,H)
    p.box(-4,4,2,3,7,9,M).box(-3,3,3,4,7,9,D)
    for side in (-1,1):
        x=-5 if side<0 else 4
        p.box(x,x+1,-1,3,8,12,H)
        p.box(x,x+1,0,3,7,8,M)
        p.box(x,x+1,0,2,12,13,T)
        p.face(x,-1,8,v.FRONT,M).face(x,-1,11,v.FRONT,T)
        d=v.NX if side<0 else v.PX
        for y in range(-1,3):
            p.face(x,y,10+int(y in (0,1)),d,T)
            p.face(x,y,8,d,M if y%2 else H)
    # A dark shallow part and a broken highlight arc, legible from above.
    for y in range(-2,3):
        p.face(0,y,14,v.TOP,M if y<2 else H)
        p.face(-1,y,14,v.TOP,T if y<=0 else H)
    for x,y in ((-3,0),(-2,-1),(-1,-2),(1,-2),(2,-1),(2,0)):
        p.face(x,y,14,v.TOP,L if x in (-2,1) else T)
    for x in range(-3,3):
        p.face(x,3,11+(x in (-2,-1,0)),v.BACK,T)
        p.face(x,3,8,v.BACK,M if x%2 else H)
    p.face(-3,-4,10,v.FRONT,T).face(2,-4,11,v.FRONT,M)
    if not small:
        p.slab(-2.91,-2.52,-4.06,-3.91,10.34,11.42,L)
        p.slab(-1.87,-1.51,-4.06,-3.91,11.74,12.26,L)
        p.slab(.34,.61,-3.06,-2.91,12.07,12.95,D)
        p.slab(-4.16,-3.8,-2.51,-1.85,8.26,10.7,T)
        p.slab(-3.82,-3.51,-3.12,-2.91,7.39,9.18,M)


def _tracksuit(m,small):
    body=m.part('body',(0,.5,3))
    body.box(-2,2,-1,2,3,7,W).box(-2,2,-1,2,3,4,B)
    body.box(-2,2,-1,2,6,7,B).box(-1,1,-1,1,6,7,W)
    body.slab(-2,2,-1.03,2.03,3.56,4.28,W)
    body.slab(-2,2,-1.06,2.06,3.34,3.61,N)
    body.slab(-.58,.58,-1.08,-.96,3.47,6.98,Q)
    arms=v.arms(m,B,n=3,cuff=B)
    legs=v.legs(m,W,leg=B,h=3,sole=PAL['sole'])
    for sign,arm,leg in zip((1,-1),arms,legs):
        def band(p,a,b,y0,y1,z0,z1,c):
            x0,x1=(a,b) if sign>0 else (-b,-a)
            p.slab(x0,x1,y0,y1,z0,z1,c)
        # Raglan shoulder seam, open zipper, stood-up collar and pocket welt.
        band(body,.54,.67,-1.135,-.96,3.37,6.48,S)
        band(body,.67,1.42,-1.17,-.94,6.19,6.95,R)
        band(body,.82,1.7,-1.13,-.94,5.97,6.31,B)
        band(body,1.4,1.93,-1.1,-.94,4.24,4.46,B)
        if not small:
            band(body,1.67,1.93,-1.11,-.96,4.4,4.79,B)
            band(body,1.69,2,-1.06,2.06,5.66,6.55,B)
        # Full trousers curve toward the centre; never use the skirt template.
        band(leg,.29,1.33,-.11,1.11,1,3,B)
        band(leg,.42,2.02,-.16,1.16,1,1.29,N)
        band(leg,.52,1.48,-.98,.93,.02,.94,W)
        band(leg,.45,1.45,-1.07,1.07,0,.28,PAL['sole'])
        band(arm,2,3.06,-.08,1.08,4.6,5.21,N)
        band(arm,2,3.02,-.02,1.02,5.18,5.59,B)
        for y in ((.12,.55) if not small else (.31,)):
            w=.19 if not small else .35
            band(arm,2.94,3.08,y,y+w,5.19,6.99,W)
            band(leg,1.95,2.08,y,y+w,1.15,3,W)
        band(arm,2.69,2.92,-.07,.14,5.27,6.94,W)
        band(leg,1.72,1.91,-.08,.14,1.33,2.97,W)
        if not small:
            for y in (-.78,-.47):band(leg,1.11,1.8,y,y+.14,.97,1.06,S)
            band(arm,2.1,2.9,-.12,.13,4.94,5.07,R)


def build_tier(tier='leader'):
    if tier not in ('base','leader','mini'):
        raise ValueError('tier must be base, leader or mini')
    plain=tier=='base'; small=tier=='mini'
    m=v.Model('base' if plain else 'doubao',hz=7,skin=PAL['skin'])
    m.pal=PAL.copy()
    _face(m,tier=='leader',plain)
    if plain:
        _neutral(m)
    else:
        _tracksuit(m,small)
        _bob(m,small)
    return m


def build(team=None, *, mini=False):
    # Renderer handles team colours on a fresh model, not on shared mesh data.
    model = build_tier('mini' if mini else 'leader')
    model.key = KEY
    return model
