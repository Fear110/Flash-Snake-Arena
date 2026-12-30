import voxkit as v
KEY='flash_sensenova_v2'
LABEL='SenseNova 商汤'
COLOR='#7445BA'

PAL = dict(hair='#7445BA', hair_d='#392477', hair_hi='#B494FF', mid='#5832A2', tip='#9268D7',
           skin='#FFE4D6', eye='#391968', navy='#F8F9FF', fold='#D6DDF1', white='#FAFAFF',
           trim='#493680', tie='#12BEA5', blue='#78F8DD', shoe='#392C39', sole='#211D30')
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
    # White laboratory coat and tartan sailor uniform
    p.box(-3,3,2,3,2,7,W).boxm(3,4,1,3,2,6,W)
    p.box(-2,2,-2,2,3,4,S).box(-2,2,-1,2,4,5,S)
    for x in (-1.65,-.65,.35,1.35):p.slab(x,x+.17,-2.08,-1.9,3,4.04,'#967ECC')
    p.slab(-2,2,-2.11,-1.9,3.38,3.53,B)
    for sign in (-1,1):
        def panel(a,b,z,h,c,y=-1.24):p.slab(*((a,b) if sign>0 else (-b,-a)),y,-.93,z,h,c)
        panel(1.46,1.98,3.1,6.97,W,-2.16)
        panel(1.25,1.48,4.11,6.73,F,-1.43)
        panel(.53,1.25,6.37,6.97,S)
        panel(.33,1.2,6.36,6.53,I,-1.32)
        panel(.2,.79,5.88,6.38,B,-1.37)
        panel(.4,.82,5.22,5.95,B,-1.4)
        panel(.7,.99,5.05,5.55,I,-1.43)
    p.slab(-.32,.32,-1.5,-.93,5.87,6.33,I)
    p.slab(1.62,1.84,-2.23,-1,5.43,6.17,D)
    for leg in (m.parts['footA'],m.parts['footB']):
        x=leg.pivot[0];leg.slab(x-.51,x+.51,-.08,1.02,2.14,2.3,B)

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
    # Raccoon cap: masked eyes, oatmeal muzzle, ears and striped tail
    taupe,cream,mask,fur='#99887C','#FFF1DC','#483A38','#B9A99A'
    p.box(-5,5,-4,5,13,15,taupe).chamfer(-5,5,-4,5,13,15)
    p.box(-4,4,-4,4,15,17,fur).chamfer(-4,4,-4,4,15,17)
    p.boxm(3,5,-2,1,15,18,taupe).boxm(3,4,-2,1,18,19,cream)
    p.boxm(3,4,-3,-2,16,18,mask)
    for sign in (1,-1):
        def furrow(a,b,z,h,c,y):p.slab(*((a,b) if sign==1 else (-b,-a)),y,-3.72,z,h,c)
        furrow(.7,3,14,16.42,cream,-4.18)
        furrow(1,2.8,14,15.98,mask,-4.29)
        furrow(2.42,3.61,13.82,15.28,mask,-4.28)
        furrow(1.34,2.14,14.72,15.61,'#251F28',-4.39)
        furrow(1.43,1.71,15.17,15.48,W,-4.45)
    p.slab(-1.21,1.21,-4.54,-3.86,13.72,15.48,cream)
    p.slab(-.45,.45,-4.66,-4.2,14.79,15.32,mask)
    p.slab(-.09,.09,-4.63,-4.2,14.31,14.9,mask)
    p.slab(-.54,.54,-4.63,-4.2,14.22,14.4,mask)
    for j in range(6):p.box(1+j,2+j,5,7,13 if j<3 else 12,15 if j<3 else 14,mask if j%2 else fur)
    p.slab(1.27,3.73,-4.29,-3.6,10.84,13.29,W)
    for j,c in enumerate((D,'#1167D4','#12C4ED',B)):
        x=1.58+j%2;z=11.14+j//2;p.slab(x,x+.81,-4.4,-4,z,z+.81,c)
    p.box(-3,-2,-5,-4,13,15,H).box(-5,-2,-5,-4,14,15,T).box(-6,-3,-5,-4,13,14,H).box(-6,-5,-5,-4,12,13,M)
    p.boxm(3,4,-3,-1,8,12,H)
    p.boxm(4,5,-1,1,8,11,M)

def _locks(m,small):
    back=m.part('hairback',(0,3.5,9))
    for x in range(-4,4):
        z=(5 if small else 3)+(1,0,1,2,1,0,1,0)[x+4]
        back.box(x,x+1,4,5,z,11,M if x%3 else H)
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
    m=v.Model('base' if plain else 'sensenova',hz=7,skin=PAL['skin']);m.pal=PAL.copy()
    _uniform(m,plain,small);_faces(m,tier=='leader')
    if plain:v.head(m,'#ABB7D0',side=False,shine=False)
    else:_crown(m,small);_locks(m,small)
    return m


def build(team=None, *, mini=False):
    model = build_tier('mini' if mini else 'leader')
    model.key = KEY
    return model
