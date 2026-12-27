from scipy.stats import binom
import math

scenarios = [
  ("013 Power Bracer", [(11, 0.086),  (8, 0.097)]),
  ("015 Shuten Douji's Armband", [(8, 0.010)]),
  ("017 Heavy Leather Armor", [(5, 0.086)]),
  ("022 Principia First Edition", [(8, 0.021)]),
  ("023 Symbol of Faith", [(13, 0.010)]),
  ("024 Enigma Machine", [(13, 0.003)]),
  ("025 Ancient Wooden Letterpress", [(10, 0.086),  (12, 0.086)]),
  ("027 Leeuwenhoek Lens", [(1, 0.108),  (12, 0.028)]),
  ("045 Aldebaran Memory Stone", [(1, 0.432),  (16, 0.057)]),
  ("049 Ominous Gemstone", [(6, 0.057)]),
  ("050 Coagulated Blood Gem", [(5, 0.036)]),
  ("057 Demon Core", [(9, 0.057)]),
  ("064 Shabby Katashiro", [(12, 0.015),  (1, 0.864),  (1, 0.086)]),
  ("065 Sticky Aubergine Dream", [(12, 0.057),  (1, 0.864),  (13, 0.115)]),
  ("067 Spire-Illuminating Lantern", [(9, 0.064)]),
  ("068 CatClaw", [(8, 0.018),  (6, 0.072)]),
  ("069 Deep Ring", [(1, 0.216),  (16, 0.086)]),
  ("070 Environmental Puzzle Hallucination", [(12, 0.057)]),
  ("071 Bone Scrap", [(5, 0.064)]),
  ("083 Broken Lead Heart", [(9, 0.002)]),
  ("091 Blood-Soaked Scoria", [(16, 0.002)]),
  ("095 Unusual Box", [(6, 0.002)]),
  ("001 Bronze Ingot", [(19, 0.086),  (9, 0.115),  (16, 0.172)]),
  ("006 Amalgam Flask", [(8, 0.086),  (12, 0.115),  (12, 0.172)]),
  ("025 Mystic Amethyst", [(8, 0.158),  (16, 0.144)]),
  ("029 Dark Onyx", [(12, 0.129),  (13, 0.064),  (9, 0.138),  (5, 0.138)]),
  ("037 Ghost's Withered Silvergrass", [(6, 0.108)]),
  ("049 Strange Metal Fragment", [(9, 0.126)]),
  ("057 Nightmare Incisor", [(12, 0.043),  (13, 0.138),  (5, 0.230)]),
  ("059 Big Kedama Mustache", [(8, 0.115),  (11, 0.144),  (8, 0.144)]),
  ("062 Occultic Cube", [(12, 0.115),  (6, 0.158)]),
]
for item, rolls in scenarios:
    print('-----')
    print(item)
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
