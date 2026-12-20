from scipy.stats import binom
import math

scenarios = [
  [(1, 0.108),  (1, 0.010)],
  [(11, 0.086),  (3, 0.097)],
  [(3, 0.010)],
  [(1, 0.086)],
  [(3, 0.021)],
  [(10, 0.010)],
  [(10, 0.003)],
  [(10, 0.086),  (3, 0.086)],
  [(10, 0.021),  (1, 0.432),  (1, 0.043)],
  [(1, 0.108),  (3, 0.028)],
  [(1, 0.432),  (4, 0.057)],
  [(1, 0.036)],
  [(3, 0.057)],
  [(11, 0.015),  (1, 0.864),  (1, 0.086)],
  [(11, 0.057),  (1, 0.864),  (10, 0.115)],
  [(3, 0.064)],
  [(1, 0.216),  (4, 0.086)],
  [(3, 0.057)],
  [(1, 0.064)],
  [(1, 0.216),  (1, 0.021)],
  [(3, 0.002)],
  [(4, 0.002)],
  [(19, 0.086),  (9, 0.115),  (4, 0.172)],
  [(8, 0.086),  (12, 0.115),  (3, 0.172)],
  [(1, 0.360),  (1, 0.432),  (1, 0.576),  (1, 0.057)],
  [(3, 0.158),  (4, 0.144)],
  [(11, 0.129),  (10, 0.064),  (3, 0.138),  (1, 0.138)],
  [(3, 0.126)],
  [(11, 0.043),  (10, 0.138),  (1, 0.230)],
  [(8, 0.115),  (11, 0.144),  (3, 0.144)],
  [(3, 0.115)],
]
for rolls in scenarios:
    print('-----')
    pless = [binom.sf(0, n, p) for n, p in rolls]

    for i in range(len(rolls)):
        n, _ = rolls[i]
        p = pless[i]
        print(f'P(at least 1/{n}) = {p}')
    total = 1 - math.prod([1 - p for p in pless])
    print(f'P(at least 1) = {total}')

    if total < 0.8:
        continue

    pzeros = [binom.pmf(0, n, p) for n, p in rolls]
    pones = [binom.pmf(1, n, p) for n, p in rolls]
    ptwos = [binom.pmf(2, n, p) for n, p in rolls]

    pzero = math.prod(pzeros)
    pone = 0
    for i in range(len(rolls)):
        pone += pones[i] * math.prod(pzeros[:i] + pzeros[i + 1:])
    total = 1 - (pzero + pone)
    print(f'P(at least 2) = {total}')

    if total < 0.8:
        continue

    ptwo = 0
    for i in range(len(rolls)):
        ptwo += ptwos[i] * math.prod(pzeros[:i] + pzeros[i + 1:])
        for j in range(i, len(rolls)):
            p = pones[i] * pones[j]
            for k in range(len(rolls)):
                if k == i or k == j:
                    continue
                p *= pzeros[k]
            ptwo += p
    print(f'P(at least 3) = {1 - (pzero + pone + ptwo)}')
