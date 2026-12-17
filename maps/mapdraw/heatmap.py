from mapdraw.floor import grid_dim

import time

# Break item modifiers
reduce_enemy_count = False
increase_enemy_count = False
double_rare_enemy = False
triple_rare_enemy = False

heatmap_colors = {
  100: (255, 0, 0),  # For pure 100%
  99: (230, 100, 100),  # For the high intermediary values - blended with 50
  50: (255, 255, 255),  # For the halfway point value
  1: (100, 100, 230),  # For the low intermediary values - blended with 50
  0: (50, 50, 50),  # For the pure 0%
}


# The heatmap color for a factor [0, 1]
def heatmap_color(factor):
    if abs(factor - 0.5) < 0.0001:
        return heatmap_colors[50]
    is_low = factor < 0.5
    value = (factor if is_low else factor - 0.5) * 2
    start = heatmap_colors[1] if is_low else heatmap_colors[50]
    end = heatmap_colors[50] if is_low else heatmap_colors[99]
    return tuple(round(s + (e - s) * value) for s, e in zip(start, end))


def read_odds(floor, filename, enemy_target):
    csv_prob_data = {}
    heatmap_values = []
    enemy_names = [e.name for e in floor.enemies]
    with open(filename, 'r') as f:
        tiles_data = f.readlines()[1:]  # Ignore header
        for tile_data in tiles_data:
            cols = tile_data[:-1].split(',')  # Remove newline, split at comma
            x, y = (int(cols[0]), int(cols[1]))
            csv_prob_data[(x, y)] = {}
            for i, name in enumerate(enemy_names):
                value = cols[i + 2]
                # Make sure to remove the % char and turn it back into
                # [0, 1] domain, if it's a probability
                final_value = (
                  float(value[:-1]) / 100
                  if '%' in value
                  else float(value)
                )
                csv_prob_data[(x, y)][name] = final_value
                if name == enemy_target:
                    heatmap_values.append((y, x, final_value))
    # Lastly, we update each cell's color with the expected probability for
    # the heatmap enemy, based on the possible probabilities. We first need to
    # know what the non-zero min value and non-100 max value are; also the list
    # of possible values
    all_values = []
    max_prob = 0
    min_prob = 1
    is_prob_with_full_odds = False
    for heatmap_value in heatmap_values:
        _, _, value = heatmap_value
        if value <= 0.000001:
            continue
        if value > 0.999999:
            is_prob_with_full_odds = True
            continue
        if value > max_prob:
            max_prob = value
        if value < min_prob:
            min_prob = value
        if value not in all_values:
            all_values.append(value)
    # Now we iterate again, computing the gradient and setting the colors:
    for heatmap_value in heatmap_values:
        row, col, value = heatmap_value
        color = None
        if value >= 0.999999 and is_prob_with_full_odds:
            color = heatmap_colors[100]
        elif value <= 0.000001:
            color = heatmap_colors[0]
        else:
            factor = (value - min_prob) / (max_prob - min_prob)
            color = heatmap_color(factor)
        floor.grid[row][col].color = color
    return all_values


def compute_odds(floor, export_txt, export_csv):
    text_file = open("encounter_data.txt", 'w') if export_txt else None
    csv_expected = open("encounter_expected.csv", 'w') if export_csv else None
    csv_prob = open("encounter_probability.csv", 'w') if export_csv else None
    # Enemy counts are global for the floor
    enemy_counts = enemy_count_probabilities(floor)
    if export_txt:
        text_file.write("Enemy count probability distribution:\n\n")
        for count, probability in enemy_counts.items():
            enemy_text = "enemies" if count > 1 else "enemy"
            probability = round(probability * 100, 2)
            text_file.write(f"- {count} {enemy_text}: {probability}%\n")
        text_file.write('\n')
    enemy_names = [e.name for e in floor.enemies]
    if export_csv:
        csv_expected.write(f"X,Y,{','.join(enemy_names)}\n")
        csv_prob.write(f"X,Y,{','.join(enemy_names)}\n")
    csv_prob_data = {}
    prob_cache = {}
    # When iterating, we skip the first and last 2 rows/cols to avoid dealing
    # with missing squares for tile logic - the game doesn't use valid data in
    # those tiles anyway and is likely to crash, so why bother
    for row in range(2, grid_dim - 2):
        print(f"Row {row}...")
        start = time.time()
        for col in range(2, grid_dim - 2):
            cell = floor.grid[row][col]
            # We only care about cells the player can step on
            if cell is None or not cell.walkable:
                continue
            if export_txt:
                text_file.write(f"=== Tile ({col}, {row}) ===\n\n")
            expected = {}
            spawn_probability = {}
            # Check for proximity special tiles that prioritize enemy spawns
            proximity_checks = proximity_spawn_probabilities(floor, row, col)
            if export_txt:
                if len(proximity_checks) > 0:
                    text_file.write("Proximity tile checks:\n\n")
                    for name, probability in proximity_checks:
                        text_file.write(
                          f"- {name}: {round(probability * 100, 2)}%\n"
                        )
                    text_file.write('\n')
                else:
                    text_file.write("No tile checks to be performed\n\n")
            # Global weights set what happens to remainder slots
            enemy_weights = global_enemy_probabilities(floor, row, col)
            if export_txt:
                text_file.write("Global spawn probabilities:\n\n")
                for enemy, probability in enemy_weights.items():
                    probability = round(probability * 100, 2)
                    text_file.write(f"- {enemy}: {probability}%\n")
                text_file.write('\n')
            # Now we simulate enemy spawns to brute force all possible battle
            # encounters and their probabilities
            possible_battles = []
            cache_key = f"{proximity_checks}|{enemy_weights}"
            if cache_key in prob_cache:
                possible_battles = prob_cache[cache_key]
            else:
                for count, count_prob in enemy_counts.items():
                    possible_battles += compute_encounters(
                      floor, count, count_prob,
                      proximity_checks, enemy_weights, [],
                    )
                prob_cache[cache_key] = possible_battles
            # We iterate over the possible battles, adding up probabilities for
            # each enemy to figure expected number and probability of at least
            # one
            for name in enemy_names:
                expected[name] = 0
                spawn_probability[name] = 0
                for battle in possible_battles:
                    spawns, probability = battle
                    expected[name] += spawns.count(name) * probability
                    if name in spawns:
                        spawn_probability[name] += probability
            # Export the text data in both txt and csv formats
            if export_txt:
                text_file.write("Final spawn probabilities:\n\n")
                for name in enemy_names:
                    if expected[name] == 0:
                        continue
                    expected_count = round(expected[name], 4)
                    prob = round(spawn_probability[name] * 100, 2)
                    text_file.write(
                      f"- {name}: Expected {expected_count}, " +
                      f"at least one: {prob}%\n",
                    )
                text_file.write('\n')
            if export_csv:
                # Write the resulting expected count in its own csv file
                csv_expected.write(f"{col},{row},")
                expecteds = [
                  str(round(expected[name], 4)) for name in enemy_names
                ]
                csv_expected.write(','.join(expecteds))
                csv_expected.write('\n')
                # Write the resulting probability to spawn in its own csv file
                csv_prob.write(f"{col},{row},")
                probs = [spawn_probability[name] for name in enemy_names]
                probs = [f"{round(prob * 100, 2)}%" for prob in probs]
                csv_prob.write(','.join(probs))
                csv_prob.write('\n')
        end = time.time()
        print(end - start)
    # Close the text files so they can be flushed to disk
    if export_txt:
        text_file.close()
    if export_csv:
        csv_expected.close()
        csv_prob.close()


def enemy_count_probabilities(floor):
    # Basic logic found from game - calculate ranges and evenly distribute odds
    lower = 1 if floor.floor < 4 else 2
    upper = min(5, floor.floor + 2)
    probs = {}
    for i in range(lower, upper + 1):
        probs[i] = 1 / (upper - lower + 1)
    # Break item logic - lowering enemy count shifts values down
    if reduce_enemy_count and not increase_enemy_count:
        # If the lower bound was above 1, we just cancel the highest value and
        # make it lower - 1, otherwise we stack the max value's prob into 1's
        if lower > 1:
            probs[lower - 1] = probs[upper]
            del probs[upper]
        else:
            probs[1] += probs[upper]
            del probs[upper]
    # Break item logic - increasing enemy count shifts values up
    if increase_enemy_count and not reduce_enemy_count:
        # If the upper bound was below 5, we just cancel the lowest value and
        # make it upper + 1, otherwise we stack the min value's prob into 5's
        if upper < 5:
            probs[upper + 1] = probs[lower]
            del probs[lower]
        else:
            probs[5] += probs[lower]
            del probs[lower]
    return probs


def proximity_spawn_probabilities(floor, row, col):
    cells_to_check = [
      # Distance 0
      (floor.grid[row][col], 0),
      # Distance 1
      (floor.grid[row][col + 1], 1),
      (floor.grid[row][col - 1], 1),
      (floor.grid[row + 1][col], 1),
      (floor.grid[row - 1][col], 1),
      # Distance 2
      (floor.grid[row][col + 2], 2),
      (floor.grid[row][col - 2], 2),
      (floor.grid[row + 2][col], 2),
      (floor.grid[row - 2][col], 2),
      (floor.grid[row + 1][col + 1], 2),
      (floor.grid[row - 1][col - 1], 2),
      (floor.grid[row - 1][col + 1], 2),
      (floor.grid[row + 1][col - 1], 2),
      # Distance 3
      (floor.grid[row][col + 3], 3),
      (floor.grid[row][col - 3], 3),
      (floor.grid[row + 3][col], 3),
      (floor.grid[row - 3][col], 3),
      (floor.grid[row + 1][col + 2], 3),
      (floor.grid[row - 1][col - 2], 3),
      (floor.grid[row + 2][col + 1], 3),
      (floor.grid[row - 2][col - 1], 3),
      (floor.grid[row - 1][col + 2], 3),
      (floor.grid[row + 1][col - 2], 3),
      (floor.grid[row + 2][col - 1], 3),
      (floor.grid[row - 2][col + 1], 3),
    ]
    prob_checks = []
    # For each of the 25 vicinity cells, check if it matches a special tile,
    # and add that data to the probability checks that will be returned
    for cell, distance in cells_to_check:
        if cell is None:
            continue
        for tile in floor.tile_proximities:
            graphic_match = (
              cell.tile == tile.graphic_id or
              cell.decorator == tile.graphic_id
            )
            if graphic_match and distance <= tile.max_dist:
                prob_checks += [(tile.name, tile.value(distance))]
    return prob_checks


def global_enemy_probabilities(floor, row, col):
    # First we add up all the available weights for this tile
    weight_sum = 0
    for enemy in floor.enemies:
        weight_sum += enemy.weight_at_coord(
          col, row, double_rare_enemy, triple_rare_enemy
        )
    # Then we divide each individual weight by the sum, to get individual
    # probabilities
    probs = {}
    if weight_sum == 0:
        return probs
    for enemy in floor.enemies:
        probs[enemy.name] = enemy.weight_at_coord(
          col, row, double_rare_enemy, triple_rare_enemy
        ) / weight_sum
    return probs


def compute_encounters(
  floor, remaining, base_prob, proximity, weights, spawned,
):
    # If there are no remaining slots, there is nothing to do, so just return
    if remaining == 0:
        return [(spawned, base_prob)]
    # If we have remaining proximity checks, we perform those
    if len(proximity) > 0:
        check_name, check_prob = proximity[0]
        # Success spawns an enemy, so it reduces the remaining slots by 1
        success_result = compute_encounters(
          floor,
          remaining - 1,
          base_prob * check_prob,
          proximity[1:],
          weights,
          spawned + [check_name],
        )
        # Failure does not, so it keeps the remaining slots
        failure_result = compute_encounters(
          floor,
          remaining,
          base_prob * (1 - check_prob),
          proximity[1:],
          weights,
          spawned,
        )
        # We simply return the possible outcomes from either branch
        return success_result + failure_result
    # Otherwise, we just follow the global weights - we iterate on each
    # outcome recursively, following the same logic as we did for proximity's
    # boolean check
    results = []
    for name, probability in weights.items():
        if probability == 0:
            continue
        results += compute_encounters(
          floor,
          remaining - 1,
          base_prob * probability,
          proximity,
          weights,
          spawned + [name],
        )
    return results
