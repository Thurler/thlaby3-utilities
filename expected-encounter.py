import csv


def always(x, y):
    return True


def oblivion1fstart(x, y):
    return (
        x > 83 or
        (80 < x and x < 84 and 44 < y and y < 75) or
        (71 < x and x < 81 and 47 < y and y < 74) or
        (x == 76 and 73 < y and y < 77)
    )


def oblivion1fend(x, y):
    return not oblivion1fstart(x, y)


def anguish2fstart(x, y):
    return y > 79


def anguish2fend(x, y):
    return not anguish2fstart(x, y)


target = 'anguish_2f'
func = anguish2fstart
factor = 18.75

with open(f'maps/encounter-csvs/{target}_expected.csv', 'r') as f:
    rawdata = [x[:-1].split(',') for x in f.readlines()]

enemies = rawdata[0][2:]
data = {}
for tile in rawdata[1:]:
    x, y = int(tile[0]), int(tile[1])
    data[(x, y)] = [float(i) for i in tile[2:]]

totals = {}
for enemy in enemies:
    totals[enemy] = 0
count = 0
for tile, expected in data.items():
    x, y = tile
    if not func(x, y):
        continue
    count += 1
    for i in range(len(enemies)):
        totals[enemies[i]] += expected[i]

for enemy in enemies:
    expected = totals[enemy] / count
    print(f'{enemy}:', expected, '/', expected * factor)
print(f'Tiles: {count}')

enemy_info = {}
with open('encounter-data.csv', newline='') as f:
    for row in csv.DictReader(f):
        drops = []
        i = 1
        while f'Drop {i} Name' in row:
            name = row[f'Drop {i} Name']
            percent = row[f'Drop {i} Percent']
            if name:
                drops.append((name, float(percent.rstrip('%')) / 100))
            i += 1
        enemy_info[row['Enemy Name']] = {
            'exp': int(row['EXP']),
            'gold': int(row['Gold']),
            'drops': drops,
        }

total_exp = 0.0
total_money = 0.0
for enemy in enemies:
    total = totals[enemy] / count * factor
    info = enemy_info.get(enemy)
    if info is None:
        continue
    total_exp += total * info['exp']
    total_money += total * info['gold']

print(f'Expected EXP: {total_exp}')
print(f'Expected Money: {total_money}')

for enemy in enemies:
    total = totals[enemy] / count * factor
    info = enemy_info.get(enemy)
    if info is None:
        continue
    n = int(total)
    if n < 1:
        continue
    print(enemy)
    for drop_name, drop_percent in info['drops']:
        print(f'  {drop_name}: {n}x @ {drop_percent:g}')
