"""Read-only replay I/O. Python 3.11+ or Blender. No bpy dependency, no simulations."""
import csv, gzip, hashlib, json
from functools import lru_cache
from pathlib import Path
import spec10 as S

def league(key):
    k = {'cn':'国内', 'global':'全球', '国赛':'国内', '扩展赛':'全球'}.get(key, key)
    if k not in S.MEETS:
        raise ValueError('请选择 国内 / 全球；局号只在各自赛季内唯一')
    return k

def digest(data):
    return hashlib.sha256(data).hexdigest()

def read_json(p):
    return json.loads(Path(p).read_bytes())

@lru_cache(None)
def registry():
    p = S.INDEX/'地形与出生点.json'
    records = read_json(p)
    return {d['id']:d for d in records}

def template(name):
    for id,m in registry().items():
        if name in (id,m['name']):
            return m
    raise KeyError(f'不是此赛季正式地图：{name}')

def check_map(frame):
    m = template(frame['island'])
    if (frame['size'],frame['theme'],frame['land']) != (m['size'],m['theme'],m['land']):
        raise ValueError(f"{m['id']} 回放格面或主题与赛季模板不一致")
    return m

def snapshot(frame):
    """No fallback from food/neutral/walls to sample data. Original grid coordinates."""
    m = check_map(frame)
    land = S.cells(frame['land'])
    out = dict(id=m['id'], island=m['name'], theme=m['theme'], size=m['size'],
               turn=frame['turn'], land=land, sea=S.cells(frame['land'],'0'),
               starts=tuple(map(tuple,m['starts'][:len(frame['players'])])),
               players=frame['players'], events=frame['events'])
    for key in ('walls','food','neutral'):
        xy=tuple(map(tuple,frame[key]))
        if not set(xy) <= land:
            raise ValueError((key, '实际坐标超出本图陆地',set(xy)-land))
        out[key]=xy
    return out

@lru_cache(None)
def _rows(key):
    path=S.MEETS[key]/'manifest.csv'
    if not path.exists():
        raise FileNotFoundError(path)
    with path.open(encoding='utf-8-sig',newline='') as f:
        return {int(a['局号']):dict(map=a['地图ID'], mode=int(a['人数']), file=a['回放相对路径'],
                                     turns=int(a['回合']), seed=int(a['种子']), sha256=a['回放SHA256'])
                for a in csv.DictReader(f) if a['赛季']==key}

def load_match(key, game, *, root=None):
    """Resolve league AND game number. root, if supplied, must be the replays folder."""
    k=league(key)
    if int(game) not in _rows(k): raise ValueError("此局未收录，请先看 replays/index.csv")
    row=_rows(k)[int(game)]
    path=(S.MEETS[k] if root is None else Path(root))/row['file']
    raw=path.read_bytes()
    if row['sha256'] and digest(raw)!=row['sha256']:
        raise ValueError(f'原始回放摘要不一致：{path}')
    r=json.loads(gzip.decompress(raw))
    if (r['audit']['map'], r['seed'], len(r['names']), len(r['frames']))!=(row['map'],row['seed'],row['mode'],row['turns']+1):
        raise ValueError(f'索引与游戏标识不一致：{path}')
    meta=check_map(r['frames'][0])
    if meta['id']!=row['map'] or r['audit']['initial']['starts']!=meta['starts'][:row['mode']]:
        raise ValueError(f'地图或起始席位核验失败：{path}')
    return r

def read_frame(key, game, turn=0, *, root=None):
    if not isinstance(turn,int) or turn<0:
        raise ValueError('turn 为从零开始的非负整数，不是影片帧号')
    f=load_match(key,game,root=root)['frames'][turn]
    if f['turn']!=turn:
        raise ValueError('回合序号不连续，不能按影片帧率猜坐标')
    check_map(f)
    return f
