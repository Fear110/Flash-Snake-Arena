"""Flash Campus V2 · qwen. Published from reviewed source SHA-256 48ea1e34d970074a500e99acfed0e6d80fc748592d7c6a759643aa39d9c0c903."""
import voxkit as v
KEY='flash_qwen_v2'
LABEL='Qwen 千问'
COLOR='#9756E6'
NOTES=('Flash Campus', 'Leader / Mini', 'V2')

PAL = dict(hair='#8663CB',hair_d='#4B358C',hair_hi='#D7B7FF',mid='#684CB2',tip='#AB91F5',
           skin='#FFE4D6',eye='#54288F',white='#FFFAFF',cape='#353054',lining='#524378',
           gold='#F9CE72',spark='#FFF3B3',skirt='#7061B8',pleat='#A598EC',violet='#8950CA',
           shoe='#493043',sole='#271E32')
H,D,L,M,T=(PAL[k] for k in ('hair','hair_d','hair_hi','mid','tip'))
W,C,R,G,S,K,P,B=(PAL[k] for k in ('white','cape','lining','gold','spark','skirt','pleat','violet'))


def _faces(m,leader,plain):
    for mode in ('open','tight','happy'):
        p=m.part('face_'+mode,(0,.5,7),outline=False)
        def ink(a,b,z,t,col,depth=.09):
            p.slab(a,b,-3-depth,-2.95,z,t,col)
        for cx in ((-1.5,1.5) if leader else (-1.56,1.56)):
            eye='#202048' if plain else '#321846'
            if mode=='open':
                if leader:
                    ink(cx-.5,cx+.5,8,10,PAL['eye'],.11)
                    hx=cx+.22 if cx<0 else cx-.22
                    ink(hx-.2,hx+.2,9.45,9.85,'#FFFFFF',.14)
                else:
                    ink(cx-.36,cx+.36,8.05,9.84,eye)
            else:
                ink(cx-.65,cx+.65,8.88,9.19,eye)
                if mode=='happy':
                    for a in (cx-.65,cx+.36):ink(a,a+.29,8.5,8.9,eye,.085)
            x=cx*1.5
            ink(x-.39,x+.39,7.76,8.03,'#FFA5AD')
            ink(x-.15,x-.07,7.8,8.02,'#FFCCD1',.105)
        if mode=='tight':ink(-.36,.36,7.69,7.85,'#AD5968')
        else:
            ink(-.49,.49,7.56,8.13,'#AC465D')
            ink(-.36,.36,7.43,7.85,'#FF8991',.11)


def _uniform(m,plain,mini):
    p=m.part('body',(0,.5,3))
    dark,light=('#59647A','#748198') if plain else (K,P)
    fabric='#FAFAFF' if plain else W
    p.box(-2,2,-1,2,4,7,fabric).box(-3,3,-2,3,3,4,dark).chamfer(-3,3,-2,3,3,4)
    p.box(-2,2,-1,2,4,5,light)
    for x in (-2,0):p.face(x,-2,3,v.FRONT,light)
    arms=v.arms(m,fabric,n=3,cuff=dark if plain else '#F0E9FF')
    legs=v.legs(m,PAL['shoe'],leg=fabric,h=3,sole=PAL['sole'])
    for leg in legs:
        x=leg.pivot[0]
        leg.slab(x-.51,x+.51,-.02,1.02,2.48,3,m.skin)
        leg.slab(x-.48,x+.48,-.71,-.45,.98,1.08,'#805462')
    if plain:return
    # Cape folds around the shoulders behind the swing plane of each sleeve.
    p.box(-4,4,2,3,3,7,C).box(-3,3,1,2,5,7,R)
    p.boxm(3,4,1,2,3,7,C)
    if not mini:p.boxm(4,5,1,3,3,5,R)
    for s in (1,-1):
        def stitch(a,b,z,t,color,front=.85,back=1.1):
            left,right=(a,b) if s==1 else (-b,-a)
            p.slab(left,right,front,back,z,t,color)
        # Paired gold piping and stars, with an exposed white blouse and lilac bow.
        stitch(3.1,3.32,3.25,6.85,G)
        stitch(3.1,4 if mini else 5,3.12,3.32,G,.82)
        stitch(3.5,3.78,3.55,4.45,S,.78)
        stitch(3.25,4,3.85,4.1,S,.76)
        if not mini:
            stitch(4.65,4.85,3.25,4.85,G)
            stitch(3.32,3.6,5.25,5.55,G)
            stitch(3.32,3.6,6.05,6.35,G)
        stitch(.2,1.25,5.95,6.75,B,-1.22,-.95)
        stitch(.85,1.25,6.4,6.75,P,-1.26,-.95)
        stitch(.33,.86,5.45,6.1,B,-1.16,-.95)
        stitch(.63,1.09,5.22,5.65,P,-1.19,-.95)
    p.slab(-.34,.34,-1.36,-.95,6,6.66,P)
    p.slab(-.14,.14,-1.4,-.95,6.2,6.49,S)
    p.slab(-2,2,-2.05,-1.94,3.16,3.28,'#E2CAFF')
    if not mini:
        for x in (-1.63,-.63,.37,1.37):p.slab(x,x+.12,-2.09,-1.96,3.02,3.97,'#534393')
        p.slab(-2,2,-2.06,-1.94,3.66,3.74,'#C0ABF2')


def _crown(m,mini):
    p=v.head(m,H,bangs=(-3,-1,0,2),shine=False)
    p.box(-4,4,-3,4,12,14,H).chamfer(-4,4,-3,4,12,14)
    p.box(-3,3,-2,3,14,15,H).chamfer(-3,3,-2,3,14,15)
    for x,z in zip(range(-3,3),(10,11,10,10,11,10)):
        p.box(x,x+1,-4,-3,z,13,H).put(x,-4,z,M)
        p.face(x,-4,11+(x in (-3,2)),v.FRONT,L if x in (-1,2) else T)
    p.boxm(3,4,-3,-1,8,13,M).boxm(3,4,-3,-2,10,12,H)
    p.boxm(4,5,0,2,9,12,H).boxm(4,5,0,1,9,10,T)
    for x in range(-3,3):
        p.face(x,-1 if abs(x)<2 else 0,14,v.TOP,L if x in (-2,1) else T)
        p.face(x,3,12+(x%2),v.BACK,T)
    p.box(-2,-1,-1,0,15,17,H).box(-1,1,-1,0,16,17,T)
    p.face(-2,-1,16,v.TOP,L)
    p.slab(.5,1,-1,0,15.5,16.2,M)
    p.slab(-.55,.55,-4.05,-3,9.62,10.27,M)
    _qwen_pin(p,mini)


def _qwen_pin(p,mini):
    # The three folded ribbons have the same handedness as the Flash art.
    # A single plane for the enamel keeps diagonal edges clear at game scale.
    poly=((-10,11),(-6,19),(0,19),(4,14),(12,14),(14,10),(12,7),(-8,7))
    def ribbon(x,y):
        for _ in range(3):
            inside=False
            for (a,b),(c,d) in zip(poly,poly[1:]+poly[:1]):
                if (b>y)!=(d>y) and x<a+(c-a)*(y-b)/(d-b):inside=not inside
            if inside:return True
            x,y=-.5*x-.8660254*y,.8660254*x-.5*y
        return False
    def pixel(x,y):
        r=x*x+y*y
        if r>29**2:return None
        if r>26.8**2:return '#A36223'
        if r>23.7**2:return '#FFE58B' if y>x else '#F7B440'
        if r>22**2:return '#382273'
        if ribbon(x,y):return '#FFFFFF'
        return '#5034CE'
    size=3.5 if mini else 3.25
    for j in range(32):
        row=[pixel((i-15.5)*1.82,(j-15.5)*1.82) for i in range(32)]
        i=0
        while i<32:
            k=i+1
            while k<32 and row[k]==row[i]:k+=1
            if row[i]:
                p.slab(-2.55+(i-16)*size/32,-2.55+(k-16)*size/32,-4.37,-3.86,
                       12.65+(j-16)*size/32,12.65+(j-15)*size/32,row[i])
            i=k


def _waves(m,mini):
    p=m.part('hairback',(0,3.5,9))
    # Each row overlaps the preceding one, forming two splayed S-shaped locks.
    for x in range(-4,4):
        z=(5 if mini else 3)+(0,0,1,2,1,0,1,2)[x+4]
        p.box(x,x+1,4,5,z,12,H if x%3 else M).put(x,4,z,T)
        p.face(x,4,8+(x%3),v.BACK,T)
    rows=([(10,3,5),(9,3,6),(8,4,6),(7,3,5),(6,3,5),(5,4,6),(4,4,6)] if mini else
          [(11,3,5),(10,3,6),(9,4,7),(8,4,6),(7,3,5),(6,3,6),(5,4,7),(4,5,7),(3,4,6),(2,3,5)])
    for z,a,b in rows:
        p.boxm(a,b,3,5,z,z+1,T if z in (3,5,9) else H)
        p.boxm(a,a+1,3,4,z,z+1,M if z>4 else T)
    # A short temple braid on the viewer's right ends in a purple ribbon.
    q=m.part('tailL',(4.5,-1,9))
    end=7 if mini else 5
    for z in range(end,12):
        q.box(4,6,-2,0,z,z+1,H)
        q.put(4+(z%2),-2,z,T).put(5-(z%2),-2,z,M)
    q.slab(4 if mini else 3.85,6.15,-2.15,-.2,end+.45,end+1.3,B)
    q.slab(4.7,5.3,-2.31,-1.85,end+.36,end+1.4,'#653595')
    if not mini:
        for z in (7,8,9,10):
            x=4+(z%2)
            q.slab(x+.1,x+.85,-2.12,-1.9,z+.35,z+.72,L)


def build_tier(tier='leader'):
    if tier not in ('base','leader','mini'):raise ValueError(tier)
    plain=tier=='base';mini=tier=='mini'
    m=v.Model('base' if plain else 'qwen',hz=7,skin=PAL['skin']);m.pal=PAL.copy()
    _uniform(m,plain,mini);_faces(m,tier=='leader',plain)
    if plain:v.head(m,'#ABB7D0',side=False,shine=False)
    else:
        _crown(m,mini);_waves(m,mini)
    return m


def build(team=None, *, mini=False):
    # Renderer handles team colours on a fresh model, not on shared mesh data.
    model = build_tier('mini' if mini else 'leader')
    model.key = KEY
    return model
