# An enemy spawn weight, possibly conditioned to grid positions
class EnemyWeight:
    def __init__(self, value, condition=None):
        self.value = value
        self.condition = (
          condition
          if condition is not None
          else lambda x, y: True
        )


# An enemy that can spawn, with its associated weights
class Enemy:
    def __init__(self, name, rare, weights):
        self.name = name
        self.rare = rare
        self.weights = weights

    def weight_at_coord(self, x, y, double_rare_enemy, triple_rare_enemy):
        for weight in self.weights:
            if weight.condition(x, y):
                value = weight.value
                if self.rare and double_rare_enemy:
                    value += weight.value
                if self.rare and triple_rare_enemy:
                    value += 2 * weight.value
                return value
        return 0


# A special tile spawn check that might force an enemy's spawn
class TileProximity:
    def __init__(self, name, graphic_id, max_dist, weight):
        self.name = name
        self.graphic_id = graphic_id
        self.max_dist = max_dist
        self.weight = weight

    def value(self, distance):
        return min(1, self.weight / (100 * (distance + 1)))
