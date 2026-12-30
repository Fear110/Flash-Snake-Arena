"""Flash Campus V2 · glm. Published from reviewed source SHA-256 b978e97f2eabf966baca0b1e6d9a036d700bf5d2af8a787853f47d531595e96a."""
import voxkit as v
KEY='flash_glm_v2'
LABEL='GLM 智谱'
COLOR='#858399'
NOTES=('Flash Campus', 'Leader / Mini', 'V2')

PAL=dict(hair='#393647',hair_d='#201F30',hair_hi='#736B82',mid='#4A465C',tip='#57536D',skin='#FFE4D6',eye='#202048',navy='#282636',fold='#424053',white='#FAFAFF',shade='#CBCDE3',tie='#607FA6',ice='#B4CEFD',shoe='#272536',sole='#161526')
H,D,L,M,T=(PAL[k] for k in ('hair','hair_d','hair_hi','mid','tip'))
N,F,W,S,B,I=(PAL[k] for k in ('navy','fold','white','shade','tie','ice'))


def _faces(m,leader):
    for mode in ('open','tight','happy'):
        p=m.part('face_'+mode,(0,.5,7),outline=False)
        def ink(x,x2,z,z2,c,depth=.09):p.slab(x,x2,-3-depth,-2.95,z,z2,c)
        for cx in ((-1.5,1.5) if leader else (-1.56,1.56)):
            if mode=='open':
                if leader:
                    ink(cx-.5,cx+.5,8,10,'#353358',.11)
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
            ink(-.42,.42,7.53,8.22,'#AD5968')
            ink(-.34,.34,7.51,8.09,'#FF979C',.11)


def _uniform(m,plain,small):
    body=m.part('body',(0,.5,3))
    dark,pleat=('#59647A','#748198') if plain else (N,F)
    body.box(-2,2,-1,2,4,7,W).box(-3,3,-2,3,3,4,dark).chamfer(-3,3,-2,3,3,4)
    body.box(-2,2,-1,2,4,5,pleat if plain else W)
    for x in (-2,0):body.face(x,-2,3,v.FRONT,pleat)
    arms=v.arms(m,W,n=3,cuff=dark)
    legs=v.legs(m,PAL['shoe'] if not plain else '#493043',leg=W if plain else '#43394C',h=3,sole=PAL['sole'] if not plain else '#271E32')
    for leg in legs:
        x=leg.pivot[0]
        if plain:leg.slab(x-.51,x+.51,-.02,1.02,2.48,3,m.skin)
        leg.slab(x-.48,x+.48,-.71,-.45,.98,1.08,'#805462' if plain else '#61586D')
    if plain:return
    for arm in arms:
        x=arm.pivot[0]
        arm.slab(x-.5,x+.5,-.04,1.04,5.3,5.5,W)
    body.box(-2,2,-1,2,6,7,N).box(-1,1,-1,0,6,7,W)
    def trim(a,b,z,t,c,y=-1.1):body.slab(a,b,y,-.96,z,t,c)
    for x in (-2,1):trim(x,x+1,6.4,6.55,S)
    trim(-1.25,-.75,6.1,6.45,N);trim(-1.25,-.35,5.65,6.15,B,-1.2)
    trim(-.8,-.3,4.85,5.9,'#4A6892',-1.17);trim(-.55,.15,5.65,6.2,I,-1.24)
    body.slab(-2,2,-2.05,-1.95,3.3,3.4,'#57576D')
    if not small:
        for x in (-1.6,-.6,.4,1.4):body.slab(x,x+.12,-2.07,-1.95,3.05,3.98,'#383649')
    # Padded applique within chest width. Silver-haired Kimi portrait with navy jacket.
    def patch(a,b,z,t,c,depth):body.slab(a,b,-depth,-.98,z,t,c)
    patch(.1,1.94,4.05,6.8,'#C8CAE0',1.56)
    patch(.2,1.85,4.16,6.68,W,1.64)
    patch(.45,1.6,5.18,6.4,'#AEB4DC',1.72)
    patch(.65,1.4,5.42,6.08,'#FFD9C8',1.76)
    patch(.6,1.2,5.96,6.32,'#E1E4FA',1.81)
    for x in (.75,1.17):patch(x,x+.14,5.63,5.87,'#2D4173',1.83)
    patch(.65,1.4,4.65,5.39,'#263257',1.8)
    patch(.9,1.15,5.05,5.39,'#597DDD',1.85)
    if not small:
        patch(1.29,1.53,6.1,6.3,N,1.86)
        for x in (.75,1.16):patch(x,x+.16,4.33,4.66,'#8B86A2',1.83)


def _mask(p):
    # Dark piped mask and two embroidered crescent eyes with three lashes each.
    rim='#151323';felt='#302939';thread='#88B0FF'
    def lay(a,b,z,t,c,y):p.slab(a,b,-y,-3.8,z,t,c)
    lay(-3,3,12,14.25,rim,4.35)
    lay(-2.5,2.5,13,14.55,rim,4.35)
    lay(-2.75,2.75,12.2,14.05,felt,4.5)
    for cx in (-1.5,1.5):
        lay(cx-1.1,cx+1.1,11.7,13,rim,4.35)
        lay(cx-.95,cx+.95,11.9,13,felt,4.5)
        lay(cx-.6,cx+.6,12.8,13.05,thread,4.62)
        for s in (-1,1):
            x=cx+.7*s
            lay(x-.2,x+.2,12.95,13.4,thread,4.62)
            lay(x-.1,x+.1,12.58,13,thread,4.62)
        lay(cx-.12,cx+.12,12.4,12.9,thread,4.62)
    # White stepped Z backed by a bow, on the wearer's left temple.
    p.slab(3,5,-3,-1.75,10.5,12.5,rim)
    for a,b,z,t in [(3.35,4.65,11.95,12.2),(4.12,4.65,11.65,12.05),(3.8,4.3,11.3,11.8),(3.35,3.95,10.95,11.45),(3.35,4.65,10.8,11.08)]:
        p.slab(a,b,-3.18,-2.95,z,t,W)
    p.slab(3.5,4.3,-2.75,-1.75,9.55,10.55,N)
    p.slab(4.2,5.35,-2.7,-1.75,9.4,10.4,F)
    p.slab(4.2,4.8,-2.85,-1.75,9.95,10.6,rim)


def _hair(m,small):
    p=v.head(m,H,bangs=(-3,-1,0,2),shine=False)
    p.box(-4,4,-3,4,12,14,H).chamfer(-4,4,-3,4,12,14)
    p.box(-3,3,-2,3,14,15,H).chamfer(-3,3,-2,3,14,15)
    p.boxm(3,4,-3,-1,8,13,M).boxm(4,5,-2,2,9,13,H)
    for x,z in enumerate((10,11,10,10,11,10),-3):
        p.box(x,x+1,-4,-3,z,13,H).put(x,-4,z,T)
        p.face(x,-4,11,v.FRONT,L if x in (-2,0) else M)
    p.slab(-.5,.5,-4.04,-3.8,9.58,10.18,T)
    for x,y in ((-3,0),(-2,-1),(-1,-1),(0,-2),(1,-2),(2,-1),(2,0)):
        p.face(x,y,14,v.TOP,L if x in (-2,1) else T)
    p.box(-2,-1,-1,0,15,17,M).box(-1,1,-1,0,16,17,H)
    p.slab(.5,1,-.95,-.05,15.55,16.1,T)
    for sign in (-1,1):
        for y,z in ((-2,11),(-1,12),(0,12),(1,11)):
            p.face(4 if sign>0 else -5,y,z,v.PX if sign>0 else v.NX,T)
    _mask(p)
    back=m.part('hairback',(0,3.5,9))
    z0=5 if small else 2
    back.box(-4,4,4,5,z0+1,12,H).box(-3,3,3,4,z0+1,8,D)
    for x in range(-4,4):
        start=z0+(0,1,0,1,1,0,1,0)[x+4]
        back.box(x,x+1,4,5,start,10,M if x in (-3,0,2) else H)
        back.put(x,4,start,T).face(x,4,9+(x%3==0),v.BACK,T)
    for s in (-1,1):
        def lock(a,b,y,y2,z,t,c):back.box(a if s>0 else -b,b if s>0 else -a,y,y2,z,t,c)
        lock(3,4,3,4,z0+1,11,D)
        lock(4,5,2,5,z0+1,10,H)
        lock(4,5,1,3,z0+1,8,M)
        if not small:
            lock(5,6,2,4,4,7,M);lock(5,6,2,4,3,4,T)


def build_tier(tier='leader'):
    if tier not in ('base','leader','mini'):raise ValueError(tier)
    plain=tier=='base';small=tier=='mini'
    m=v.Model('base' if plain else 'glm',hz=7,skin=PAL['skin']);m.pal=PAL.copy()
    _uniform(m,plain,small);_faces(m,tier=='leader')
    if plain:v.head(m,'#ABB7D0',side=False,shine=False)
    else:_hair(m,small)
    return m


def build(team=None, *, mini=False):
    # Renderer handles team colours on a fresh model, not on shared mesh data.
    model = build_tier('mini' if mini else 'leader')
    model.key = KEY
    return model
