"""Flash Campus V2 · kimi. Published from reviewed source SHA-256 3f00189861ed6c96932d6d8135cfb3dd031ecda3a4eaed1a2a3c2c0399b8eeb9."""
import voxkit as v
KEY='flash_kimi_v2'
LABEL='Kimi'
COLOR='#85ABD2'
NOTES=('Flash Campus', 'Leader / Mini', 'V2')

PAL = dict(hair='#E0E4FA', hair_d='#8188B3', hair_hi='#FAFCFF', mid='#BDC4E4', tip='#A7B1D8',
           skin='#FFE4D6', eye='#202048', navy='#202743', fold='#39496E', white='#FAFAFF',
           trim='#BFC8DC', tie='#224BB9', blue='#44C4FC', shoe='#392C39', sole='#211D30')
H,D,L,M,T = (PAL[k] for k in ('hair','hair_d','hair_hi','mid','tip'))
N,F,W,S,B,I = (PAL[k] for k in ('navy','fold','white','trim','tie','blue'))


def _faces(m,leader):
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
        else:
            ink(-.49,.49,7.56,8.13,'#AC465D')
            ink(-.36,.36,7.43,7.85,'#FF8991',.11)


def _uniform(m,plain,small):
    p=m.part('body',(0,.5,3))
    dark,pleat=('#59647A','#748198') if plain else (N,F)
    p.box(-2,2,-1,2,4,7,W if plain else N).box(-3,3,-2,3,3,4,dark).chamfer(-3,3,-2,3,3,4)
    p.box(-2,2,-1,2,4,5,pleat if plain else N)
    for x in (-2,0):p.face(x,-2,3,v.FRONT,pleat)
    arms=v.arms(m,W if plain else N,n=3,cuff=dark)
    for leg in v.legs(m,'#493043' if plain else PAL['shoe'],leg=W,h=3,sole='#271E32' if plain else PAL['sole']):
        x=leg.pivot[0]
        leg.slab(x-.51,x+.51,-.02,1.02,2.48,3,m.skin)
        leg.slab(x-.48,x+.48,-.71,-.45,.98,1.08,'#805462')
    if plain:return
    # White blouse, piped lapels, sapphire bow and pendant, checked skirt.
    p.slab(-.5,.5,-1.08,-.95,4.2,6.95,W)
    for sign,arm in zip((1,-1),arms):
        def sew(a,b,z,h,c,y=-1.13):
            x,x1=(a,b) if sign>0 else (-b,-a)
            p.slab(x,x1,y,-.95,z,h,c)
        sew(.5,1,6.45,6.95,W)
        sew(1,1.35,6.2,6.75,S)
        sew(.75,1.1,5.5,6.25,S)
        sew(.5,.8,4.8,5.6,S)
        sew(.22,1.05,5.85,6.45,B,-1.35)
        sew(.65,1.05,5.85,6.07,'#162F82',-1.38)
        sew(.22,.6,5.3,5.9,'#3760C9',-1.32)
        sew(1.25,1.85,4.55,4.72,F)
        x=arm.pivot[0]
        arm.slab(x-.5,x+.5,-.08,1.06,5,5.24,W)
        arm.slab(x-.5,x+.5,-.08,1.06,5.4,5.52,S)
    p.slab(-.28,.28,-1.42,-.95,5.7,6.28,S)
    p.slab(-.19,.19,-1.48,-.95,5.8,6.18,I)
    for x in (-1.6,-.6,.4,1.4):p.slab(x,x+.12,-2.05,-1.94,3,4,'#637399')
    p.slab(-2,2,-2.08,-1.95,3.38,3.5,'#53668D')
    if not small:
        # Travel flute stowed alongside the outside of the hand. No spanning two joints.
        a=arms[1]
        a.slab(-3.47,-3,-.25,.19,3.55,6.7,'#8795AD')
        a.slab(-3.37,-3.19,-.32,.1,3.55,6.7,'#F7FFFF')
        for z in (3.68,4.24,4.68,5.12,5.56,6.45):a.slab(-3.55,-3.03,-.38,.12,z,z+.14,S)
        a.slab(-3.37,-3.19,-.36,.1,6,6.2,N)


def _crown(m,small):
    p=v.head(m,H,bangs=(-3,-1,0,2),shine=False)
    p.box(-4,4,-3,4,12,14,H).chamfer(-4,4,-3,4,12,14)
    p.box(-3,3,-2,3,14,15,H).chamfer(-3,3,-2,3,14,15)
    p.box(-2,-1,-1,0,15,17,M).box(-1,1,-1,0,16,17,H)
    p.face(-2,-1,16,v.FRONT,L).face(0,-1,16,v.FRONT,T)
    p.slab(.55,1,-.95,-.05,15.5,16.1,M)
    for x,z in zip(range(-3,3),(10,11,10,10,11,11)):
        p.box(x,x+1,-4,-3,z,13,H).put(x,-4,z,M)
        p.face(x,-4,12,v.FRONT,L if x in (-3,-1,0) else H)
    p.slab(-.6,.45,-4.05,-3.5,9.5,10.4,M)
    for x,y in ((-3,0),(-2,-1),(-1,-1),(0,-2),(1,-1),(2,0)):
        p.face(x,y,14,v.TOP,L)
    for x in range(-3,3):p.face(x,3,12+(x%3==0),v.BACK,M)
    for x in (-4,3):
        for y,z in ((-1,12),(0,12),(1,11),(2,10)):
            p.face(x,y,z,v.NX if x<0 else v.PX,L)
    # Enamel K with a cyan star at the upper right and a crescent along its foot.
    def plate(a,b,z,h,c,depth=4.38):p.slab(a,b,-depth,-3.72,z,h,c)
    plate(1,3.75,11.25,14,'#F2F6FF',4.22)
    plate(1.25,1.85,11.65,13.85,'#12172D')
    plate(1.65,2.4,12.45,13,'#12172D')
    for a,z in ((2.15,12.9),(2.55,13.3),(2.15,12.05),(2.55,11.65)):
        plate(a,a+.62,z,z+.55,'#12172D')
    plate(1,3.5,11.08,11.48,D,4.43)
    plate(1.35,3.25,11.3,11.62,W,4.49)
    for a in (.75,3.25):plate(a,a+.5,11.42,11.95,W,4.49)
    plate(3,3.65,13.3,14.55,'#058AE3',4.48)
    plate(2.72,3.95,13.65,14.2,'#058AE3',4.48)
    plate(3.1,3.55,13.65,14.2,I,4.55)


def _locks(m,small):
    back=m.part('hairback',(0,3.5,9))
    for x in range(-4,4):
        z=(5 if small else 3)+(0,1,0,1,0,0,1,0)[x+4]
        back.box(x,x+1,4,5,z,12,M if x%3 else H)
        back.put(x,4,z,T).face(x,4,9+(x%3==0),v.BACK,H if x%2 else L)
    # Long waves flaring outward behind each shoulder; double braids in front.
    for sign,label in ((1,'tailL'),(-1,'tailR')):
        def span(a,b):return (a,b) if sign>0 else (-b,-a)
        back.box(*span(4,5),2,5,5 if small else 3,11,H)
        back.box(*span(4,5),1,3,7,10,M)
        if not small:
            back.box(*span(5,6),2,4,4,8,M)
            back.box(*span(5,6),1,3,4,6,L)
            back.box(*span(4,5),1,3,3,5,T)
        strand=m.part(label,(sign*3.5,-2.5,9))
        end=7 if small else 6
        strand.box(*span(3,4),-3,-2,end,11,M)
        for i,z in enumerate(range(end,11)):
            a=3.15 if i%2 else 3
            strand.slab(*span(a,a+.85),-3.22,-2.75,z+.1,z+.9,H if i%2 else L)
        strand.slab(*span(3,4),-3.26,-2.74,end+.7,end+.95,D)


def build_tier(tier='leader'):
    if tier not in ('base','leader','mini'):raise ValueError(tier)
    plain,small=tier=='base',tier=='mini'
    m=v.Model('base' if plain else 'kimi',hz=7,skin=PAL['skin']);m.pal=PAL.copy()
    _uniform(m,plain,small);_faces(m,tier=='leader')
    if plain:v.head(m,'#ABB7D0',side=False,shine=False)
    else:_crown(m,small);_locks(m,small)
    return m


def build(team=None, *, mini=False):
    # Renderer handles team colours on a fresh model, not on shared mesh data.
    model = build_tier('mini' if mini else 'leader')
    model.key = KEY
    return model
