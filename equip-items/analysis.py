from functools import lru_cache
from pathlib import Path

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
    'HPR',
    'MPR',
]

A_COSTS = [1, 1, 3, 2, 2, 4, 3, 3, 3, 5]
B_COSTS = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10]

inventory = {
    1: 1,
    2: 1,
    5: 2,
    6: 1,
    7: 1,
    9: 2,
    11: 1,
    13: 1,
    14: 2,
    16: 1,
    17: 1,
    18: 2,
    21: 2,
    22: 1,
    23: 3,
    25: 2,
    26: 2,
    27: 1,
    29: 1,
    30: 1,
    33: 1,
    35: 1,
    39: 3,
    40: 1,
    41: 1,
    42: 1,
    45: 5,
    47: 2,
    49: 3,
    54: 1,
    57: 2,
    58: 2,
    60: 1,
    61: 2,
    62: 1,
    63: 1,
    64: 3,
    65: 7,
    66: 1,
    67: 1,
    68: 2,
    69: 1,
    71: 1,
    72: 2,
    73: 1,
    74: 1,
    75: 3,
    76: 2,
    77: 1,
    78: 1,
    80: 1,
    81: 1,
    83: 1,
}

materials = {
    1: 3,
    6: 2,
    7: 3,
    11: 13,
    14: 17,
    19: 4,
    23: 3,
    25: 1,
    29: 3,
    33: 3,
    39: 1,
    41: 4,
    45: 3,
    49: 3,
    57: 6,
    59: 1,
    62: 2,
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


def format_bonus(stat, value):
    if stat in {'HP', 'ATK', 'DEF', 'MAG', 'MND', 'SPD'}:
        return f'{value / 100:.2f}'
    return str(value)


def print_upgrades(title, upgrades, item_names):
    print(title)
    for item_id, (level, path) in sorted(upgrades.items()):
        name = item_names[item_id - 1]
        print(f'- {item_id:03d} {name} +{level} ({path})')


def print_bonuses(available):
    for i, stat in enumerate(cols):
        bonuses = (item[i] for item in available if item[i] > 0)
        values = sorted(bonuses, reverse=True)[:3]
        if not values:
            continue
        total = format_bonus(stat, sum(values))
        label = stat + ':'
        line = f'- {label:<4} {total}'
        if len(values) >= 2:
            breakdown = ' / '.join(
                format_bonus(stat, value) for value in values
            )
            line = f'{line:<12}({breakdown})'
        print(line)


available = []
for i, amount in inventory.items():
    for j in range(min(amount, 3)):
        available.append(subdata[i])

print_bonuses(available)
print('---')

root = Path(__file__).resolve().parent.parent
names = {
    's': (root / 'subequips.txt').read_text(encoding='utf-8').splitlines(),
    'm': (root / 'materials.txt').read_text(encoding='utf-8').splitlines(),
}

print('Crafts:')
crafts = {}
for i in range(1, len(craftdata)):
    craft = craftdata[i]
    requirements = []
    for r in range(4):
        index = r * 2
        if craft[index] == '':
            continue
        requirements.append((craft[index], int(craft[index + 1])))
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
        print(f"- {i:03d} {names['s'][i - 1]} x{craftable}")
        for code, quantity in requirements:
            name = names[code[0]][int(code[1:]) - 1]
            print(f'  - {name} x{quantity}')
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
print_upgrades('Safe upgrades:', safe_upgrades, names['s'])
print('---')
print_upgrades('Aggressive upgrades:', unsafe_upgrades, names['s'])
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

print_bonuses(available)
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

print_bonuses(available)
print('---')
