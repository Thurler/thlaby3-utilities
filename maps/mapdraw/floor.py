from mapdraw.cell import cell_size, Cell

grid_size = 1  # How wide the grid is between cells
grid_dim = 150  # How many columns and rows to draw
grid_color = (52, 52, 52)  # 80% dark grey
img_size = grid_dim * cell_size + (grid_dim + 1)
draw_paths = False  # Enable this later?


# A floor that will be drawn in the map
class Floor:
    def __init__(
      self, stratum, floor, enemies, tile_proximities, special_tiles,
      special_colors={}, draw_walls=False
    ):
        self.stratum = stratum
        self.floor = floor
        self.fileprefix = './data/'
        self.fileprefix += (
          str(stratum) if stratum > 9 else ('0' + str(stratum))
        )
        self.fileprefix += '0' + str(floor) + '_'
        self.enemies = enemies
        self.tile_proximities = tile_proximities
        self.special_tiles = special_tiles
        self.special_colors = special_colors
        self.draw_walls = draw_walls
        self.init_grid()

    def init_grid(self):
        self.grid = []
        # Keep track of min/max for x/y coords so we can crop the map later
        minx = 149
        maxx = 0
        miny = 149
        maxy = 0
        with open(self.fileprefix + "OD.txt", "rb") as walkable_data:
            with open(self.fileprefix + "H.txt", 'r') as hidden_data:
                with open(self.fileprefix + "G.txt", 'r') as graphic_data:
                    with open(self.fileprefix + "M.txt", 'r') as decorate_data:
                        for row in range(grid_dim):
                            self.grid.append([])
                            y = (cell_size + grid_size) * row
                            hidden_line = (
                              hidden_data.readline().split(',')[:-1]
                            )
                            graphic_line = (
                              graphic_data.readline().split(',')[:-1]
                            )
                            decorator_line = (
                              decorate_data.readline().split(',')[:-1]
                            )
                            for col in range(grid_dim):
                                self.grid[row].append(None)
                                x = (cell_size + grid_size) * col
                                # Check if cell is walkable
                                # (1 = visible, 2 = walkable)
                                data = walkable_data.read(1)[0]
                                walkable = data == 2
                                visible = data >= 1
                                # Check if cell is a hidden path (0 = !hidden)
                                hidden = hidden_line[col] != '0'
                                # Check if cell has a tile associated
                                # (0 = !visible)
                                graphic = graphic_line[col]
                                # Check if cell has a decorator associated
                                # (0 = !visible)
                                decorator = decorator_line[col]
                                if (
                                  walkable or
                                  hidden or
                                  graphic != '0' or
                                  decorator != '0' or
                                  (self.draw_walls and visible)
                                ):
                                    # Make the cell and add it to the grid
                                    self.grid[row][col] = self.make_cell(
                                      row, col, x, y,
                                      walkable, hidden, graphic, decorator
                                    )
                                    # Update the boundaries for later cropping
                                    if (
                                        walkable or
                                        hidden or
                                        (self.draw_walls and visible)
                                    ):
                                        if col < minx:
                                            minx = col
                                        if col > maxx:
                                            maxx = col
                                        if row < miny:
                                            miny = row
                                        if row > maxy:
                                            maxy = row
        self.boundaries = (minx, maxx, miny, maxy)

    def make_cell(self, row, col, x, y, walkable, hidden, graphic, decorator):
        color_override = (
          self.special_colors[graphic]
          if graphic in self.special_colors
          else None
        )
        if color_override is None and not walkable:
            color_override = (0, 0, 0)
        # Check if this is a special cell by comparing row/col with x/y
        special = next(
          (
            tile
            for tile in self.special_tiles
            if tile.x == col and tile.y == row
          ),
          None
        )
        # If it is special, set the proper x/y coords and return it
        if special is not None:
            special.x = x + grid_size
            special.y = y + grid_size
            special.hidden = hidden
            special.walkable = walkable or hidden
            special.tile = int(graphic)
            special.decorator = int(decorator)
            return special
        # Otherwise just make a simple cell
        return Cell(
            x + grid_size, y + grid_size,
            walkable or hidden, hidden, graphic, decorator,
            color_override
        )

    def draw(self, image, pixels, skip_icons=False, prioritize_hidden=False,
             heatmap=False):
        # Draw the base grid and cells
        for row in range(grid_dim):
            y = (cell_size + grid_size) * row
            # Draw the top part of the grid
            self.draw_grid_row(y, pixels)
            # Draw the cells in this row
            for col in range(grid_dim):
                x = (cell_size + grid_size) * col
                # Left grid - offset Y by grid_size since we already drew top
                self.draw_grid_col(x, y + grid_size, pixels)
                # Draw the cell, if available
                if self.grid[row][col] is not None:
                    self.grid[row][col].draw(
                      pixels, prioritize_hidden, heatmap
                    )
            # Draw the remaining right grid
            x = (cell_size + grid_size) * 150
            self.draw_grid_col(x, y + grid_size, pixels)
        # Draw the remaining bottom grid
        y = (cell_size + grid_size) * 150
        self.draw_grid_row(y, pixels)
        # Draw the icons
        if not skip_icons:
            for row in range(grid_dim):
                for col in range(grid_dim):
                    if self.grid[row][col] is not None:
                        self.grid[row][col].draw_icon(image)
        # Draw the paths
        if draw_paths:
            draw = ImageDraw.Draw(image)
            for row in range(grid_dim):
                for col in range(grid_dim):
                    if self.grid[row][col] is not None:
                        self.grid[row][col].draw_path(self.grid, draw)

    def draw_grid_row(self, y, pixels):
        for x in range(img_size):
            for g in range(grid_size):
                pixels[x, y + g] = grid_color

    def draw_grid_col(self, x, y, pixels):
        for c in range(cell_size):
            for g in range(grid_size):
                pixels[x + g, y + c] = grid_color
