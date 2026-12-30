"""Flash Campus V2 · step. Published from reviewed source SHA-256 216c57cb6accc92c7971d0e2a371898a683a256143232f8fff5fa531e9f3087e."""
import voxkit as v
KEY='flash_step_v2'
LABEL='Step 阶跃'
COLOR='#0AB9E9'
NOTES=('Flash Campus', 'Leader / Mini', 'V2')

PAL=dict(hair='#86D0FF',hair_d='#3E77B3',hair_hi='#D4F6FF',mid='#60A9E8',tip='#A8E5FF',
         skin='#FFE4D6',eye='#202048',navy='#1C2C50',fold='#34466C',white='#FAFAFF',shade='#C7D6F6',
         tie='#3063AD',ice='#79BFFF',shoe='#285291',sole='#E1EDFF')
H,D,L,M,T=(PAL[k] for k in ('hair','hair_d','hair_hi','mid','tip'))
N,F,W,S,B,I=(PAL[k] for k in ('navy','fold','white','shade','tie','ice'))


def _faces(m,leader):
    for mode in ('open','tight','happy'):
        p=m.part('face_'+mode,(0,.5,7),outline=False)
        def ink(x,x2,z,z2,c,depth=.09):p.slab(x,x2,-3-depth,-2.95,z,z2,c)
        for cx in ((-1.5,1.5) if leader else (-1.56,1.56)):
            if mode=='open':
                if leader:
                    ink(cx-.5,cx+.5,8,10,'#2349AB',.11)
                    x=cx+.22 if cx<0 else cx-.22
                    ink(x-.2,x+.2,9.45,9.85,W,.14)
                else:ink(cx-.36,cx+.36,8.05,9.84,PAL['eye'])
            else:
                ink(cx-.65,cx+.65,8.88,9.19,PAL['eye'])
                if mode=='happy':
                    for a in (cx-.65,cx+.36):ink(a,a+.29,8.5,8.9,PAL['eye'],.085)
            x=cx*1.5
            ink(x-.39,x+.39,7.76,8.03,'#FFA5AD')
            ink(x-.15,x-.07,7.8,8.02,'#FFCCD1',.105)
        if mode=='tight':ink(-.36,.36,7.69,7.85,'#AD5968')
        else:
            ink(-.49,.49,7.56,8.13,'#AC465D')
            ink(-.36,.36,7.43,7.85,'#FF8991',.11)


def _kit(m,plain,small):
    skirt,pleat=('#59647A','#748198') if plain else (N,F)
    p=m.part('body',(0,.5,3))
    p.box(-2,2,-1,2,4,7,W).box(-3,3,-2,3,3,4,skirt).chamfer(-3,3,-2,3,3,4)
    p.box(-2,2,-1,2,4,5,pleat)
    for x in (-2,0):p.face(x,-2,3,v.FRONT,pleat)
    arms=v.arms(m,W,n=3,cuff=skirt if plain else W)
    legs=v.legs(m,'#493043' if plain else PAL['shoe'],leg=W,h=3,sole='#271E32' if plain else PAL['sole'])
    for leg in legs:
        x=leg.pivot[0]
        leg.slab(x-.51,x+.51,-.02,1.02,2.48,3,m.skin)
        if plain:
            leg.slab(x-.48,x+.48,-.71,-.45,.98,1.08,'#805462')
            continue
        for z in (2.08,2.3):leg.slab(x-.53,x+.53,-.03,1.03,z,z+.1,B)
        leg.slab(x-.53,x+.53,-1.03,-.54,.36,.77,W)
        leg.slab(x-.3,x+.3,-.55,-.19,.93,1.05,S)
    _faces(m,not plain and not small)
    if plain:return
    # Open white warm-up jacket, cobalt yoke and twin sleeve tape.
    p.box(-2,2,-1,2,6,7,B).box(-1,1,-1,0,6,7,N)
    p.box(-2,2,-1,2,4,5,W)
    p.slab(-2,2,1.87,2.4,5.88,6.96,S)
    p.slab(-1.66,1.66,2.15,2.48,6.36,6.96,W)
    for side,arm in zip((1,-1),arms):
        def patch(a,b,z,t,c,front=-1.1):
            x,x2=(a,b) if side>0 else (-b,-a)
            p.slab(x,x2,front,-.95,z,t,c)
        patch(1.44,1.66,4.05,6.9,S)
        patch(1.5,2,4.04,4.36,B)
        patch(.29,1.21,6.21,6.39,W,-1.13)
        patch(.3,.89,5.96,6.22,N,-1.15)
        patch(.15,.55,5.4,5.91,B,-1.17)
        patch(.39,.81,5.14,5.6,'#477DC4',-1.18)
        x=arm.pivot[0]
        arm.put(int(x-.5),0,6,B)
        arm.slab(x-.5,x+.5,-.06,1.06,5,5.29,B)
        for a in (.05,.34):
            arm.slab(x-.49+a,x-.36+a,-.08,.05,5.3,6.68,B)
            x0,x1=(2.96,3.08) if side==1 else (-3.08,-2.96)
            arm.slab(x0,x1,a,a+.14,5.3,6.68,B)
    p.slab(-.3,.3,-1.26,-.93,5.76,6.22,N).slab(-.3,.3,-1.29,-.96,5.86,5.98,S)
    if not small:
        for x in (-1.68,-.82,.06,.94,1.76):p.slab(x,x+.11,-2.06,-1.94,3.05,3.92,'#566888')
    # Right-hand relay baton: compact grip and silver ferrules, attached to armB.
    arm=arms[1];lo,hi=(4.1,6.36) if small else (3.6,6.92)
    arm.slab(-3.8,-2.89,.02,.88,4.18,4.89,m.skin)
    arm.slab(-4.08,-3.34,-.37,.32,lo,hi,'#17488F')
    arm.slab(-3.93,-3.76,-.42,-.32,lo+.2,hi-.2,I)
    for z in (lo,hi-.23):arm.slab(-4.11,-3.31,-.4,.35,z,z+.23,'#B6C5E0')


def _crown(m,small):
    p=v.head(m,H,bangs=(-3,-1,0,2),shine=False)
    p.box(-4,4,-3,4,12,14,H).chamfer(-4,4,-3,4,12,14)
    p.box(-3,3,-2,3,14,15,H).chamfer(-3,3,-2,3,14,15)
    for x,z in zip(range(-3,3),(10,11,10,10,11,11)):
        p.box(x,x+1,-4,-3,z,13,H).put(x,-4,z,M)
        p.put(x,-4,12,T if x in (-3,-2,0,1) else H)
    p.slab(-.32,.77,-4.12,-3.8,9.7,11.52,H)
    p.slab(-2.62,-1.54,-4.08,-3.86,11.87,12.28,L)
    p.slab(-.48,.25,-4.1,-3.8,12.14,12.51,L)
    p.boxm(3,4,-3,-1,8,13,H).boxm(4,5,-2,0,9,12,M)
    p.box(3,4,-3,-2,7,9,M).put(-4,-3,8,M)
    p.face(3,-3,8,v.FRONT,T).put(-4,-3,9,H)
    for x,y in ((-3,0),(-2,-1),(-1,-1),(0,-2),(1,-2),(2,-1),(2,0)):
        p.face(x,y,14,v.TOP,L if x in (-2,1) else T)
    for x in range(-3,3):
        p.face(x,3,12+(x%3==0),v.BACK,T)
        p.face(x,3,9,v.BACK,M if x%2 else H)
        p.face(x,3,8,v.BACK,D if x%2 else M)
    # Crescent forelock and white/blue bow at the high tie.
    p.box(-2,-1,-1,0,15,17,H).box(-1,1,-1,0,16,17,T).face(-2,-1,16,v.TOP,L)
    p.slab(.76,1.49,-.94,-.08,15.73,16.58,M)
    p.box(1,4,2,4,13,15,B).box(1,2,2,4,15,16,W).box(3,5,2,4,14,15,W)
    p.put(2,2,14,N).put(3,2,14,S).put(4,2,14,B)
    p.slab(3.75,4.77,2.48,3.22,12.79,14.5,S)
    # Enamel stepped S: outline, porcelain rim, alternating blue insets.
    p.box(2,4,-4,-2,11,13,H)
    for grow,y,c in ((.25,-4.21,N),(.14,-4.35,W),(0,-4.5,'#1269CB')):
        for a,b,z,t in ((1.35,2.95,11.04,11.75),(2.22,2.95,11.55,13.23),(2.5,4.05,12.51,13.23)):
            p.slab(a-grow,b+grow,y,-3.88,z-grow,t+grow,c)
    p.slab(2.22,4.05,-4.55,-4.42,12.84,13.23,'#2AABFF')
    p.slab(3.6,3.92,-4.6,-4.12,13.16,13.98,W).slab(3.32,4.2,-4.62,-4.15,13.44,13.7,W)


def _pony(m,small):
    # Tail follows the head. It flares to screen right, not straight down the back.
    p=m.part('tailL',(2.5,4,13.5))
    p.box(1,4,4,6,12,15,H).box(2,4,4,6,15,16,T)
    p.box(4,6,4,6,10,15,H).box(3,5,4,6,10,12,M)
    p.box(5,7,4,6,9,13,H).box(5,7,4,6,8,10,T)
    if not small:
        p.box(6,8,4,6,8,11,H).box(7,9,4,6,9,10,T)
        p.box(5,6,4,6,6,8,M).box(6,7,4,6,7,8,T)
        p.box(4,5,4,6,7,10,M)
    for x,z in ((2,15),(3,14),(4,13),(5,11),(6,10)):
        p.face(x,4,z,v.FRONT,L).face(x,5,z,v.BACK,T)
    for x in (3,4,5):p.face(x,5,11,v.BACK,D)
    p.slab(4.2,5.02,3.65,4.2,12.3,13.95,B)
    p.slab(4.6,5.92,3.62,4.17,12.17,12.94,W)
    p.slab(5.56,6.32,3.6,4.1,11.56,12.46,S)


def build_tier(tier='leader'):
    if tier not in ('base','leader','mini'):raise ValueError(tier)
    plain=tier=='base'; small=tier=='mini'
    m=v.Model('base' if plain else 'step',hz=7,skin=PAL['skin']);m.pal=PAL.copy()
    _kit(m,plain,small)
    if plain:v.head(m,'#ABB7D0',side=False,shine=False)
    else:_crown(m,small);_pony(m,small)
    return m


def build(team=None, *, mini=False):
    # Renderer handles team colours on a fresh model, not on shared mesh data.
    model = build_tier('mini' if mini else 'leader')
    model.key = KEY
    return model
