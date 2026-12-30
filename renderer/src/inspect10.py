"""Official timestamp and coordinate lookup with ordinary Python. Read-only; no modules from the engine."""
import argparse, json, sys
from pathlib import Path
sys.dont_write_bytecode=True
import arena10 as A
import spec10 as S

def describe(frame,names,league,game,include_grid=False):
    q=A.snapshot(frame)
    def point(x,y):
        return {'格心':[x,y],'世界XYZ':[x,-y,S.level(x,y) if (x,y) in q['land'] else A.SEA]}
    result={'赛季':league,'局号':game,'回合':q['turn'],'地图':q['island'],'ID':q['id'],'主题':q['theme'],
            '格距毫米':S.PITCH_MM,'海面Z':A.SEA,'边长':q['size'],'陆地格数':len(q['land']),'海域格数':len(q['sea']),
            '实际开局点':[dict(**point(x,y),方向=S.DIRECTION[d],席位=i,选手=names[i]) for i,(x,y,d) in enumerate(q['starts'])],
            '岩石':[point(*p) for p in q['walls']], '果实':[point(*p) for p in q['food']],
            '散兵':[point(*p) for p in q['neutral']],
            '选手':[dict(席位=p['id'],选手=names[p['id']],存活=p['alive'],方向=p['dir'],队列=p['body']) for p in q['players']],
            '事件':q['events'],'地格掩码_1陆地0海域':frame['land']}
    if include_grid:
        result.update({'陆地落点':[point(x,y) for x,y in sorted(q['land'])],
                       '海域落点':[point(x,y) for x,y in sorted(q['sea'])]})
    return result

def main():
    ap=argparse.ArgumentParser(description='正式地图 · 读取真实回放的格心和世界坐标；不重跑对战。')
    g=ap.add_mutually_exclusive_group(required=True)
    g.add_argument('--sample',metavar='地图名或ID',help='离线读随包真实首帧，不接触原比赛库')
    g.add_argument('--league',choices=['国内','全球'],help='正式比赛所在赛季，需再给 --game')
    ap.add_argument('--game',type=int,help='局号');ap.add_argument('--turn',type=int,default=0,help='从 0 计的回合序号')
    ap.add_argument('--root',type=Path,help='所选赛季的 07_正式对战 目录，可省略')
    ap.add_argument('--grid',action='store_true',help='加列每格的 XYZ 点；默认输出逐行掩码')
    a=ap.parse_args()
    if a.sample:
        if a.game is not None or a.turn!=0 or a.root is not None:
            ap.error('离线样例只含第 0 回合，不替代任何赛季、局号或动态轨迹')
        mid=A.template(a.sample)['id'];r=A.read_json(S.INDEX/'首帧'/f'{mid}.json')
        d=describe(r['frame'],r['names'],r['league'],r['game'],a.grid)
        d={'来源':'单张场景样例：真实首帧，不是完整回放', **d}
    else:
        if a.game is None:ap.error('正式比赛需要 --league 和 --game')
        r=A.load_match(a.league,a.game,root=a.root)
        if not 0<=a.turn<len(r['frames']):ap.error(f"回合必须在 0–{len(r['frames'])-1} 之间")
        f=r['frames'][a.turn]
        assert f['turn']==a.turn
        d=describe(f,r['names'],a.league,a.game,a.grid)
        d={'来源':'原始 .json.gz 的 frames[turn]', **d}
    print(json.dumps(d,ensure_ascii=False,indent=1))

if __name__=='__main__':main()
