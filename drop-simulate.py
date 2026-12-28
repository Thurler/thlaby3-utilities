import math
from itertools import combinations_with_replacement

from scipy.stats import binom

scenarios = [
    ("001 Taikan's Pine Sugar", [(8, 0.086), (4, 0.115)]),
    ("006 Saviour Schnapps", [(1, 0.432)]),
    ("011 Getitup!", [(1, 0.108), (1, 0.010), (11, 0.072)]),
    ("017 Heavy Leather Armor", [(7, 0.086), (10, 0.086)]),
    ("021 Treasure-Bound Manuscript", [(9, 0.115), (1, 0.864), (3, 0.115)]),
    ("023 Symbol of Faith", [(18, 0.010)]),
    ("024 Enigma Machine", [(18, 0.003)]),
    ("027 Leeuwenhoek Lens", [(6, 0.108), (12, 0.028)]),
    ("029 Jaggy Leaf", [(9, 0.086), (11, 0.010)]),
    ("030 Counter Scarf", [(9, 0.021), (1, 0.432), (14, 0.086)]),
    ("041 Safety Goggles", [(8, 0.090), (3, 0.115)]),
    ("042 Flying Machine", [(3, 0.014)]),
    ("045 Aldebaran Memory Stone", [(6, 0.432), (16, 0.057)]),
    ("047 Spirit Barrier Sign", [(3, 0.115)]),
    ("050 Coagulated Blood Gem", [(7, 0.036), (10, 0.036)]),
    ("056 Impact-Resistant Polymer Liquid", [(4, 0.086)]),
    ("064 Shabby Katashiro", [(14, 0.015), (1, 0.864), (1, 0.086)]),
    ("065 Sticky Aubergine Dream", [(14, 0.057), (6, 0.864), (18, 0.115)]),
    ("068 CatClaw", [(8, 0.018), (6, 0.072), (7, 0.086)]),
    ("069 Deep Ring", [(6, 0.216), (16, 0.086)]),
    ("071 Bone Scrap", [(7, 0.064), (14, 0.057), (10, 0.064)]),
    ("072 Moon of the Eyeball", [(4, 0.043)]),
    ("073 Minette Mage's Silvervine", [(7, 0.057)]),
    ("074 Champion's Windbomb", [(8, 0.043)]),
    ("076 Thief Gloves", [(14, 0.043)]),
    ("077 Momijihime", [(1, 0.216), (1, 0.021), (3, 0.043)]),
    ("079 Ninja Palm", [(4, 0.043)]),
    ("081 Mist Piercer", [(1, 0.216)]),
    ("089 Pure Sake - Wild Boar", [(7, 0.014)]),
    ("090 Illegal LAN-Connected Yakuza Gun", [(4, 0.014)]),
    ("093 Blue Chemistry Pack", [(1, 0.108)]),
    ("103 Joy Capsule", [(8, 0.007)]),
    ("111 Defense Staff", [(3, 0.003)]),
    ("001 Bronze Ingot", [(19, 0.086), (9, 0.115), (16, 0.172), (14, 0.115)]),
    ("002 Tamahagane Ingot", [(3, 0.010)]),
    ("006 Amalgam Flask", [(8, 0.086), (12, 0.115), (12, 0.172), (11, 0.115)]),
    ("014 Moonstone", [(1, 0.360), (6, 0.432), (1, 0.576), (1, 0.057), (1, 0.648)]),
    ("021 Wind Topaz", [(3, 0.115), (3, 0.115)]),
    ("027 Spirit Opal", [(3, 0.079)]),
    ("029 Dark Onyx", [(14, 0.129), (18, 0.064), (9, 0.138), (17, 0.138), (4, 0.129)]),
    ("033 Old Coin Purse", [(19, 0.129), (4, 0.129)]),
    ("035 Youkai's Geta", [(14, 0.115)]),
    ("041 Tanned Beast Leather", [(9, 0.064), (8, 0.230), (14, 0.115), (7, 0.108)]),
    ("042 Beast Claw Accessory", [(7, 0.054)]),
    ("043 Large Feather", [(11, 0.129)]),
    ("057 Nightmare Incisor", [(14, 0.043), (18, 0.138), (17, 0.230), (8, 0.086)]),
    ("058 Great Nightmare Weapon", [(8, 0.028)]),
    ("063 Alluring Despair", [(4, 0.108)]),
    ("064 Fool's Petal", [(11, 0.086), (4, 0.086)]),
]

for item, rolls in scenarios:
    print('-----')
    print(item)
    for n, p in rolls:
        print(f'P(at least 1/{n}) = {binom.sf(0, n, p)}')

    groups = range(len(rolls))
    probabilities = []
    cumulative = 0
    while True:
        count = len(probabilities)
        probabilities.append([binom.pmf(count, n, p) for n, p in rolls])

        # Each combination assigns exactly count drops to the roll groups.
        exact = 0
        for drops in combinations_with_replacement(groups, count):
            exact += math.prod(
                probabilities[drops.count(i)][i] for i in groups
            )

        cumulative += exact
        total = 1 - cumulative
        print(f'P(at least {count + 1}) = {total}')
        if total < 0.8:
            break
