"""Minimal public configuration. Paths are relative to the package."""
from pathlib import Path
import hashlib, json, sys
sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
MAPS = FILM = HERE
CAST = ROOT/'characters/src'
B = ROOT/'local/renderer/intro'
FPS, PREFIX = 60, 'FLASH-'
sys.path[:0] = [str(HERE),str(CAST)]
import replay10 as archive
import identity

TAKES = {
    481: (35, 45, 84, 'duel_meadow', ['DeepSeek', 'Kimi'],
          'c1887d982581686c59b9e2197b8f0ac1d10b72db7e4b898062b09b6fae996d12'),
    10800: (10, 20, 80, 'field_meadow', ['GLM', 'MiniMax', 'MiMo', 'ERNIE'],
            '47e9bd6af6a043511003136d83ab43ba7d1c066cf04c3debb0d0142af22dfddc'),
}
ROLES = {name:name.lower() for name in 'DeepSeek Kimi GLM Qwen MiMo MiniMax ERNIE Step Ling LongCat SenseNova Sage'.split()}
ROLES.update({'Coze':'doubao','HY41':'hy4', 'rookie':'astra','elite':'astra',
              'greedy':'sol','hard':'sol','normal':'terra','DS-CC':'deepseek','DS-DSH':'deepseek',
              'Kimi-KC':'kimi','Kimi-CC':'kimi','Astra63':'astra','Terra61':'terra',
              'Sol60':'sol','Sol61':'sol','Sol62':'sol'})

def sha(p): return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def dump(p,d):
    p.parent.mkdir(parents=True,exist_ok=True)
    p.write_text(json.dumps(d,ensure_ascii=False,indent=1,allow_nan=False)+'\n','utf8')

def key(name):
    if name == 'Gemini': return 'gemini'
    if name not in ROLES:
        raise KeyError(f'{name} 尚无正式绑定，禁止替身。用 --field-only 只看原场地/墙/果实。')
    return 'flash_'+ROLES[name]+'_v2'

def role_path(k): return CAST/f'voxchars/{k}.py'

def load(league, game, *, intro=False, field_only=False):
    season = archive.league(league)
    src = archive.S.MEETS[season]
    data = archive.load_match(season,game)
    gz = src/archive._rows(season)[int(game)]['file']
    digest = sha(gz)
    if intro:
        first,last,n,arena,names,lock = TAKES[game]
        assert not field_only and season=='国内' and digest==lock
        assert (data['audit']['map'],data['names'])==(arena,names)
    for fi,f in enumerate(data['frames']):
        assert f['turn']==fi and [p['id'] for p in f['players']]==list(range(len(data['names'])))
    keys = [] if field_only else [key(name) for name in data['names']]
    for k in keys: assert role_path(k).is_file(),k
    meta = dict(season=season,game=game,source=gz.relative_to(ROOT).as_posix(),sha256=digest,seed=data['seed'],
                map=data['audit']['map'],island=data['frames'][0]['island'],names=data['names'],
                keys=keys,field_only=field_only,frames=len(data['frames']),
                actors={k:sha(role_path(k)) for k in sorted(set(keys))})
    return data['frames'],meta

def ease(t):
    t=max(0.,min(1.,t));return t*t*(3.-2.*t)

def mix(a,b,t): return a+(b-a)*t

def camera(game,i):
    """(x,y,width,pitch,azimuth,z), target in logical cells, angles degrees."""
    if game==481:
        if i<44:
            # Southern bank. Start on DeepSeek's pickup; the second queue races north.
            u=i/43; v=ease(u)
            return (5.65+.12*v,8.28-1.95*v,14.15-.12*v,33+9*v,-15-23*v,.48)
        # Cut on the caption beat. Stay on the same (west) side of both northbound lines.
        u=(i-44)/39;v=.62*u+.38*ease(u)
        return (5.64-.22*v,5.48-2.62*v,13.15+.32*v,38+2*v,-144-22*v,.48)
    if game==10800:
        u=i/79;v=ease((u-.325)/.66)
        # Three-way pincer first, then include MiMo beside the distant northern bank.
        return (17.42-2.45*v,14.64-3.61*v,15.25+10.6*v,39+8*v,22+65*v,.46)
    raise ValueError(game)

def overview(frame):
    size=frame['size']; c=(size-1)/2
    return (c,c,size*1.62,50,12,.42)

if __name__=='__main__':
    for mid in TAKES:
        f,m=load('国内',mid,intro=True); tr=identity.trace(f)
        a,b,n=TAKES[mid][:3]
        print(m['game'],m['sha256'],m['island'],m['keys'],len(tr),[len(p['body']) for p in f[b]['players']])
        for k in range(a,b+1): archive.snapshot(f[k])
