from mapdraw.data import *
from mapdraw.floor import img_size
from mapdraw.heatmap import compute_odds, read_odds
from mapdraw.draw import draw, draw_legend

import math

floor = Oblivion1F()
# floor = Oblivion2F()
# floor = Oblivion3F()
# floor = DreamPath1F()
# floor = DreamPath2F()
# floor = Despair1F()
# floor = Anguish1F()
# floor = Anguish2F()
# floor = Anguish3F()
# floor = Fragile1F()
# floor = Fragile2F()
# floor = Fragile3F()
# floor = Unforgiven1F()
# floor = Unforgiven2F()
# floor = Unforgiven3F()
# floor = Solitary1F()
# floor = Solitary2F()
# floor = Solitary3F()
# floor = Utopia1F()
# floor = Utopia2F()
# floor = Utopia3F()
# floor = GreatNightmare1F()
# floor = GreatNightmare2F()
# floor = GreatNightmare3F()
# floor = GreatNightmare4F()
# floor = Chaos1F()
# floor = Chaos2F()
# floor = Chaos3F()
# floor = Chaos4F()

# compute_odds(floor, False, True)
heatmap_values = read_odds(
  floor, 'encounter-csvs/oblivion_1f_expected.csv', 'Weakling Kedama',
  probability=False
)
# heatmap_values = read_odds(
#   floor, 'encounter-csvs/oblivion_1f_probability.csv', 'Weakling Kedama'
# )

# Render the final product
image = draw(floor, True, heatmap=True)
image = draw_legend(floor, image, heatmap_values, probability=False)
# image.show()
image.save("out.png")
