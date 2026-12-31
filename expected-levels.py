from pathlib import Path

ids_path = Path(__file__).with_name('character-ids.txt')
character_ids = ids_path.read_text(encoding='utf-8-sig').splitlines()
growths = [
    0.96, 0.80, 0.94, 0.98, 0.92, 0.85, 1.16, 1.08, 0.79, 0.95, 1.24, 1.28,
    1.10, 0.96, 9.99, 9.99, 9.99, 9.99, 1.18, 1.04, 1.24, 9.99, 1.25, 1.32,
    9.99, 0.80,
]
exp = 9105
money = 14967
library_cap = 27


def level_needed(level, growth):
    return int(growth * (level + 1) * (2 * level + 5))


def library_needed(level, growth):
    a = int((level + 2) * 2.5) * growth
    b = (a // 112) * level
    return int(a + b)


characters = sorted(zip(growths, character_ids), key=lambda pair: pair[0])
for index, (growth, character_id) in enumerate(characters):
    if index:
        print('---')

    level = 1
    available = exp
    while True:
        needed = level_needed(level, growth)
        if needed > available:
            break
        available -= needed
        level += 1
    print(f'Level: {level} ({character_id})')

    total = 0
    for i in range(library_cap):
        total += library_needed(i, growth)
    print(f'Library to cap: {total} ({money // total})')

    level = 0
    available = money
    while True:
        needed = library_needed(level + 1, growth)
        if needed > available:
            break
        available -= needed
        level += 1
    print(f'Unbound library: {level}')
