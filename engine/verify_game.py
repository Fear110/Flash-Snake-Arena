"""Offline adjudication replay. No contestant executable or model is run.

The audit contains the original logical answer (Latin-1 round-trip), exception,
effective direction, last observed process CPU time and elapsed ask time in us.
No timing is recorded for dead/retired slots. Observations are not proof of
elapsed time; replay checks decisions and deterministic state transitions only.
"""
import argparse
import gzip
import json
from pathlib import Path
import subprocess

if __package__:
    from . import runner
else:
    import runner

DIR = 'URDL'
FAULTS = {'crash', 'cpu_timeout', 'cpu_timeout_retry', 'wall_timeout', 'output_limit', 'extra_output'}


def _check(condition, message):
    if not condition:
        raise ValueError(message)


def _integer(x, lo, hi):
    return type(x) is int and lo <= x <= hi


def _input(game):
    a = game['audit']
    init, turns, players = a['initial'], a['turns'], game['names']
    n, size = len(players), init['size']
    _check(type(players) is list and n in (2, 4, 8) and all(type(x) is str for x in players)
           and len(set(players)) == n, '选手席位无效')
    _check(_integer(game['seed'], 0, 2**32-1) and _integer(size, 11, 100)
           and _integer(a['ms'], 1, 2000), '种子、尺寸或时间预算无效')
    _check(type(turns) is list and 1 <= len(turns) <= 400
           and len(game['frames']) == len(turns) + 1, '指令数与帧数不对应')
    _check(len(init['land']) == size and len(init['walls']) <= size*size
           and len(init['starts']) == n, '初始地图或出生位数量无效')
    lines = [f"{game['seed']} {n} {size}"]
    for row in init['land']:
        _check(type(row) is str and len(row) == size and not set(row)-set('01'), '地形格式错误')
        lines.append(row)
    lines.append(str(len(init['walls'])))
    for kind, width in [('walls', 2), ('starts', 3)]:
        for point in init[kind]:
            _check(len(point) == width and all(_integer(v, 0, size-1) for v in point[:2])
                   and (width == 2 or _integer(point[2], 0, 3)), '墙或起点坐标错误')
            lines.append(' '.join(map(str, point)))
    for t, events in enumerate(turns):
        _check(len(events) == n, f'第 {t} 回合席位记录不全')
        ds = [e['effective'] for e in events]
        _check(all(isinstance(d, str) and len(d) == 1 and d in DIR for d in ds), f'第 {t} 回合方向错误')
        lines.append(' '.join(str(DIR.index(d)) for d in ds))
    return '\n'.join(lines)+'\n'


def _decisions(a, states):
    retired = set()
    faults = []
    for t, events in enumerate(a['turns']):
        for i, e in enumerate(events):
            at = f'第 {t} 回合席位 {i}：'
            _check(type(e['turn']) is int and e['turn'] == t and type(e['seat']) is int
                   and e['seat'] == i, at+'顺序错误')
            p = states[t]['players'][i]
            status, raw, cpu, wall = e['status'], e['raw'], e['cpu_us'], e['wall_us']
            effective = p['dir']
            if not p['alive'] or i in retired:
                expected = 'dead' if not p['alive'] else 'retired'
                _check(raw is None and wall is None and cpu is None, at+'无请求席位不应产生响应')
            else:
                _check(_integer(wall, 0, 2**63-1) and (cpu is None or _integer(cpu, 0, 2**63-1)), at+'耗时无效')
                limit = (a['ms'] if t else 2000)*1000
                if raw is None:
                    _check(status in FAULTS, at+'缺失答复且未记录进程异常')
                    expected = status
                    if status in ('cpu_timeout','cpu_timeout_retry'):
                        retry=a.get('timeout_policy')=='retry10-v1' and t>0 and a['ms']==10
                        _check((status=='cpu_timeout_retry')==retry,at+'超时处置与赛制不符')
                        if retry:_check(wall>=limit and cpu is not None and cpu<=wall,at+'单线程超时与实际时间不符')
                        _check(cpu is not None and cpu >= limit, at+'CPU 超时记录矛盾')
                else:
                    _check(type(raw) is str and len(raw.encode('latin1')) < 4096 and '\n' not in raw,
                           at+'原始回复无效')
                    _check(cpu is not None and cpu < limit, at+'答复与 CPU 判定矛盾')
                    if raw not in ('0', '1', '2', '3'):
                        expected = 'invalid_output'
                    elif int(raw) == (DIR.index(effective)+2) % 4:
                        expected = 'reverse'
                    else:
                        expected, effective = 'ok', DIR[int(raw)]
                if expected != 'ok':
                    faults.append(f'{t} {i} {expected}')
                    if expected not in ('reverse','cpu_timeout_retry'):
                        retired.add(i)
            _check(status == expected and e['effective'] == effective, at+'答复、判罚或生效方向不一致')
    return faults


def verify(game: dict) -> dict:
    if not isinstance(game, dict):
        return dict(ok=False, message='需要单局回放对象')
    if 'audit' not in game:
        return dict(ok=False, legacy=True, message='旧版回放无指令日志，可回看，不能确定性复核。')
    try:
        a = game['audit']
        _check(type(a['version']) is int and a['version'] == 1, '不支持的指令日志版本')
        _check(a.get('timeout_policy') in (None,'retry10-v1'), '不支持的超时处置版本')
        data = _input(game)
        proc = subprocess.run([str(runner.VERIFIER)], input=data, capture_output=True,
                              encoding='utf-8', timeout=20, cwd=runner.VERIFIER.parent,
                              creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        init = a['initial']
        states = [runner._frame(s, init['island'], init['theme']) for s in proc.stdout.splitlines()]
        for t, (state, saved) in enumerate(zip(states, game['frames'])):
            if state != saved:
                field = next((k for k,v in state.items() if saved.get(k) != v), '额外字段')
                return dict(ok=False, turn=t, field=field, message=f'第 {t} 帧 {field} 与复算不一致')
        _check(proc.returncode == 0 and len(states) == len(game['frames']) and states[-1]['done'],
               '指令长度、初态或终局不一致')
        _check(_decisions(a, states) == game['faults'], '判罚记录不一致')
        recruits = [[f['turn'], p['id']] for prev, f in zip(states, states[1:])
                    for p in f['players'] if p['alive'] and p['body'][0] in prev['neutral']]
        _check(recruits == game['recruits'], '招募记录不一致')
        ranks = runner._ranks(states[-1]['players'])
        _check(ranks == a['ranks'], '终局名次不一致')
        _check(runner._audit_digest(game) == a['sha256'], '指令日志摘要不一致')
        return dict(ok=True, message='复核通过：初态、指令、逐帧状态、判罚、招募和名次一致。耗时为原记录，不能复测。',
                    turns=len(states)-1, frames=len(states), ranks=ranks, faults=len(game['faults']))
    except FileNotFoundError:
        return dict(ok=False, message='未安装复核程序 verify.exe')
    except (OSError, subprocess.SubprocessError, TypeError, KeyError, ValueError, IndexError,
            AttributeError, StopIteration, OverflowError) as exc:
        return dict(ok=False, message=f'复核失败：{exc}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='复算单局 JSON 或 JSON.GZ，不重新运行参赛程序')
    parser.add_argument('replay', type=Path)
    path = parser.parse_args().replay
    with (gzip.open if path.suffix == '.gz' else open)(path, 'rt', encoding='utf-8-sig') as f:
        result = verify(json.load(f))
    print(json.dumps(result, ensure_ascii=False))
    raise SystemExit(0 if result['ok'] else 1)
