"""Percentile bootstrap for the read-only league score panel (stdlib only).

One draw = ALL cyclic seat rotations of one group on one map/seed/round.
Keep the original point estimates, faults and all. Do not split missing blocks
into individual matches or mix different game modes in the sampling pool.
"""
from collections import defaultdict
from itertools import combinations
from math import fsum, isfinite, log
from random import Random

if __package__:
    from . import rating
else:
    import rating


def _quantile(sorted_values, q):
    pos = (len(sorted_values) - 1) * q
    lo = int(pos)
    hi = min(lo + 1, len(sorted_values) - 1)
    return sorted_values[lo] + (sorted_values[hi] - sorted_values[lo]) * (pos - lo)


def _blocks(index, rows):
    groups = defaultdict(list)
    for row in rows:
        m, names, ranks = row['mode'], row['seats'], row['ranks']
        if (type(m) is not int or m not in (2, 4, 8) or len(names) != m
                or len(set(names)) != m or not all(p in index for p in names)
                or len(ranks) != m or not all(isfinite(r) and 1 <= r <= m for r in ranks)):
            raise ValueError('对局模式、席位或名次无效')
        if not isinstance(row.get('map'), str) or any(type(row.get(k)) is not int for k in ('round', 'seed')):
            raise ValueError('需要地图、轮次和种子才能识别轮座组')
        seats = tuple(index[p] for p in names)
        key = m, row['round'], row['map'], row['seed'], tuple(sorted(seats))
        groups[key].append((seats, ranks))
    for key, games in sorted(groups.items()):
        m = key[0]
        order = games[0][0]
        expected = {order[k:] + order[:k] for k in range(m)}
        valid = len(games) == m and {s for s, _ in games} == expected
        yield m, key[-1], games, valid


def _pack(games, shifts):
    # Two non-negative counters per pair, in half-wins. Each fits within
    # 2 * total games even if one block is drawn every time. No cross-carry.
    # This makes a sampled block a single integer add, not m*C(m,2) updates.
    packed = 0
    for seats, ranks in games:
        for (i, a), (j, b) in combinations(sorted(zip(seats, ranks)), 2):
            left = 2 if a < b else (0 if a > b else 1)
            x, y = shifts[i, j]
            packed += (left << x) + ((2 - left) << y)
    return packed


def _unpack(total, shifts, mask):
    pairs = {}
    for key, (x, y) in shifts.items():
        a, b = (total >> x) & mask, (total >> y) & mask
        if a or b:
            pairs[key] = (a / 2, b / 2)
    return pairs


def compute(players, rows, baseline, samples=200, seed=42):
    """Return JSON-safe intervals in rating.compute ranking order, no writes.

    Pass the same completed rows as the leaderboard, already filtered for mode.
    Only the event controller knows how many whole groups are still to come.
    """
    if type(samples) is not int or not 1 <= samples <= 1000 or type(seed) is not int:
        raise ValueError('重抽样次数须为 1–1000 的整数，种子须为整数')
    n = len(players)
    index = {p: i for i, p in enumerate(players)}
    if not 2 <= n <= 28 or n != len(index) or baseline not in index:
        raise ValueError('需要 2–28 位不同选手及有效基准')
    rows = list(rows)
    bits = max(1, (2 * len(rows)).bit_length())
    shifts = {pair: (2 * k * bits, (2 * k + 1) * bits)
              for k, pair in enumerate(combinations(range(n), 2))}
    mask = (1 << bits) - 1
    base = index[baseline]
    pools, strata, seen = {}, {}, {}
    eligible = set(range(n))
    notes = []
    for mode, members, games, complete in _blocks(index, rows):
        if mode not in pools:
            pools[mode] = []
            strata[mode] = dict(mode=mode, blocks=0, excluded=0, games=0)
            seen[mode] = [0] * n
        s = strata[mode]
        s['games'] += len(games)
        if not complete:
            s['excluded'] += len(games)
            continue
        pools[mode].append(_pack(games, shifts))
        s['blocks'] += 1
        for i in members:
            seen[mode][i] += 1

    if not pools:
        notes.append('暂无已完成对局。')
        eligible.clear()
    for mode, pool in pools.items():
        s = strata[mode]
        if s['excluded']:
            notes.append(f"{mode} 人模式有 {s['excluded']} 局未组成完整轮座，仅计入原分，未用于区间。")
        if len(pool) < 2:
            notes.append(f'{mode} 人模式不足 2 个完整轮座组，不估计区间。')
            eligible.clear()
            continue
        if len(pool) < 10 or min(seen[mode]) < 5:
            notes.append(f'{mode} 人模式完整组较少或选手覆盖不足，区间可能偏窄或退化。')
        edges = _unpack(sum(pool), shifts, mask)
        linked = {base}
        for _ in range(n - 1):
            for i, j in edges:
                if i in linked or j in linked:
                    linked.update((i, j))
        if len(linked) < n or not seen[mode][base]:
            notes.append(f'{mode} 人模式中与基准没有连通对阵的选手不显示区间。')
        eligible.intersection_update(linked if seen[mode][base] else set())

    if samples < 200:
        notes.append('少于 200 次重抽样，仅作快速预览。')
    ranking = rating.compute(players, rows, baseline)['ranking']
    draws = [[] for _ in players]
    rng = Random(seed)
    if len(eligible) > 1:
        for _ in range(samples):
            fits = []
            for mode, pool in pools.items():
                total = sum(rng.choices(pool, k=len(pool)))
                fits.append(rating._fit(n, _unpack(total, shifts, mask), mode))
            for i in eligible:
                draws[i].append(400 / log(10) * fsum(x[i] - x[base] for x in fits) / len(fits))
    for r in ranking:
        i = index[r['name']]
        values = sorted(draws[i])
        r.update(low=_quantile(values, .025) if values else None,
                 high=_quantile(values, .975) if values else None,
                 blocks=sum(counts[i] for counts in seen.values()))
    if any(r['low'] is not None and r['low'] == r['high'] and r['name'] != baseline for r in ranking):
        notes.append('部分区间退化为单点，不代表真实误差为零。')
    return dict(baseline=baseline, ranking=ranking, confidence=.95,
                samples=samples, used=len(draws[base]), seed=seed, games=len(rows),
                strata=list(strata.values()), warnings=notes)
