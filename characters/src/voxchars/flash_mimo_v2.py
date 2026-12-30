"""Flash Campus V2 · mimo. Published from reviewed source SHA-256 784aa82f984a071b32a12badaeac8fc0d3d6abd41174a870dbf48c1d1b955818."""
import voxkit as v
KEY='flash_mimo_v2'
LABEL='MiMo 小米'
COLOR='#FF7815'
NOTES=('Flash Campus', 'Leader / Mini', 'V2')

PAL=dict(hair='#F4E6ED',hair_d='#A88BA9',hair_hi='#FFFBFD',mid='#D8C5DE',tip='#C4ADC9',
         skin='#FFE2CF',eye='#55302B',orange='#FF7608',burnt='#B4470B',sun='#FFB037',
         milk='#FFE7BF',white='#FFFAF2',plaid='#544248',shoe='#5A3934',sole='#34232B')
H,D,L,M,T=(PAL[k] for k in ('hair','hair_d','hair_hi','mid','tip'))
O,R,G,W=(PAL[k] for k in ('orange','burnt','sun','white'))


def _faces(m,leader):
    for mode in ('open','tight','happy'):
        f=m.part('face_'+mode,(0,.5,7),outline=False)
        def ink(a,b,c,d,col,dist=.11): f.slab(a,b,-3-dist,-3,c,d,col)
        for s in (-1,1):
            x=s*(1.5 if leader else 1.56)
            if mode=='open':
                if leader:
                    ink(x-.5,x+.5,8,10,'#93480E')
                    a=x-s*.22
                    ink(a-.2,a+.2,9.45,9.85,'#FFFFFF',.14)
                else: ink(x-.36,x+.36,8.05,9.84,PAL['eye'])
            else:
                ink(x-.63,x+.63,8.85,9.16,PAL['eye'])
                if mode=='happy':
                    for a in (x-.63,x+.36): ink(a,a+.27,8.53,8.92,PAL['eye'])
            ink(s*2.45-.33,s*2.45+.33,7.57,7.79,'#FD9493')
            # Honey-coloured square-round frames, clear of the eye glints.
            if leader:
                gold='#D69734'
                for a in (x-1.12,x+.97): ink(a,a+.15,8.07,9.98,gold,.21)
                for z in (7.86,10.06):ink(x-.9,x+.9,z,z+.13,gold,.21)
                for a in (x-1.04,x+.81):
                    for z in (7.95,9.91):ink(a,a+.23,z,z+.19,gold,.21)
        if leader: ink(-.52,.52,9,9.16,'#D69734',.22)
        if mode=='tight':ink(-.32,.32,7.56,7.72,'#BB5D54')
        else:
            ink(-.44,.44,7.4,7.94,'#A53C43')
            ink(-.32,.32,7.36,7.73,'#FF8F8A',.15)


def _mi(p,x,y,z,u):
    # White monogram relief on orange enamel.
    for a,b,c,d in ((0,1,0,4),(0,4,3,4),(3,4,0,4),(1.5,2.4,0,2),(5,6,0,4)):
        p.slab(x+a*u,x+b*u,y-.075,y+.05,z+c*u,z+d*u,W)


def _uniform(m,base,mini):
    p=m.part('body',(0,.5,3))
    p.box(-2,2,-1,2,4,7,W if base else PAL['milk'])
    p.box(-3,3,-2,3,3,4,'#59647A' if base else PAL['plaid']).chamfer(-3,3,-2,3,3,4)
    v.arms(m,W,n=3,cuff='#D6D1E5' if base else '#E9E3F1')
    for leg in v.legs(m,PAL['shoe'],leg=W,h=3,sole=PAL['sole']):
        x=leg.pivot[0]
        leg.slab(x-.51,x+.51,-.02,1.02,2.49,3,m.skin)
        leg.slab(x-.43,x+.43,-.82,-.47,.96,1.07,'#956256')
        if not base:
            for z in (2,2.26):leg.slab(x-.52,x+.52,-.04,1.04,z,z+.12,O)
    if base:return
    for x in (-2,0): p.face(x,-2,3,v.FRONT,'#775B52')
    for x in (-1.7,-.7,.3,1.3):p.slab(x,x+.09,-2.05,-1.95,3,4,'#C58D5B')
    p.slab(-2,2,-2.07,-1.94,3.3,3.41,'#E0A76C')
    p.slab(-2,2,-1.06,-.95,4.22,4.37,O)
    for s in (-1,1):
        x=s*1.48
        p.slab(x-.44,x+.44,-1.44,-.95,5.94,6.93,'#C0B4C8')
        p.slab(x-.34,x+.34,-1.58,-1.4,6.02,6.85,W)
        p.slab(x-.15,x+.15,-1.63,-1.55,6.24,6.6,O)
        x=s*.65
        p.slab(x-.38,x+.38,-1.36,-.95,6,6.74,O)
        p.slab(x-.28,x+.28,-1.39,-.95,5.58,6.12,R)
    p.slab(-.33,.33,-1.55,-.95,5.99,6.65,G)
    if not mini:
        p.slab(-.64,1.94,-2.23,-.94,3.72,5.91,R)
        p.slab(-.55,1.85,-2.38,-2.18,3.8,5.84,O)
        p.slab(-.42,1.68,-2.4,-2.32,5.62,5.73,G)
        _mi(p,-.25,-2.38,4.21,.3)


def _head(m,mini):
    p=v.head(m,H,shine=False)
    p.box(-3,3,-2,3,14,15,H).chamfer(-3,3,-2,3,14,15)
    for x,z in zip(range(-3,3),(11,12,11,11,12,11)):
        p.box(x,x+1,-4,-3,z,13,H).put(x,-4,z,M)
        p.face(x,-4,12,v.FRONT,L if x in (-2,-1,1) else H)
    p.slab(-.72,.32,-4.06,-2.92,10.25,11.46,M)
    p.slab(-.48,.14,-4.09,-3.98,10.67,11.67,H)
    for x in (-4,3):
        p.box(x,x+1,-3,-2,8,12,H).put(x,-3,8,T)
        p.put(x,-3,11,L)
    for x in range(-3,3):
        p.face(x,3,9+(x%3),v.BACK,M)
        p.face(x,3,8,v.BACK,T)
    # Ears are pale porcelain, not dyeable hair. One upright and one folded.
    ear='#FFF2EA';lining='#FFAFAD';shade='#E1CED8'
    p.box(-3,-1,0,2,14,16,ear).box(-4,-2,0,2,15,17,ear)
    if not mini:p.box(-4,-3,0,2,17,18,ear)
    p.slab(-3.67,-2.45,-.12,.25,15.42,16.74,lining)
    p.slab(-2.87,-1.98,-.14,.22,14.87,15.63,lining)
    p.box(1,3,0,2,14,16,ear).box(2,5,0,2,15,16,ear)
    p.box(4,6 if not mini else 5,0,2,14,15,shade)
    p.slab(2.15,4.25,-.1,.22,15.03,15.43,lining)
    p.slab(4,5,-.12,.22,14.68,15.36,ear)
    p.slab(-.75,-.25,-1.54,-.93,14.7,16.32,H)
    p.slab(-.61,.71,-1.54,-.93,16,16.53,H)
    p.slab(.41,.99,-1.54,-.93,15.64,16.31,M)
    # Orange head clip with non-dyeable, high contrast MI relief.
    p.slab(1.05,3.74,-4.24,-2.56,11.76,14.06,R)
    p.slab(1.16,3.62,-4.39,-4.04,11.88,14.18,O)
    p.slab(1.29,3.5,-4.41,-4.32,13.9,14.04,G)
    _mi(p,1.43,-4.39,12.32,.32)


def _twin(m,mini):
    for side,name in ((1,'tailL'),(-1,'tailR')):
        p=m.part(name,(side*4,1,12))
        def xb(a,b):return (a,b) if side>0 else (-b,-a)
        # Broad upper lock, sweeping waist, hooked inward tip.
        rows=[(4,6),(4,6),(4,6),(4,6),(4,6),(4,6),(4,6),(3,5)] if mini else [(4,6),(4,7),(4,7),(5,7),(5,7),(5,8),(5,8),(4,7),(4,6),(5,7),(5,7)]
        for i,(a,b) in enumerate(rows):
            z=12-i
            p.box(*xb(a,b),0,2,z,z+1,H if i%4!=0 else M)
            p.box(*xb(a,b),1,2,z,z+1,T if i%3==0 else M)
            p.box(*xb(a,a+1),0,1,z,z+1,M if i%4 else T)
            if i in (2,5,8):p.box(*xb(b-1,b),0,1,z,z+1,L)
        p.box(*xb(4,5),-1,1,11,13,R)
        p.slab(*xb(4.03,5.41),-1.23,.18,12,13.26,O)
        p.slab(*xb(4.18,4.96),-1.16,.23,10.44,12.07,O)
        p.slab(*xb(4.1,4.83),-1.36,-.86,11.7,12.37,G)


def build_tier(tier='leader'):
    if tier not in ('base','leader','mini'):raise ValueError(tier)
    base=tier=='base';mini=tier=='mini'
    m=v.Model('base' if base else 'mimo',hz=7,skin=PAL['skin']);m.pal=PAL.copy()
    _uniform(m,base,mini);_faces(m,tier=='leader')
    if base:v.head(m,'#ABB7D0',side=False,shine=False)
    else:_head(m,mini);_twin(m,mini)
    return m


def build(team=None, *, mini=False):
    # Renderer handles team colours on a fresh model, not on shared mesh data.
    model = build_tier('mini' if mini else 'leader')
    model.key = KEY
    return model
