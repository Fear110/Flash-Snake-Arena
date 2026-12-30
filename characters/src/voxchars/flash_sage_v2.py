import voxkit as v
KEY='flash_sage_v2'
LABEL='Sage 书生'
COLOR='#85A6BF'

PAL = dict(hair='#B1CDDA', hair_d='#516F89', hair_hi='#EDFBFF', mid='#85A6BF', tip='#7395AD',
           skin='#FFE4D6', eye='#223858', navy='#202C45', fold='#384967', white='#FAFAFF',
           trim='#9AB3CC', tie='#74AE9A', blue='#C1EFDE', shoe='#392C39', sole='#211D30')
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
                    ink(cx-.5,cx+.5,8,10,PAL['eye'],.11)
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
    # Mandarin collar, frog closures, library volume and bamboo brush
    p.slab(-1,1,-1.18,-.92,4.3,6.98,'#FFFAEC')
    p.slab(-.06,.06,-1.24,-.95,4.32,6.98,'#D4CFC1')
    for z in (5.36,6.16,6.66):p.slab(-.38,.38,-1.28,-.95,z,z+.13,B)
    for sign,arm in zip((1,-1),arms):
        x=arm.pivot[0];arm.slab(x-.5,x+.5,-.16,1.05,5,5.56,W)
        a,b=(1,1.22) if sign>0 else (-1.22,-1)
        p.slab(a,b,-1.3,-.94,4.36,6.98,F)
    p.slab(-1.91,-1.24,-1.42,-.94,5.83,6.48,W)
    p.slab(-1.78,-1.36,-1.5,-.94,5.97,6.27,'#5365AC')
    a=arms[0];gold='#E8CF91';cover='#34486B'
    a.slab(2,3.85,-1.52,.12,4.04,6.61,cover)
    a.slab(2.18,3.72,-1.34,-.16,6.52,6.71,'#FFF1D5')
    a.slab(2.22,2.39,-1.61,-1.4,4.04,6.61,gold)
    a.slab(2.74,3.53,-1.61,-1.4,5.93,6.19,gold)
    a.slab(2.1,2.92,-1.7,-1.4,4.33,4.83,m.skin)
    a=arms[1];a.slab(-3.49,-3,-.75,.26,3.66,6.58,'#76513E')
    a.slab(-3.49,-3,-.8,.21,5.93,6.19,gold)
    a.slab(-3.42,-3.1,-.71,-.12,6.56,6.98,'#302635')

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
    # Navy beret, offset crown and knotted side bun
    p.box(-5,5,-4,5,13,15,N).chamfer(-5,5,-4,5,13,15)
    p.box(-4,5,-3,4,15,16,F).chamfer(-4,5,-3,4,15,16)
    p.box(-3,4,-2,3,16,17,N).chamfer(-3,4,-2,3,16,17)
    p.box(0,1,0,1,17,18,F)
    p.box(-2,-1,-5,-4,13,17,H).box(-1,1,-5,-4,16,17,L)
    p.box(4,6,-1,2,10,13,M).box(4,6,-2,-1,11,12,H)
    p.slab(4.35,5.65,-2.12,-1.8,11.33,11.66,L)
    p.slab(4.52,6.82,-2.23,-1.74,10.44,10.91,B)
    p.slab(5.4,5.87,-2.33,-1.7,10.1,11.21,I)
    p.slab(6.56,7.14,-2.32,-1.74,10.34,11.02,I)
    p.boxm(3,4,-3,-1,8,12,H)
    p.boxm(4,5,-1,1,8,11,M)

def _locks(m,small):
    back=m.part('hairback',(0,3.5,9))
    for x in range(-4,4):
        z=(5 if small else 3)+(1,0,1,2,1,0,1,0)[x+4]
        back.box(x,x+1,4,5,z,12,M if x%3 else H)
        back.put(x,4,z,T).face(x,4,9+(x%3==0),v.BACK,H if x%2 else L)
        if B=='#12BEA5':back.put(x,4,z,B).put(x,4,z+1,'#47BEC9')
    for sign,label in ((1,'tailL'),(-1,'tailR')):
        def span(a,b):return (a,b) if sign>0 else (-b,-a)
        end=5 if small else 3
        back.box(*span(4,5),2,5,end,11,H)
        back.box(*span(4,5),1,3,7,10,M)
        back.box(*span(5,6),2,4,end+1,8,M)
        back.box(*span(5,6),1,3,end+1,end+3,T)
        back.box(*span(4,5),1,3,end,end+2,B if B=='#12BEA5' else L)
        if not small:back.box(*span(6,7),2,3,4,6,H)
        strand=m.part(label,(sign*3.5,-2.5,9))
        strand.box(*span(3,4),-3,-2,6,8,M)
        strand.slab(*span(3.22,3.85),-3.16,-2.7,6.33,7.77,B if B=='#12BEA5' else L)

def build_tier(tier='leader'):
    if tier not in ('base','leader','mini'):raise ValueError(tier)
    plain,small=tier=='base',tier=='mini'
    m=v.Model('base' if plain else 'sage',hz=7,skin=PAL['skin']);m.pal=PAL.copy()
    _uniform(m,plain,small);_faces(m,tier=='leader')
    if plain:v.head(m,'#ABB7D0',side=False,shine=False)
    else:_crown(m,small);_locks(m,small)
    return m


def build(team=None, *, mini=False):
    model = build_tier('mini' if mini else 'leader')
    model.key = KEY
    return model
