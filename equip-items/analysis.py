from functools import lru_cache

cols = [
    'HP',
    'MP',
    'TP',
    'ATK',
    'DEF',
    'MAG',
    'MND',
    'SPD',
    'ACC',
    'EVA',
    'FIR',
    'CLD',
    'WND',
    'NTR',
    'MYS',
    'SPI',
    'DRK',
    'PHY',
    'PSN',
    'PAR',
    'HVY',
    'SHK',
    'TRR',
    'SIL',
    'DTH',
    'DBF',
    'HP-Regen',
    'MP-Regen',
]

A_COSTS = [1, 1, 3, 2, 2, 4, 3, 3, 3, 5]
B_COSTS = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10]

inventory = {
    13: 1,
    # 17: 1,
    # 18: 1,
    # 21: 1,
    # 29: 1,
    # 39: 2,
    # 54: 1,
    # 61: 1,
    1: 999,
    2: 999,
    3: 999,
    5: 999,
    6: 999,
    9: 999,
    13: 999,
    14: 999,
    17: 999,
    18: 999,
    21: 999,
    25: 999,
    26: 999,
    29: 999,
    30: 999,
    35: 999,
    39: 999,
    43: 999,
    47: 999,
    54: 1,
    61: 999,
    62: 999,
    63: 999,
    75: 1,
    89: 1,
    105: 1,
}

materials = {
    # 19: 4,
    # 23: 2,
    # 41: 2,
    1: 999,
    6: 999,
    14: 999,
    19: 4,
    23: 999,
    33: 999,
    39: 999,
    41: 999,
    45: 999,
    59: 999,
}


def max_upgrade(item_copies, material_copies, keep_three=False):
    keep = 3 if keep_three else 1
    duplicates = max(0, item_copies - keep)
    materials = max(0, material_copies)

    @lru_cache(None)
    def search(level, mats, dups):
        if level == len(A_COSTS):
            return 0, 0, ""

        best = (0, 0, "")
        for path, m_cost, d_cost in (
            ("A", A_COSTS[level], 0),
            ("B", 0, B_COSTS[level]),
        ):
            if mats >= m_cost and dups >= d_cost:
                gained, cost, suffix = search(
                    level + 1, mats - m_cost, dups - d_cost
                )
                candidate = (gained + 1, cost + m_cost + d_cost, path + suffix)
                if (
                    candidate[0] > best[0] or
                    (candidate[0] == best[0] and candidate[1] < best[1])
                ):
                    best = candidate
        return best

    gained, _, path = search(0, materials, duplicates)
    return (gained, path)


with open('sub-base-effects.csv', 'r') as f:
    subdata = [x[:-1].split(',') for x in f.readlines()]
    for i in range(1, len(subdata)):
        for j in range(len(subdata[0])):
            subdata[i][j] = 0 if subdata[i][j] == '' else int(subdata[i][j])

with open('sub-craft.csv', 'r') as f:
    craftdata = [x[:-1].split(',') for x in f.readlines()]

available = []
for i, amount in inventory.items():
    for j in range(min(amount, 3)):
        available.append(subdata[i])

for i in range(len(cols)):
    values = sorted([x[i] for x in available], reverse=True)[:3]
    print(cols[i], sum(values), '|', ' / '.join([str(x) for x in values]))
print('---')

crafts = {}
for i in range(1, len(craftdata)):
    craft = craftdata[i]
    requirements = []
    for r in range(4):
        index = r * 2
        if craft[index] == '':
            continue
        requirements.append((craft[index], int(craft[index+1])))
    ravailable = []
    for req in requirements:
        index = int(req[0][1:])
        collection = inventory if req[0][0] == 's' else materials
        amount = collection.get(index)
        if req[0][0] == 's' and index in crafts:
            amount += crafts[index]
        ravailable.append(0 if amount is None else amount)
    craftable = min(
        [ravailable[r] // requirements[r][1] for r in range(len(requirements))]
    )
    if craftable > 0:
        crafts[i] = craftable
print('Crafts:', crafts)
print('---')

total_keys = inventory.keys() | crafts.keys()
safe_upgrades = {}
safe_inventory = {}
unsafe_upgrades = {}
unsafe_inventory = {}
for i in total_keys:
    existing = inventory[i] if i in inventory else 0
    craftable = crafts[i] if i in crafts else 0
    # Safe scenario - 3 required / Agressive scenario - 1 required
    for x in [3, 1]:
        upgrades = safe_upgrades if x == 3 else unsafe_upgrades
        new_inventory = safe_inventory if x == 3 else unsafe_inventory
        missing = max(0, x - existing)
        crafted = min(craftable, missing)
        upgrade = max_upgrade(
            existing + crafted,
            craftable - crafted,
            x == 3
        )
        consumed = 0
        if upgrade[0] > 0:
            upgrades[i] = upgrade
            consumed = sum([
                0 if x == 'A' else B_COSTS[i] for i, x in enumerate(upgrade[1])
            ])
        new_inventory[i] = existing + crafted - consumed
print('Safe upgrades:', safe_upgrades)
print('---')
print('Aggressive upgrades:', unsafe_upgrades)
print('---')

available = []
for i, amount in safe_inventory.items():
    for j in range(min(amount, 3)):
        base = subdata[i][::]
        if i in safe_upgrades:
            level = safe_upgrades[i][0]
            for k in range(len(cols)):
                base[k] += int(base[k] * level * base[-1] / 100)
        available.append(base)

for i in range(len(cols)):
    values = sorted([x[i] for x in available], reverse=True)[:3]
    print(cols[i], sum(values), '|', ' / '.join([str(x) for x in values]))
print('---')

available = []
for i, amount in unsafe_inventory.items():
    for j in range(min(amount, 3)):
        base = subdata[i][::]
        if i in unsafe_upgrades:
            level = unsafe_upgrades[i][0]
            for k in range(len(cols)):
                base[k] += int(base[k] * level * base[-1] / 100)
        available.append(base)

for i in range(len(cols)):
    values = sorted([x[i] for x in available], reverse=True)[:3]
    print(cols[i], sum(values), '|', ' / '.join([str(x) for x in values]))
print('---')
