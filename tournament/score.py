"""Recompute and verify the Flash Snake Arena leaderboards, using only the Python stdlib."""
import argparse
import csv
import gzip
import json
import sys
from collections import Counter
from itertools import combinations
from math import isclose
from pathlib import Path

sys.dont_write_bytecode = True
if __package__:
    from . import intervals, rating
else:
    import intervals
    import rating

HERE = Path(__file__).resolve().parent
RESULTS = HERE.parent / 'results'
COACHES = {'rookie', 'greedy', 'normal', 'hard', 'elite'}
BASELINE = 'greedy'
MODES = (2, 4, 8)
LABELS = {0: '综合', 2: '双人', 4: '四人', 8: '八人'}
# (seat count, numbers of games by format, games with a timeout event, timeout events)
SPECS = {
    'cn': (19, {2: 10260, 4: 2280, 8: 4560}, 485, 7402),
    'global': (28, {2: 6804, 4: 6048, 8: 6048}, 898, 21660),
}


def check(condition, message):
    if not condition:
        raise ValueError(message)


def read(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))


def final_ranks(final):
    # Survivors outrank eliminated players. Break ties with length or last turn.
    keys = [(p['alive'], p['length'] if p['alive'] else p['death']) for p in final]
    return [sum(k > key for k in keys) + (keys.count(key) + 1) / 2 for key in keys]


def load(season):
    roster = read(HERE / season / 'players.json')
    plans = read(HERE / season / 'schedule.json')['plans']
    with gzip.open(RESULTS / season / 'verified.jsonl.gz', 'rt', encoding='utf-8-sig') as f:
        games = [json.loads(line) for line in f]
    count, by_mode, with_fault, fault_count = SPECS[season]
    check(len(roster) == count and COACHES <= roster.keys(), 'Roster mismatch')
    check(len(plans) == len(games) == sum(by_mode.values()), 'Game count mismatch')
    check(Counter(r['mode'] for r in games) == by_mode, 'Format count mismatch')
    check(sum(bool(r['faults']) for r in games) == with_fault, 'Games with faults mismatch')
    check(sum(len(r['faults']) for r in games) == fault_count, 'Fault count mismatch')
    seats_by_map = Counter()
    for i, (plan, game) in enumerate(zip(plans, games), 1):
        tag = f'{season} / game {i}'
        check(game['id'] == i and all(game[k] == plan[k] for k in
              ('id', 'mode', 'map', 'round', 'seed', 'seats')), tag + ': schedule mismatch')
        size = game['mode']
        seats = game['seats']
        check(len(set(seats)) == len(seats) == len(game['final']) == size and
              set(seats) <= roster.keys(), tag + ': bad seats')
        check(game['ranks'] == final_ranks(game['final']), tag + ': bad final ranks')
        for seat, player in enumerate(seats):
            seats_by_map[size, game['map'], seat, player] += 1
        for fault in game['faults']:
            turn, seat, kind = fault.split()
            check(0 <= int(turn) < game['turns'] and 0 <= int(seat) < size and
                  kind == 'cpu_timeout_retry', tag + ': bad timeout event')
    for m in MODES:
        counts = [v for key, v in seats_by_map.items() if key[0] == m]
        check(len(counts) == m * 3 * count and len(set(counts)) == 1, 'Unbalanced seats')
    start = 0
    while start < len(games):
        game = games[start]
        seats = game['seats']
        m = game['mode']
        block = games[start:start + m]
        for j, entry in enumerate(block):
            check(entry['seats'] == seats[j:] + seats[:j] and
                  all(game[k] == entry[k] for k in ('seed', 'map', 'round', 'mode')),
                  f"Incomplete rotation at {game['id']}")
        check(len(block) == m, f"Incomplete rotation at {game['id']}")
        start += m
    return roster, games


def recompute(season, roster, games, bootstrap):
    ids = list(roster)
    reference = read(RESULTS / season / 'official.json')
    scores = {}
    for m in LABELS:
        sample = [g for g in games if m == 0 or g['mode'] == m]
        scores[m] = rating.compute(ids, sample, BASELINE)
        calculated = scores[m]['ranking']
        expected = reference[str(m)]
        if bootstrap and season == 'global':
            sample_ci = intervals.compute(ids, sample, BASELINE, samples=500, seed=2600 + m)
            check(sample_ci['used'] == 500 and not sample_ci['warnings'], 'Bootstrap incomplete')
            calculated = sample_ci['ranking']
        check(len(expected) == len(calculated), 'Ranking size mismatch')
        for result, target in zip(calculated, expected):
            keys = ['name', 'games', 'wins', 'draws', 'avgRank', 'score']
            if bootstrap and season == 'global':
                keys += ['low', 'high']
            for key in keys:
                a, b = result[key], target[key]
                ok = a == b if key in ('name', 'games', 'wins', 'draws') else isclose(
                    a, b, rel_tol=0, abs_tol=1e-7)
                check(ok, f"{season} / {m} / {target['name']} / {key}: got {a}, expected {b}")
    return scores


def build_tables(roster, games, scores, season):
    ids = list(roster)
    idx = {p: i for i, p in enumerate(ids)}
    rank = {m: {row['name']: row for row in obj['ranking']} for m, obj in scores.items()}
    order = list(rank[0])
    faults = [['局号', '地图', '人数', '种子', '回合从零计', '程序', '事件']]
    affected, events, kills, survived = Counter(), Counter(), Counter(), Counter()
    for game in games:
        seats = game['seats']
        for player, stats in zip(seats, game['final']):
            kills[player] += stats['kills']
            survived[player] += int(stats['alive'])
        involved = set()
        for err in game['faults']:
            turn, seat, event = err.split()
            player = seats[int(seat)]
            faults.append([game['id'], game['map'], game['mode'], game['seed'], turn, player, event])
            events[player] += 1
            involved.add(player)
        affected.update(involved)

    board = [['全榜', '正式名次', 'ID', '选手或陪练', '综合', '双人', '四人', '八人',
              '出场', '独胜', '并列第一', '击杀', '存活终局', '受罚局数', '判罚条数']]
    place = 0
    for i, p in enumerate(order, 1):
        row = rank[0][p]
        place += int(p not in COACHES)
        board.append([i, '陪练' if p in COACHES else place, p, roster[p],
                      *(f"{rank[m][p]['score']:.6f}" for m in LABELS), row['games'],
                      row['wins'], row['draws'], kills[p], survived[p], affected[p], events[p]])
    tables = {'standings.csv': board, 'penalties.csv': faults}
    pairs = [['人数', '甲', '乙', '同场局数', '甲胜', '平局', '乙胜', '甲计平胜率%']]
    for m in MODES:
        for a, b in combinations(order, 2):
            cell = scores[m]['matrix'][idx[a]][idx[b]]
            w, d, l = cell['w'], cell['d'], cell['l']
            n = w + d + l
            check(n and (season != 'global' or n == {2: 18, 4: 96, 8: 448}[m]),
                  f'Pair count mismatch: {m}, {a}, {b}')
            pairs.append([m, a, b, n, w, d, l, f"{cell['rate'] * 100:.6f}"])
    tables['pairs.csv'] = pairs
    for m in LABELS:
        matrix = [['行对列%', *order]]
        for a in order:
            line = [a]
            for b in order:
                if a == b:
                    line.append('')
                    continue
                if not m and season == 'global':
                    # The global published matrix gives each format equal weight.
                    rate = sum(scores[k]['matrix'][idx[a]][idx[b]]['rate'] for k in MODES) / 3
                else:
                    rate = scores[m]['matrix'][idx[a]][idx[b]]['rate']
                line.append(f'{100 * rate:.6f}')
            matrix.append(line)
        tables[f"matrix_{m or 'all'}.csv"] = matrix
    return tables


def check_tables(path, tables):
    for name, data in tables.items():
        with (path / name).open(encoding='utf-8-sig', newline='') as f:
            stored = list(csv.reader(f))
        check(len(stored) == len(data), f'{name}: row count mismatch')
        for i, (row, values) in enumerate(zip(stored, data), 1):
            check(row == list(map(str, values)), f'{name}: mismatch at row {i}')


def write_tables(folder, tables):
    folder.mkdir(parents=True, exist_ok=True)
    for name, data in tables.items():
        with (folder / name).open('w', encoding='utf-8-sig', newline='') as f:
            csv.writer(f, lineterminator='\n').writerows(data)


def run(season, export=None, bootstrap=False):
    roster, games = load(season)
    scores = recompute(season, roster, games, bootstrap)
    tables = build_tables(roster, games, scores, season)
    check_tables(RESULTS / season, tables)
    if export is not None:
        folder = export / season
        check(folder.resolve() != (RESULTS / season).resolve(), 'Choose a separate export directory')
        write_tables(folder, tables)
    print(f"{season}: OK | {len(games):,} games | {len(roster) * 4} scores | "
          f"{len(tables['pairs.csv']) - 1:,} pairs | {len(tables['penalties.csv']) - 1:,} timeout events")
    if bootstrap and season == 'global':
        print('  95% intervals verified (500 bootstrap draws for each of four tables)')
    print('  Rank    ID             Overall       2p        4p        8p')
    for row in tables['standings.csv'][1:]:
        if row[1] == '陪练':
            continue
        print(f"{row[1]:6}    {row[2]:14} " + ' '.join(f'{float(x):9.2f}' for x in row[4:8]))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--season', choices=['cn', 'global', 'all'], default='all')
    parser.add_argument('--export', type=Path, metavar='DIR', help='also write CSVs below DIR')
    parser.add_argument('--bootstrap', action='store_true', help='verify global 95%% intervals (slower)')
    args = parser.parse_args()
    for name in (SPECS if args.season == 'all' else [args.season]):
        run(name, args.export, args.bootstrap)


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, KeyError, IndexError) as exc:
        raise SystemExit(f'Check failed: {exc}') from exc

