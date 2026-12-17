from PIL import Image

cell_size = 15  # How large each grid cell is
icon_size = 3 * cell_size  # How large each icon is

path_color = (0, 69, 255)  # blue


# A cell that is filled in in the grid, at position (X, Y)
class Cell:
    def __init__(
        self, x, y, walkable, hidden, tile, decorator, color_override=None
    ):
        self.color = color_override
        self.walkable = walkable
        self.hidden = hidden
        self.tile = int(tile)
        self.decorator = int(decorator)
        self.x = x
        self.y = y

    def make_color(self, prioritize_hidden, heatmap=False):
        if heatmap:
            # Non-walkable tiles must always be black on heatmaps
            if not self.walkable:
                return (0, 0, 0)
            # Walkable tiles use their heatmap color, including hidden paths
            if self.color is not None:
                return self.color
            return (255, 255, 255)
        # Use a pink shade when path is hidden, regardless of override if flag
        if self.hidden and prioritize_hidden:
            return (255, 169, 255)
        # Override color if specified
        if self.color is not None:
            return self.color
        # Use a pink shade when path is hidden
        if self.hidden:
            return (255, 169, 255)
        # Default to white
        return (255, 255, 255)

    def draw(self, pixels, prioritize_hidden=False, heatmap=False):
        for i in range(cell_size):
            for j in range(cell_size):
                pixels[self.x + i, self.y + j] = self.make_color(
                    prioritize_hidden, heatmap
                )

    def draw_icon(self, image):
        pass

    def draw_path(self, grid, imagedraw):
        pass


# A cell that houses an icon
class IconCell(Cell):
    def __init__(self, x, y, icon, size):
        super().__init__(x, y, True, False, '0', '0')
        self.icon = icon
        self.icon.thumbnail(size)
        self.shift_x = (self.icon.size[0] - (cell_size, cell_size)[0]) // 2
        self.shift_y = (self.icon.size[1] - (cell_size, cell_size)[1]) // 2

    def draw_icon(self, image):
        image.paste(
          self.icon,
          (self.x - self.shift_x, self.y - self.shift_y),
          self.icon,
        )


class PathCell(IconCell):
    def __init__(self, x, y, icon, size, dstx, dsty):
        super().__init__(x, y, icon, size)
        self.dstx = dstx
        self.dsty = dsty

    def draw_path(self, grid, imagedraw):
        target = grid[self.dsty][self.dstx]
        offset = math.ceil(cell_size / 2)
        src = (self.x + offset, self.y + offset)
        dst = (target.x + offset, target.y + offset)
        imagedraw.line(
          (src[0], src[1], dst[0], dst[1]),
          fill=path_color,
        )


# A cell that houses a boss fight event
class BossCell(IconCell):
    icon = Image.open("./assets/boss.png")

    def __init__(self, x, y, text):
        super().__init__(x, y, self.icon, (icon_size, icon_size))
        self.text = text


# A cell that houses a miniboss fight event
class MiniBossCell(IconCell):
    icon = Image.open("./assets/miniboss.png")

    def __init__(self, x, y, text):
        super().__init__(x, y, self.icon, (icon_size, icon_size))
        self.text = text


# A cell that houses a dungeon event
class EventCell(IconCell):
    icon = Image.open("./assets/event.png")

    def __init__(self, x, y, text):
        super().__init__(x, y, self.icon, (icon_size, icon_size))
        self.text = text


# A cell that houses a regular treasure chest
class TreasureCell(IconCell):
    icon = Image.open("./assets/treasure.png")

    def __init__(self, x, y, text):
        super().__init__(x, y, self.icon, (icon_size, icon_size))
        self.text = text


# A cell that houses a locked treasure chest
class LockedTreasureCell(IconCell):
    icon = Image.open("./assets/lockedtreasure.png")

    def __init__(self, x, y, text):
        super().__init__(x, y, self.icon, (icon_size, icon_size))
        self.text = text


# A cell that houses a locked dream amber treasure chest
class DreamTreasureCell(IconCell):
    icon = Image.open("./assets/dreamtreasure.png")

    def __init__(self, x, y, text):
        super().__init__(x, y, self.icon, (icon_size, icon_size))
        self.text = text


# A cell that houses stairs that go up
class StairsUpCell(IconCell):
    icon = Image.open("./assets/stairsup.png")

    def __init__(self, x, y):
        super().__init__(x, y, self.icon, (icon_size, icon_size))


# A cell that houses stairs that go down
class StairsDownCell(IconCell):
    icon = Image.open("./assets/stairsdown.png")

    def __init__(self, x, y):
        super().__init__(x, y, self.icon, (icon_size, icon_size))


# A cell that houses a relay circle
class RelayCircleCell(IconCell):
    icon = Image.open("./assets/relay.png")

    def __init__(self, x, y):
        super().__init__(x, y, self.icon, (icon_size, icon_size))


# A cell that houses a rock gate
class RockCell(IconCell):
    icon = Image.open("./assets/rock.png")

    def __init__(self, x, y):
        super().__init__(x, y, self.icon, (icon_size * 1.6, icon_size * 1.6))


# A cell that houses a pushable swamp rock
class SwampRockCell(IconCell):
    icon = Image.open("./assets/swamprock.png")

    def __init__(self, x, y):
        super().__init__(x, y, self.icon, (icon_size * 0.7, icon_size * 0.7))


# A cell that houses a 1F regular ice tile
class IceBlockCell(IconCell):
    icon = Image.open("./assets/ice.png")

    def __init__(self, x, y):
        super().__init__(x, y, self.icon, (cell_size * 1.4, cell_size * 1.4))


# A cell that houses a 1F big ice tile
class BigIceBlockCell(IconCell):
    icon = Image.open("./assets/ice.png")

    def __init__(self, x, y):
        super().__init__(x, y, self.icon, (cell_size * 2, cell_size * 2))


# A cell that houses a movable tile
class MovableTileCell(IconCell):
    icon = Image.open("./assets/movabletile.png")

    def __init__(self, x, y):
        super().__init__(x, y, self.icon, (cell_size * 1.6, cell_size * 1.6))


# A cell that houses a movable tile that only moves horizontally
class HorizontalMovableTileCell(IconCell):
    icon = Image.open("./assets/horizontalmovabletile.png")

    def __init__(self, x, y):
        super().__init__(x, y, self.icon, (cell_size * 1.6, cell_size * 1.6))


# A cell that houses a movable tile
class VerticalMovableTileCell(IconCell):
    icon = Image.open("./assets/verticalmovabletile.png")

    def __init__(self, x, y):
        super().__init__(x, y, self.icon, (cell_size * 1.6, cell_size * 1.6))


# A cell that houses a puzzle reset tile
class PuzzleResetCell(IconCell):
    icon = Image.open("./assets/puzzlereset.png")

    def __init__(self, x, y):
        super().__init__(x, y, self.icon, (cell_size * 2.5, cell_size * 2.5))


# A cell that houses a green orb
class GreenOrbCell(IconCell):
    icon = Image.open("./assets/greenorb.png")

    def __init__(self, x, y):
        super().__init__(x, y, self.icon, (cell_size * 2.5, cell_size * 2.5))


# A cell that houses a blue orb
class BlueOrbCell(IconCell):
    icon = Image.open("./assets/blueorb.png")

    def __init__(self, x, y):
        super().__init__(x, y, self.icon, (cell_size * 2.5, cell_size * 2.5))


# A cell that houses a red orb
class RedOrbCell(IconCell):
    icon = Image.open("./assets/redorb.png")

    def __init__(self, x, y):
        super().__init__(x, y, self.icon, (cell_size * 2.5, cell_size * 2.5))


# A cell that houses an orange orb
class OrangeOrbCell(IconCell):
    icon = Image.open("./assets/orangeorb.png")

    def __init__(self, x, y):
        super().__init__(x, y, self.icon, (cell_size * 2.5, cell_size * 2.5))


# A cell that houses a yellow orb
class YellowOrbCell(IconCell):
    icon = Image.open("./assets/yelloworb.png")

    def __init__(self, x, y):
        super().__init__(x, y, self.icon, (cell_size * 2.5, cell_size * 2.5))


# A cell that houses a one-way arrow cell
class ArrowCell(IconCell):
    icon_up = Image.open("./assets/arrowup.png")
    icon_down = Image.open("./assets/arrowdown.png")
    icon_left = Image.open("./assets/arrowleft.png")
    icon_right = Image.open("./assets/arrowright.png")

    def __init__(self, x, y, direction):
        icon = None
        if direction.lower() == 'up':
            icon = self.icon_up
        elif direction.lower() == 'down':
            icon = self.icon_down
        elif direction.lower() == 'left':
            icon = self.icon_left
        elif direction.lower() == 'right':
            icon = self.icon_right
        super().__init__(x, y, icon, (cell_size * 2, cell_size * 2))


# A cell that houses a one-way multi arrow cell
class MultiArrowCell(IconCell):
    icon_up = Image.open("./assets/multiarrowup.png")
    icon_down = Image.open("./assets/multiarrowdown.png")
    icon_left = Image.open("./assets/multiarrowleft.png")
    icon_right = Image.open("./assets/multiarrowright.png")

    def __init__(self, x, y, direction):
        icon = None
        if direction.lower() == 'up':
            icon = self.icon_up
        elif direction.lower() == 'down':
            icon = self.icon_down
        elif direction.lower() == 'left':
            icon = self.icon_left
        elif direction.lower() == 'right':
            icon = self.icon_right
        super().__init__(x, y, icon, (cell_size * 2, cell_size * 2))


# A cell that houses a warp tile
class WarpCell(PathCell):
    icon = Image.open("./assets/warp.png")

    def __init__(self, x, y, dstx, dsty):
        super().__init__(
          x, y, self.icon, (cell_size * 2, cell_size * 2), dstx, dsty,
        )


# A cell that houses an invisible warp tile
class InvisibleWarpCell(PathCell):
    icon = Image.open("./assets/invisiblewarp.png")

    def __init__(self, x, y, dstx, dsty):
        super().__init__(
          x, y, self.icon, (cell_size * 2, cell_size * 2), dstx, dsty,
        )
