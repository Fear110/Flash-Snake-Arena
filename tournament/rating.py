"""Bradley–Terry ratings for completed games, including games with faults.

Fit each observed mode separately. Each pair contributes 1/(mode-1) of a
Bernoulli observation (ties give half a win), so each player's total weight
per game is one. In natural log-odds units minimize the summed weighted
negative log likelihood plus sum(x_i**2)/2: independent N(0,1) priors on
ALL strengths, including the baseline. Thus even undefeated, disconnected
and unseen players have finite estimates; unseen strengths are prior means.
Only after fitting, shift the baseline to zero and average modes equally.
400 points corresponds to 10:1 odds. Matrix counts are raw, not weighted.
"""

from itertools import combinations
from math import exp, fsum, log, log1p


def _solve(a, b):
    """Eliminate in place; the Newton matrix is positive definite (I + Laplacian)."""
    n = len(b)
    for i in range(n):
        for j in range(i + 1, n):
            factor = a[j][i] / a[i][i]
            for k in range(i + 1, n):
                a[j][k] -= factor * a[i][k]
            b[j] -= factor * b[i]
    for i in reversed(range(n)):
        b[i] = (b[i] - fsum(a[i][j] * b[j] for j in range(i + 1, n))) / a[i][i]
    return b


def _fit(n, pairs, mode):
    # Each entry contains effective wins for i and j respectively.
    edges = [(i, j, a / (mode - 1), b / (mode - 1))
             for (i, j), (a, b) in sorted(pairs.items())]

    def loss(x):
        terms = [v * v / 2 for v in x]
        for i, j, a, b in edges:
            d = x[i] - x[j]
            terms.append((a + b) * log1p(exp(-abs(d))) + (b * d if d > 0 else -a * d))
        return fsum(terms)

    x = [0.0] * n
    for _ in range(64):
        rhs = [-v for v in x]
        h = [[0.0] * n for _ in x]
        for i in range(n):
            h[i][i] = 1.0
        for i, j, a, b in edges:
            d = x[i] - x[j]
            t = exp(-abs(d))
            residual = (a * t - b if d >= 0 else a - b * t) / (1 + t)
            rhs[i] += residual
            rhs[j] -= residual
            w = (a + b) * t / (1 + t)**2
            h[i][i] += w
            h[j][j] += w
            h[i][j] -= w
            h[j][i] -= w
        step = _solve(h, rhs)
        if max(map(abs, step)) < 1e-11:
            break
        current = loss(x)
        scale = 1.0
        while scale > 1e-12:
            trial = [v + scale * s for v, s in zip(x, step)]
            if loss(trial) <= current + 1e-15 * current:
                x = trial
                break
            scale *= 0.5
        else:
            break
    return x


def compute(players: list[str], rows: list[dict], baseline: str) -> dict:
    """wins/draws count outright/shared firsts; rate counts pairwise ties as ½."""
    n = len(players)
    index = {name: i for i, name in enumerate(players)}
    base = index[baseline]
    stats = [dict(name=name, games=0, wins=0, draws=0, avgRank=None) for name in players]
    totals = [0.0] * n
    matrix = [[dict(w=0, d=0, l=0, rate=None) for _ in players] for _ in players]
    modes = {}
    for row in rows:
        seats, ranks, mode = row['seats'], row['ranks'], row['mode']
        if len(seats) != mode or len(ranks) != mode or len(set(seats)) != mode or mode < 2:
            raise ValueError('mode must match distinct seats and ranks length')
        pairs = modes.setdefault(mode, {})
        entries = sorted((index[name], rank) for name, rank in zip(seats, ranks))
        first = min(ranks)
        shared = ranks.count(first) > 1
        for i, rank in entries:
            stats[i]['games'] += 1
            totals[i] += rank
            if rank == first:
                stats[i]['draws' if shared else 'wins'] += 1
        for (i, ri), (j, rj) in combinations(entries, 2):
            left, right, point = ('w', 'l', 1) if ri < rj else (
                ('l', 'w', 0) if ri > rj else ('d', 'd', 0.5))
            matrix[i][j][left] += 1
            matrix[j][i][right] += 1
            counts = pairs.setdefault((i, j), [0.0, 0.0])
            counts[0] += point
            counts[1] += 1 - point

    fits = [_fit(n, pairs, mode) for mode, pairs in modes.items()]
    for i, item in enumerate(stats):
        item['score'] = (400 / log(10) * fsum(x[i] - x[base] for x in fits)
                         / max(1, len(fits)))
        if item['games']:
            item['avgRank'] = totals[i] / item['games']
        for cell in matrix[i]:
            games = cell['w'] + cell['d'] + cell['l']
            if games:
                cell['rate'] = (cell['w'] + cell['d'] / 2) / games
    stats.sort(key=lambda item: -item['score'])
    return dict(baseline=baseline, ranking=stats, matrix=matrix)
