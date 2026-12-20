growths = [
    0.96, 0.80, 0.94, 0.98, 0.92, 0.85, 1.16, 1.08, 0.79, 0.95, 9.99, 1.28,
    1.10, 0.96, 9.99, 9.99, 9.99, 9.99, 1.18, 1.04, 1.24,
]
exp = 2618
money = 3991
libraryCap = 19


def levelNeeded(level, growth):
    return int(growth * (level + 1) * (2 * level + 5))


def libraryNeeded(level, growth):
    a = int((level + 2) * 2.5) * growth
    b = (a // 112) * level
    return int(a + b)


for growth in growths:
    level = 1
    available = exp
    while True:
        needed = levelNeeded(level, growth)
        if needed > available:
            break
        available -= needed
        level += 1
    print(f'Level: {level}')

    total = 0
    for i in range(libraryCap):
        total += libraryNeeded(i, growth)
    print(f'Library to cap: {total} ({money // total})')

    level = 0
    available = money
    while True:
        needed = libraryNeeded(level + 1, growth)
        if needed > available:
            break
        available -= needed
        level += 1
    print(f'Unbound library: {level}')
