"""Snow / inferno art direction. Only shoreline scenery and inlaid terrain change.
The matching replay remains authoritative for islands, currents, walls and actors.
"""

def biome(mid):
    if mid=='duel_snow':
        return dict(tiles=('C6E8F5','A4CFE8'),shelf=('328DB9','80BCD9','B3E7EC','E2F6FC'),
                    pebbles=('90BBD7','A1D4DF','DCFAFF','6290B0'),
                    sea=('8EE3F5','5DC8E2','3AA5D0','268AC1','2067A5','234F96','213C78'),
                    foam=('D4F8FD','E7FDFF','6FDEF9'),
                    sites=[(-1.6,-.8,5,1,.9),(2.15,-2.9,4,2,1.04),(10.65,-1.7,5,2,1.12),
                           (15.45,-.25,6,1,.95),(18.05,2.9,4,None,0),(19.6,7.,6,2,.96),
                           (18.5,11.,5,1,1.),(17.9,15.75,4,2,1.),(13.6,18.4,4,None,0),
                           (6.05,18.35,5,2,.8),(1,17.95,4,None,0),(-1.25,14.5,5,1,.8),
                           (-2.9,10.9,4,2,.91),(-3.25,6.6,5,2,.93),(-5.35,3.4,5,1,1.1),
                           (-6,13.5,3,None,0),(22,4.6,4,1,.91),(22.5,12.3,4,None,0),
                           (0.,-4.7,4,None,0),(6.,-3.6,3,None,0)])
    if mid=='field_snow':
        return dict(tiles=('DBECF9','B5D3ED'),shelf=('518ABC','82B4D7','AAD9E6','DAF4F5'),
                    pebbles=('93A5C3','ADC6E4','E8F5FF','809ABA'),
                    sea=('9CDCFA','74C6E7','45A0CB','347FB5','2D6AA8','305696','293F7A'),
                    foam=('BEEBF6','E7FCFF','7ECBF1'),
                    sites=[(1.75,.6,5,1,.98),(6.7,-.6,6,1,1.07),(11.6,.35,4,None,0),
                           (15.65,1.6,5,2,1.05),(21.7,-1.4,6,1,1.21),(27.5,.75,5,1,1.11),
                           (29.6,5.25,4,None,0),(30.5,9.95,6,1,1.1),(26.35,14.5,5,2,.94),
                           (30.5,17.4,4,None,0),(29.45,22.5,6,1,.95),(27.5,27.8,5,1,.95),
                           (22.7,29.15,4,None,0),(16.45,27.45,5,2,.92),(12.65,28.85,4,None,0),
                           (6.7,29.3,5,1,.72),(1.6,27.3,6,1,.83),(-.75,21.75,4,None,0),
                           (1.35,14.95,5,2,.84),(-1.6,10.85,4,1,.96),(-1.1,6.,5,2,.89),
                           (-5.2,4.35,5,1,1.1),(-4.4,15.6,6,1,1.03),(-6.65,19.6,4,None,0),
                           (34.8,6,6,1,1.2),(32.5,14.3,4,None,0),(34.,22.,4,2,.87),
                           (-7.5,24.5,5,2,.72),(35.,26.65,5,1,.85),(9.5,32.25,3,None,0)])
    if mid=='duel_inferno':
        return dict(tiles=('AA6257','90505B'),shelf=('EE6931','862E37','4F2C41','34283E'),
                    pebbles=('BB5A37','92523E','4B3D55','6E3C45'),
                    sea=('FFBE45','FF9536','F17425','D74D20','B73728','952036','6F1835'),
                    foam=('FFE389','FFF4A8','FFA32B'),
                    sites=[(-1.25,.4,5,1,.91),(2.75,-2.55,4,2,.88),(7.3,-3.7,3,None,0),
                           (11.75,-2.4,5,1,1.13),(16.15,.65,6,0,.99),(17.4,5.6,4,2,1.03),
                           (17.05,10.2,5,2,1.01),(15.15,14.5,6,1,.95),(9.35,16.7,4,None,0),
                           (4.75,17.55,5,0,.69),(-.5,14.2,5,2,.87),(-3.35,10.65,4,None,0),
                           (-3.05,5.55,6,1,1.),(-5.8,1.6,4,2,.86),(-6.85,13.5,4,1,.81),
                           (21.2,8.7,4,None,0),(20.8,13.4,5,1,1.2),(20.75,2.05,4,2,.94)])
    if mid=='field_inferno':
        return dict(tiles=('935361','784257'),shelf=('ED6426','79313B','49293C','312437'),
                    pebbles=('DA7936','97533C','534253','79354A'),
                    sea=('FFD05B','FF9D37','F46D23','D7442D','B22E34','882039','5B1733'),
                    foam=('FFD85C','FFEB85','FF922E'),
                    sites=[(-.5,3.1,6,2,1.13),(4.8,.15,5,1,1.15),(10.55,-2.1,5,1,1.14),
                           (16.65,-3.6,5,None,0),(23.,-.95,6,1,.97),(27.65,2.1,5,2,1.),
                           (31.25,6.9,6,1,1.15),(31.8,12.1,4,None,0),(31.95,16.5,5,2,1.11),
                           (30.6,22.5,6,0,.92),(26.85,26.85,5,1,.95),(22.,29.65,4,2,.78),
                           (17.,31.15,5,None,0),(10.65,31.9,4,0,.85),(5.,29.4,5,1,.83),
                           (.65,26.6,6,2,.85),(-3.05,22.2,4,None,0),(-3.5,17.75,6,1,1.1),
                           (-3.6,11.,5,2,1.),(-3.7,6.8,4,None,0),(-7.,3.,5,1,1.),
                           (-7.75,12.4,4,None,0),(-6.6,25.35,5,1,.98),(36.,23.,4,None,0),
                           (36.,15.15,6,1,.97),(35.,8.9,4,2,1.),(30.,-.85,3,None,0)])
    raise ValueError(mid)

def ground_cover(a,x,y,h,rim,rng,small,complex_):
    """Decorative clusters inhabit corners only. No red spikes, no central obstacles."""
    V=a.v;snow=a.theme=='snow'
    if rng.random()>(.82 if rim else .23):return
    px,py=x+rng.choice((-.38,.38)),y+rng.choice((-.37,.37))
    if snow:
        if rng.random()<.6:
            V._grass(small,px,py,h,True,rng,rng.uniform(.42,.78))
        else:
            for i in (-1,0,1):
                c=rng.choice(('A3CCE0','8AB5D9','AFCBE3'))
                small.box(px+i*.057,py+(i!=0)*.04,h,.041,.061,rng.uniform(.035,.068),c,'EBFBFF')
    else:
        # Cooling chips: muted basalt in the centre, copper edges near the lava.
        for i in (-1,1):
            c=rng.choice(('63374D','743E54','623B51'))
            top=rng.choice(('CD7545','D98946')) if rim and rng.random()<.45 else V._tint(c,1.53)
            small.box(px+i*.055,py+i*.025,h,.081,.096,rng.uniform(.022,.079),c,top)
    if not rim or rng.random()>.32:return
    px=2*x-px
    colors=('527AAB','87C0E3','C8E8FC','F0FAFF') if snow else ('5B3547','854A4F','CD7553','ED9D55')
    vox={(0,0,0):colors[0],(1,0,0):colors[0],(-1,0,0):colors[0],(0,1,0):colors[1],
         (0,0,1):colors[1],(1,0,1):colors[2],(0,0,2):colors[3]}
    V._skin(complex_,vox,(px,py,h),(.045,.053,.042))

def pillar(a,b,x,y,z,kind,scale,rng):
    """A welded quartz fan or a terraced blackstone chimney; never on a playable tile."""
    V=a.v;snow=a.theme=='snow';vox={}
    # A 750 mm square pad is reserved on each tiny offshore plateau.  First
    # terrace clears the neighbouring shingle (height <=150 mm).  Crown width
    # is unchanged; the footing and its shadow are small, separate solids.
    def footing(dz):
        return {pt:c for pt,c in vox.items() if max(abs(pt[0]),abs(pt[1]))<=1 or pt[2]*dz*scale>.151}
    if snow or kind==2:
        shade=(('476CA8','537BC0','509FDC','54BDE7','76DDED','A8E9F8','DEF8FF') if snow else
               ('362039','583046','7D3C50','B5514A','DE6930','FFA632','FFD55B'))
        for i in range(-3,4):
            for j in range(-2,3):
                if abs(i)+abs(j)>4:continue
                if abs(i)<=1 and abs(j)<=1:
                    rows=13-abs(i)*2-abs(j)*2;phase=1
                elif i>0:
                    rows=8-abs(j)-abs(i-2);phase=-1
                elif i<0:
                    rows=6-abs(j)-abs(i+2);phase=0
                else:
                    rows=4;phase=0
                for k in range(rows):
                    s=min(6,max(0,k//2+phase+(j<0)-(i>1)))
                    if k==rows-1:s=min(6,s+2)
                    vox[i,j,k]=V._tint(shade[s],rng.uniform(.91,1.11))
        V._skin(b,footing(.149),(x,y,z),(.165*scale,.176*scale,.149*scale))
    else:
        for i in range(-3,4):
            for j in range(-3,4):
                if abs(i)+abs(j)>5:continue
                r=max(abs(i),abs(j));knot=int(i<0 and j<0)
                rows=([5,8,6,3] if kind==1 else [4,6,4,2])[r]+knot
                for k in range(rows):
                    t=('382637' if k==0 else '462F40' if k<3 else '633747' if k<6 else '864243')
                    if r==0 and k>=rows-1:t='FFBB37'
                    elif r==1 and k>=rows-1:t='D8642F'
                    elif r==2 and i==2 and j==0 and k%3==0:t='AE513A'
                    elif r==3 and i==3 and j==0:t='954238'
                    vox[i,j,k]=V._tint(t,rng.uniform(.87,1.19))
        V._skin(b,footing(.19),(x,y,z),(.183*scale,.183*scale,.19*scale))
