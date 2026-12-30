"""Flash Campus V2 · hy4. Published from reviewed source SHA-256 82955ef3aca468eea5a20e8d7da8abe709cf478c57d36c12d0037de9a3b2c300."""
import voxkit as v
KEY='flash_hy4_v2'
LABEL='Hy4 混元'
COLOR='#6648BE'
NOTES=('Flash Campus', 'Leader / Mini', 'V2')

PAL=dict(hair='#614595', hair_d='#403850', hair_hi='#DDD8F9', mid='#9483C0', tip='#B8AED2',
         skin='#FFE4D6', eye='#202048', shoe='#312E40', sole='#1F1A2B')
INK,PEARL='#292638','#F6F1FF'
VELVET,LILAC,PLUM='#392654','#9D80C5','#563A7F'
WHITE='#FAFAFF'


def _faces(m,leader):
    for mode in ('open','tight','happy'):
        p=m.part('face_'+mode,(0,.5,7),outline=False)
        def ink(a,b,z,w,c,depth=.09):p.slab(a,b,-3-depth,-2.95,z,w,c)
        for cx in ((-1.5,1.5) if leader else (-1.56,1.56)):
            if mode=='open':
                if leader:
                    ink(cx-.5,cx+.5,8,10,'#613F92',.11)
                    x=cx+.22 if cx<0 else cx-.22
                    ink(x-.2,x+.2,9.45,9.85,WHITE,.14)
                else: ink(cx-.36,cx+.36,8.05,9.84,PAL['eye'])
            else:
                ink(cx-.65,cx+.65,8.88,9.19,PAL['eye'])
                if mode=='happy':
                    for a in (cx-.65,cx+.36):ink(a,a+.29,8.5,8.9,PAL['eye'],.085)
            x=cx*1.5
            ink(x-.39,x+.39,7.76,8.03,'#FFA5AD')
            ink(x-.15,x-.07,7.8,8.02,'#FFCCD1',.105)
        if mode=='happy':
            ink(-.49,.49,7.56,8.13,'#AC465D');ink(-.36,.36,7.43,7.85,'#FF8991',.11)
        else: ink(-.36,.36,7.65,7.83,'#B65773')


def _uniform(m,plain,mini):
    b=m.part('body',(0,.5,3))
    dark,pleat=('#59647A','#748198') if plain else (VELVET,PLUM)
    b.box(-2,2,-1,2,4,7,WHITE).box(-3,3,-2,3,3,4,dark).chamfer(-3,3,-2,3,3,4)
    b.box(-2,2,-1,2,4,5,pleat)
    for x in (-2,0):b.face(x,-2,3,v.FRONT,pleat)
    arms=v.arms(m,WHITE,n=3,cuff=dark if plain else WHITE)
    for leg in v.legs(m,'#493043' if plain else PAL['shoe'],leg=WHITE,h=3,sole='#271E32' if plain else PAL['sole']):
        x=leg.pivot[0]
        leg.slab(x-.51,x+.51,-.02,1.02,2.48,3,m.skin)
        leg.slab(x-.48,x+.48,-.71,-.45,.98,1.08,'#805462' if plain else '#666078')
    if plain:return
    for arm in arms:
        x=arm.pivot[0]
        for z in (5,5.35):arm.slab(x-.5,x+.5,-.045,1.045,z,z+.125,VELVET)
    b.slab(-2,2,-2.045,-1.9,3.18,3.31,LILAC)
    b.slab(-2,2,-1.1,-.9,4,4.25,VELVET)
    for x in (-1.8,-.8,.2,1.2):b.slab(x,x+.15,-2.035,-1.85,3.04,3.96,'#735799')
    # Mandarin collar and frog closures over the penguin's head.
    for a in (-1,.25):b.slab(a,a+.75,-1.1,-.9,6.75,7,VELVET)
    b.slab(-.5,.5,-1.2,-.9,6.5,6.75,PLUM)
    _penguin(b,mini)


def _penguin(b,mini):
    # A frontal relief: neither hands nor the collar need an extra joint.
    def panel(x0,x1,z0,z1,c,depth):b.slab(x0,x1,-depth,-.95,z0,z1,c)
    soot='#19182A'; grey='#A19EB7'; down='#D8D6E4'
    panel(-1,1,4,5.25,grey,2.15)
    panel(-.75,.75,4,5,down,2.25)
    for a in (-1.5,1):panel(a,a+.5,4.5,5.25,grey,1.95)
    panel(-1,1,5,6.25,soot,2.35)
    panel(-.75,.75,6.25,6.5,soot,2.35)
    panel(-.75,.75,5,5.5,WHITE,2.45)
    for a in (-.75,.25):
        panel(a,a+.5,5.25,6,WHITE,2.45)
        panel(a+.125,a+.375,5.5,5.8,soot,2.52)
        if not mini:panel(a,a+.5,4,4.25,soot,2.35)
    panel(-.25,.25,5.25,5.5,'#E8A14F',2.55)


def _pin(p,mini):
    # Cobalt, aqua and ice enamel. Blocky round silhouette with a curling wave.
    rim='#2C3E99'; cobalt='#0056DE'; sky='#00B8FF'; foam='#B6F4FF'
    def dot(a,b,z,t,c,d=4.3):p.slab(a,b,-d,-3.8,z,t,c)
    p.box(2,4,-4,-2,11,14,PEARL)
    dot(1.5,4,11.75,14.25,rim)
    dot(1.25,4.25,12.25,13.75,rim)
    dot(1.75,3.75,12,14,cobalt,4.45)
    dot(1.5,4,12.5,13.5,cobalt,4.45)
    dot(1.5,2.5,13,13.5,foam,4.55)
    dot(1.75,3,13.5,14,foam,4.55)
    dot(2.25,2.75,12.5,13.5,foam,4.55)
    dot(2.5,3.25,12,12.5,sky,4.56)
    dot(3,3.75,12.5,13,sky,4.56)
    dot(3.25,3.75,13,13.75,sky,4.56)
    # Violet bow with two pearl drops, anchored to the bottom of the brooch.
    dot(2,4,11,11.75,VELVET)
    dot(2,2.75,11,11.5,PLUM,4.4);dot(3.25,4,11.25,11.75,PLUM,4.4)
    dot(2.75,3.25,11.25,11.75,LILAC,4.5)
    for x,z in ((2.5,9.75),(3.5,10)):
        dot(x,x+.25,z,11.25,PLUM,4.35)
        if not mini:dot(x,x+.25,z-.75,z,WHITE,4.4)


def _head(m,mini):
    p=v.head(m,INK,bangs=(-3,-1,0,2),shine=False)
    p.box(-4,4,-3,4,12,14,INK).chamfer(-4,4,-3,4,12,14)
    p.box(-3,3,-2,3,14,15,INK).chamfer(-3,3,-2,3,14,15)
    p.boxm(4,5,-2,3,8,12,INK).boxm(4,5,0,3,12,13,INK)
    for x,z in zip(range(-3,3),(10,11,10,10,11,10)):p.box(x,x+1,-4,-3,z,13,INK)
    for side in (-1,1):
        shade=PAL['hair_d'] if side<0 else PAL['tip']
        hi='#64566F' if side<0 else '#FFFFFF'
        x=-3 if side<0 else 2
        p.slab(x,x+1,-3.9,-2.95,9.5,10.5,shade)
        p.slab(-.75 if side<0 else 0,0 if side<0 else .75,-4.05,-3.5,9.75,10.5,shade)
        p.face(x,-4,11,v.FRONT,hi).face(x-side,-4,12,v.FRONT,hi)
        p.face(x,0,14,v.TOP,hi).face(x-side,-1,14,v.TOP,hi)
        for y,z in ((-1,10),(0,11),(1,11),(2,10)):
            p.face(-5 if side<0 else 4,y,z,v.NX if side<0 else v.PX,shade)
    p.tint(0,5,-4,4,7,15,PEARL,only=INK)
    # Single dark curved antenna on the part line, unlike paired ears.
    p.box(-2,-1,-1,0,15,17,INK).box(-1,1,-1,0,16,17,INK)
    p.slab(.65,1.3,-.95,-.05,15.65,16.5,PAL['hair_d'])
    _pin(p,mini)


def _waves(m,mini):
    h=m.part('hairback',(0,3.5,9))
    low=5 if mini else 3
    for side in (-1,1):
        silk=INK if side<0 else PEARL
        shadow=PAL['hair_d'] if side<0 else PAL['tip']
        shine='#665875' if side<0 else PAL['hair_hi']
        for j in range(5):
            x=j if side>0 else -1-j
            z=low+(1,0,1,0,2)[j]
            h.box(x,x+1,4,5,z,12 if j<3 else 11,silk)
            h.face(x,4,z,v.BACK,shadow).face(x,4,9-j%2,v.BACK,shine)
            if j in (1,3):h.put(x,5,z+1,shine).put(x,5,z+2,silk)
        # Turn the hair around the temple and fan it out at the tips.
        def wing(a,b,c,d,e,f,tint):
            l,r=(a,b) if side>0 else (-b,-a)
            h.box(l,r,c,d,e,f,tint)
        wing(3,5,3,4,low+1,11,silk)
        wing(4,5,1,3,low,8,shadow)
        if not mini:
            wing(5,6,1,4,4,8,silk)
            wing(5,6,1,3,4,5,shine)
            wing(5,6,2,4,8,9,shadow)


def build_tier(tier='leader'):
    if tier not in ('base','leader','mini'):raise ValueError(tier)
    plain=tier=='base';mini=tier=='mini'
    m=v.Model('base' if plain else 'hy4',hz=7,skin=PAL['skin']);m.pal=PAL.copy()
    _uniform(m,plain,mini);_faces(m,tier=='leader')
    if plain:v.head(m,'#ABB7D0',side=False,shine=False)
    else:_head(m,mini);_waves(m,mini)
    return m


def build(team=None, *, mini=False):
    # Renderer handles team colours on a fresh model, not on shared mesh data.
    model = build_tier('mini' if mini else 'leader')
    model.key = KEY
    return model
