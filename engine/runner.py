"""Match runner and the native pack's text protocol (no global chdir)."""
import ctypes as ct
import gzip
import hashlib
import json
import os
import subprocess
from contextlib import contextmanager
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PACK = ROOT / 'workspace'
REFEREE = PACK / 'build' / 'referee.exe'
VERIFIER = PACK / 'build' / ('verify.exe' if os.name == 'nt' else 'verify')
SEASON_FILE = ROOT / 'engine' / 'season.json'
MAPS = {m['id']: m for m in json.loads(SEASON_FILE.read_text('utf-8-sig'))}


def supports(key, n):
    return (key in MAPS and n in (2, 4, 8)
            and key.startswith('duel_' if n == 2 else 'field_'))


@contextmanager
def _job(proc):
    # Referee cannot spawn any bot before reading the match header. Attach it
    # before sending stdin; even a controller crash closes the last job handle.
    class Basic(ct.Structure):
        _fields_ = [('times', ct.c_int64 * 2), ('flags', ct.c_uint32),
                    ('working_set', ct.c_size_t * 2), ('active', ct.c_uint32),
                    ('affinity', ct.c_size_t), ('priority', ct.c_uint32),
                    ('scheduling', ct.c_uint32)]

    class Extended(ct.Structure):
        _fields_ = [('basic', Basic), ('io', ct.c_uint64 * 6), ('memory', ct.c_size_t * 4)]

    kernel = ct.WinDLL('kernel32', use_last_error=True)
    kernel.CreateJobObjectW.restype = ct.c_void_p
    job = ct.c_void_p(kernel.CreateJobObjectW(None, None))
    if not job:
        raise ct.WinError(ct.get_last_error())
    try:
        limits = Extended()
        limits.basic.flags = 0x2000 | 0x100  # Kill on close; per-process committed memory.
        limits.memory[0] = 512 * 1024 * 1024
        if not kernel.SetInformationJobObject(job, 9, ct.byref(limits), ct.sizeof(limits)):
            raise ct.WinError(ct.get_last_error())
        if not kernel.AssignProcessToJobObject(job, ct.c_void_p(int(proc._handle))):
            raise ct.WinError(ct.get_last_error())
        yield
    finally:
        kernel.CloseHandle(job)


def _run(data, timeout, *, audited=False):
    command = [str(REFEREE)]+(['--audit-v1'] if audited else [])
    with subprocess.Popen(command, cwd=PACK, creationflags=subprocess.CREATE_NO_WINDOW,
                          stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                          encoding='utf-8') as proc:
        try:
            with _job(proc):
                out, err = proc.communicate(data, timeout=timeout)
        except BaseException:
            proc.kill()
            proc.communicate()
            raise
        if proc.returncode:
            raise RuntimeError(f'Referee failed ({proc.returncode}): {err}')
        return out, err


def _frame(line, island, theme='meadow'):
    tokens = iter(line.split())

    def num():
        return int(next(tokens))

    def points():
        return [[num(), num()] for _ in range(num())]

    size, turn, limit, done = num(), num(), num(), bool(num())
    land = [next(tokens) for _ in range(size)]
    walls, food, neutral = points(), points(), points()
    players = [dict(id=num(), hp=num(), kills=num(), death=num(), alive=bool(num()),
                    dir='URDL'[num()], reason=json.loads(next(tokens)), body=points())
               for _ in range(num())]
    return dict(size=size, turn=turn, limit=limit, done=done, land=land, island=island, theme=theme,
                walls=walls, food=food, neutral=neutral, players=players,
                events=[json.loads(next(tokens)) for _ in range(num())])


def _ranks(players):
    keys = [(p['alive'], len(p['body']) if p['alive'] else p['death']) for p in players]
    return [1 + sum(other > key for other in keys) + (keys.count(key) - 1) / 2 for key in keys]


def _unpack_audit(lines, n):
    """Preserve the logical reply bytes (excluding newline) via Latin-1."""
    frames, turns = [], []
    for line in lines:
        if not line.startswith('@1 '):
            if frames and len(turns[-1]) != n:
                raise RuntimeError('Incomplete turn audit')
            frames.append(line)
            turns.append([])
            continue
        _, t, seat, status, d, cpu, wall, payload = line.split()
        if (not turns or int(t) != len(turns)-1 or int(seat) != len(turns[-1])
                or int(seat) >= n or d not in ('0', '1', '2', '3')
                or not (payload == '-' or payload.startswith('x'))):
            raise RuntimeError('Malformed decision audit')
        turns[-1].append(dict(turn=int(t), seat=int(seat), status=status,
                              effective='URDL'[int(d)],
                              raw=None if payload == '-' else bytes.fromhex(payload[1:]).decode('latin1'),
                              cpu_us=None if cpu == '-1' else int(cpu),
                              wall_us=None if wall == '-1' else int(wall)))
    if not turns or turns.pop():
        raise RuntimeError('Missing audit end frame')
    return frames, turns


def _audit_digest(game):
    # Integrity check for accidental corruption, not authentication. The complete
    # frame sequence is separately recomputed by verify_game from the init data.
    body = dict(seed=game['seed'], names=game['names'], faults=game['faults'],
                recruits=game['recruits'],
                audit={k:v for k,v in game['audit'].items() if k != 'sha256'})
    data = json.dumps(body, separators=(',', ':'), sort_keys=True, allow_nan=False)
    return hashlib.sha256(data.encode('ascii')).hexdigest()


def play(plan, paths, ms, directory, *, audited=False):
    seats = plan['seats']
    n = len(seats)
    m = MAPS[plan['map']]
    if not 1 <= ms <= 2000 or n != plan['mode'] or n not in (2, 4, 8):
        raise ValueError('Invalid CPU budget or seat count')
    if not supports(plan['map'], n) or len(m['starts']) < n:
        raise ValueError(f"{plan['map']} 不适用 {n} 人对局")
    lines = [f"{plan['seed']} {n} {ms} {m['size']}", *m['land'], str(len(m['walls']))]
    lines.extend(' '.join(map(str, v)) for v in m['walls'] + m['starts'][:n])
    lines.extend(str(paths[name]) for name in seats)
    # Native limits per seat: 4s wall for first move, 2s for each subsequent
    # move, CPU budget ms after move one. Watchdog allows all 400 turns.
    opts = {'audited': True} if audited else {}
    out, err = _run('\n'.join(lines) + '\n', timeout=30 + n * (4 + 399 * 2), **opts)
    theme = m['theme']
    states = out.splitlines()
    if audited:
        states, turns = _unpack_audit(states, n)
    frames = [_frame(line, m['name'], theme) for line in states]
    if not frames or not frames[-1]['done'] or len(frames[-1]['players']) != n:
        raise RuntimeError('Incomplete referee output')
    recruits = [[f['turn'], p['id']] for prev, f in zip(frames, frames[1:])
                for p in f['players'] if p['alive'] and p['body'][0] in prev['neutral']]
    game = dict(seed=plan['seed'], names=seats, frames=frames, recruits=recruits,
                faults=err.splitlines())
    row = dict(plan, ranks=_ranks(frames[-1]['players']), turns=frames[-1]['turn'],
               faults=game['faults'],
               final=[dict(alive=p['alive'], length=len(p['body']), death=p['death'],
                           kills=p['kills']) for p in frames[-1]['players']])
    if audited:
        game['audit'] = dict(version=1, map=plan['map'], ms=ms, turns=turns, ranks=row['ranks'],
                             initial=dict(size=m['size'], land=m['land'], walls=m['walls'],
                                          starts=m['starts'][:n], island=m['name'], theme=theme))
        game['audit']['timeout_policy']='retry10-v1'
        game['audit']['sha256'] = _audit_digest(game)
    directory = Path(directory)
    directory.mkdir(parents=True, exist_ok=True)
    target = directory / f"{plan['id']}.json.gz"
    tmp = target.with_suffix('.tmp')
    try:
        with gzip.open(tmp, 'wt', encoding='utf-8', compresslevel=3) as stream:
            stream.write(json.dumps(game, ensure_ascii=False, separators=(',', ':')))
        os.replace(tmp, target)
    finally:
        tmp.unlink(missing_ok=True)
    return row
