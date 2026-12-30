"""Local training controller. Python standard library only; submissions are C++17."""
from pathlib import Path
import argparse, hashlib, json, os, shutil, statistics, subprocess, sys
ROOT=Path(__file__).resolve().parent
os.chdir(ROOT)
if hasattr(sys.stdout,'reconfigure'):sys.stdout.reconfigure(errors='replace')
def read(p):return Path(p).read_text(encoding='utf-8-sig')
def load(p):return json.loads(read(p))
def save(p,data):Path(p).write_text(json.dumps(data,ensure_ascii=False,indent=2),encoding='utf8')
def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def compile_cpp(source,out,bot=True):
    compiler=os.environ.get('CXX','g++')
    if not shutil.which(compiler):raise SystemExit('Install MinGW-w64 g++ or set CXX')
    subprocess.run([compiler,'-std=c++17','-O2','-static','-s','-I.',*(['main.cpp'] if bot else []),str(source),'-o',str(out)],check=True)

def frame(line,name,theme='meadow'):
    it=iter(line.split());num=lambda:int(next(it));points=lambda:[[num(),num()] for _ in range(num())]
    size,turn,limit,done=num(),num(),num(),bool(num());land=[next(it) for _ in range(size)]
    walls,food,neutral=points(),points(),points();players=[]
    for _ in range(num()):
        p=dict(id=num(),hp=num(),kills=num(),death=num(),alive=bool(num()),dir='URDL'[num()],reason=json.loads(next(it)),body=points())
        players.append(p)
    return dict(size=size,turn=turn,limit=limit,done=done,island=name,theme=theme,land=land,walls=walls,food=food,neutral=neutral,players=players,events=[json.loads(next(it)) for _ in range(num())])

def match(m,seed,paths,ms):
    n=len(paths);data=[f"{seed} {n} {ms} {m['size']}",*m['land'],str(len(m['walls']))]
    data+=[' '.join(map(str,v)) for v in m['walls']+m['starts'][:n]]
    data+=[str(Path(p).resolve()) for p in paths]
    r=subprocess.run(['build/referee.exe'],input='\n'.join(data)+'\n',encoding='utf8',capture_output=True)
    if r.returncode:raise RuntimeError(f'Referee failed {r.returncode}: {r.stderr}')
    frames=[frame(l,m['name'],m['theme']) for l in r.stdout.splitlines()];assert frames[-1]['done']
    recruits=[[f['turn'],p['id']] for prev,f in zip(frames,frames[1:]) for p in f['players'] if p['alive'] and p['body'][0] in prev['neutral']]
    return dict(seed=seed,mode=n,map=m['id'],theme=m['theme'],frames=frames,recruits=recruits,faults=r.stderr.splitlines())

def record(g,seat):
    f=g['frames'][-1];players=f['players'];p=players[seat]
    def key(q):return (q['alive'],len(q['body']) if q['alive'] else q['death'])
    scores=[key(q) for q in players];better=sum(k>key(p) for k in scores);equal=scores.count(key(p));rank=1+better+(equal-1)/2
    return dict(seed=g['seed'],map=f['island'],seat=seat,rank=rank,win=better==0 and equal==1,score=round(100*(len(players)-rank)/(len(players)-1),4),survival=p['death'] if not p['alive'] else f['turn'],reason=p['reason'],kills=p['kills'],peak=max(len(t['players'][seat]['body']) for t in g['frames']),recruits=sum(i==seat for _,i in g['recruits']),faults=g['faults'])

def report(data):
    rows=data['games'];avg=lambda k:statistics.mean(row[k] for row in rows)
    print(f"局数 {len(rows)} | 独胜率 {avg('win'):.1%} | 平均名次 {avg('rank'):.2f} | 训练分 {avg('score'):.2f}/100")
    print(f"平均存活 {avg('survival'):.1f} 步 | 平均峰值人数 {avg('peak'):.1f} | 招募 {sum(x['recruits'] for x in rows)} | 全场异常 {sum(len(x['faults']) for x in rows)}")

def main():
    season=load('season.json')
    aliases={'meadow':'meadow','snow':'snow'}
    a=argparse.ArgumentParser()
    a.add_argument('action',choices=['test','run','report','list','build'])
    a.add_argument('--mode',type=int,choices=[2,4,8],default=4,help='2 = duel; 4 or 8 = field')
    a.add_argument('--games',type=int,default=4)
    a.add_argument('--opponent',default='mixed',choices=['mixed','rookie','greedy','normal','hard','elite'])
    a.add_argument('--map',choices=['all',*aliases,*(m['id'] for m in season)],default='all')
    a.add_argument('--seed',type=int,default=42)
    a.add_argument('--ms',type=int,default=10,help='CPU ms after first move (default: 10)')
    args=a.parse_args()
    for d in ('build','results','replays'):Path(d).mkdir(exist_ok=True)
    if args.action=='report':return report(load('results/latest.json'))
    config=load('bots.json')
    if args.action=='list':
        for k,v in config.items():print(k,v,sha(v)[:12] if Path(v).is_file() else 'missing')
        return
    prefix='duel_' if args.mode==2 else 'field_'
    wanted=prefix+aliases[args.map] if args.map in aliases else args.map
    maps=[m for m in season if m['id'].startswith(prefix) and wanted in ('all',m['id'])]
    if not maps:a.error(f'--mode {args.mode} requires a {prefix}* map')
    if args.games<1 or not 1<=args.ms<=2000 or not 0<=args.seed<=4294967295-args.games:a.error('invalid games, ms or seed')
    if args.opponent!='mixed' and args.opponent not in config:a.error('unknown bot id; run list')
    pool=list(config) if args.opponent=='mixed' else [args.opponent]
    if not pool:a.error('empty bots.json')
    for k in pool:
        if not Path(config[k]).is_file():a.error('missing bot '+k)
    compile_cpp('submission/player.cpp','build/player.exe')
    if args.action=='build' or not Path('build/referee.exe').exists():compile_cpp('referee.cpp','build/referee.exe',False)
    if args.action=='build':return
    data=dict(player=sha('submission/player.cpp'),bots={k:sha(config[k]) for k in pool},ms=args.ms,mode=args.mode,maps=sha('season.json'),games=[])
    viewer=read('viewer.template');draw=read('draw.js');bad=False
    for j in range(1 if args.action=='test' else args.games):
        block,seat=divmod(j,args.mode)
        names=[pool[(block+i)%len(pool)] for i in range(args.mode-1)]
        paths=[config[k] for k in names]
        names=[f'{k} #{names[:i+1].count(k)}' if names.count(k)>1 else k for i,k in enumerate(names)]
        names.insert(seat,'PLAYER');paths.insert(seat,'build/player.exe')
        m=maps[block%len(maps)]
        g=match(m,args.seed+block,paths,args.ms);g['names']=names
        row=record(g,seat);row['seats']=names;data['games'].append(row);bad|=bool(g['faults'])
        print(j+1,m['id'],names,'rank',row['rank'],'faults',g['faults'][:3]);
        if j==0:
            save('replays/first.json',g)
            page=viewer.replace('/*DRAW*/',draw).replace('/*DATA*/',json.dumps([g],ensure_ascii=False).replace('<','\\u003c'))
            Path('replays/first.html').write_text(page,encoding='utf8')
    save('results/latest.json',data);report(data)
    if bad and args.action=='test':raise SystemExit(1)
if __name__=='__main__':main()
