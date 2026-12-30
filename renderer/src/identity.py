"""Immutable origin tracking from simultaneous moves, independent of display name."""
def trace(frames):
    teams=[[p['id']]*len(p['body']) for p in frames[0]['players']]; free={}
    if frames[0]['neutral']:raise ValueError('缺少初始原型信息，请提供从第 0 步开始的回放')
    result=[(teams,free)]
    for before,after in zip(frames,frames[1:]):
        survivors=[];drops={}
        for a,b,ids in zip(before['players'],after['players'],teams):
            group=ids[:]
            if not b['alive']:
                for pos,origin in zip(a['body'][1:],ids[1:]):drops[tuple(pos)]=origin
                group=[]
            elif len(b['body'])>len(ids):
                group.append(free.get(tuple(b['body'][0]),b['id']))
            if len(group)!=len(b['body']):raise ValueError('队伍长度与回放不一致')
            survivors.append(group)
        free={p:(free[p] if p in free else drops[p]) for p in map(tuple,after['neutral'])}
        teams=survivors;result.append((teams,free))
    return result
