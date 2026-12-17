import math
from PIL import Image, ImageDraw, ImageFont
from mapdraw.cell import cell_size
from mapdraw.floor import img_size, grid_size
from mapdraw.heatmap import heatmap_color, heatmap_colors

border_width = 20  # How wide the grid border is
border_text_color = (0, 0, 0)  # black
text_font = ImageFont.truetype("arial.ttf", 16)
alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
labels = [i for i in alphabet] + ["A" + i for i in alphabet]
legend_text_color = (255, 255, 255)  # white
legend_size = 100  # How many pixels the legend will take up
legend_width = 25  # How wide each legend color will be
max_legend_height = 50  # How tall each legend color can be at max
legend_padding = 10  # How much padding between legend text and color


def draw_vertical_divisor(image, pixels, draw, xcount, text=True):
    # Horizontal groups use number, start at 1
    label = str(xcount + 1)
    # Compute x offset and draw the grid
    x = border_width + (xcount * 5 * (cell_size + grid_size))
    for g in range(grid_size):
        for h in range(border_width):
            pixels[x + g, h] = border_text_color
            pixels[x + g, image.size[1] - h - 1] = border_text_color
    # If drawing text, make sure it's centered
    if text:
        W, H = ((cell_size + grid_size) * 5, border_width)
        _, _, w, h = draw.textbbox((0, 0), label, font=text_font)
        # Top row
        draw.text(
          (x + ((W - w) / 2), (H - h) / 2),
          label,
          fill=border_text_color,
          font=text_font,
        )
        # Bottom row
        draw.text(
          (
            x + ((W - w) / 2),
            image.size[1] - border_width + ((H - h) / 2)
          ),
          label,
          fill=border_text_color,
          font=text_font,
        )


def draw_horizontal_divisor(image, pixels, draw, ycount, text=True):
    # Vertical groups use letters, start at A
    label = labels[ycount]
    # Compute y offset and draw the grid
    y = border_width + (ycount * 5 * (cell_size + grid_size))
    for g in range(grid_size):
        for h in range(border_width):
            pixels[h, y + g] = border_text_color
            pixels[image.size[0] - h - 1, y + g] = border_text_color
    # If drawing text, make sure it's centered
    if text:
        W, H = (border_width, (cell_size + grid_size) * 5)
        _, _, w, h = draw.textbbox((0, 0), label, font=text_font)
        # Left column
        draw.text(
          ((W - w) / 2, y + ((H - h) / 2)),
          label,
          fill=border_text_color,
          font=text_font,
        )
        # Right column
        draw.text(
          (
            image.size[0] - border_width + ((W - w) / 2),
            y + ((H - h) / 2)
          ),
          label,
          fill=border_text_color,
          font=text_font,
        )


def draw(floor, skip_icons=False, heatmap=False):
    # Make a 150x150 canvas so we can fill out the grid
    map_img = Image.new("RGBA", (img_size, img_size), "black")
    pixels = map_img.load()
    floor.draw(map_img, pixels, skip_icons, heatmap=heatmap)

    # Figure out the crop coordinates - we want a multiple of 5 on x/y axis,
    # and for the map to be centered in the final crop
    bounds = floor.boundaries
    width = bounds[1] - bounds[0] + 3  # +1 to get count, +1 padding on sides
    height = bounds[3] - bounds[2] + 3  # +1 to get count, +1 padding on sides
    # Group tiles in groups of 5
    groupsx = math.ceil(width / 5)
    groupsy = math.ceil(height / 5)
    # Compute differences in expected width/height with actual width/height
    diffx = (groupsx * 5) - width
    diffy = (groupsy * 5) - height
    # Find the crop positions based on the data above, centering the crop
    offsetx = diffx // 2
    offsety = diffy // 2
    left = bounds[0] - 1 - offsetx
    top = bounds[2] - 1 - offsety
    # Perform the crop based on the topleft corner and amount of x/y groups
    map_img = map_img.crop((
      left * (cell_size + grid_size),
      top * (cell_size + grid_size),
      (left + (5 * groupsx)) * (cell_size + grid_size) + grid_size,
      (top + (5 * groupsy)) * (cell_size + grid_size) + grid_size,
    ))
    # Make a new image with a white canvas to have the coordinate border
    final_img = Image.new(
      "RGBA",
      (
        map_img.size[0] + (border_width * 2),
        map_img.size[1] + (border_width * 2)
      ),
      "white",
    )
    pixels = final_img.load()
    draw = ImageDraw.Draw(final_img)
    # Draw the horizontal groups
    for i in range(groupsx):
        draw_vertical_divisor(final_img, pixels, draw, i)
    # Last stroke has no text associated with it
    draw_vertical_divisor(final_img, pixels, draw, groupsx, False)
    # Draw the vertical groups
    for i in range(groupsy):
        draw_horizontal_divisor(final_img, pixels, draw, i)
    # Last stroke has no text associated with it
    draw_horizontal_divisor(final_img, pixels, draw, groupsy, False)
    # Paste the original map in this new image
    final_img.paste(map_img, (border_width, border_width))
    return final_img


def draw_legend(floor, image, heatmap_values, probability=True):
    # Make a new image with a black canvas to have the heatmap scale
    heatmap_x = image.size[0] + (legend_padding // 2)
    final_height = image.size[1]
    final_img = Image.new(
      "RGBA",
      (image.size[0] + legend_size, final_height),
      "black",
    )
    pixels = final_img.load()
    draw = ImageDraw.Draw(final_img)
    # Sort the values and collapse neighbor percents to the same color
    heatmap_values.sort(reverse=True)
    legend_colors = {}
    ordered_colors = []
    if heatmap_values:
        value_range = heatmap_values[0] - heatmap_values[-1]
        for value in heatmap_values:
            # The last element will be the smallest after the reverse sort
            factor = (
              (value - heatmap_values[-1]) / value_range
              if value_range != 0
              else 0
            )
            color = heatmap_color(factor)
            if color not in ordered_colors:
                ordered_colors.append(color)
                legend_colors[color] = []
            legend_colors[color].append(value)
    # Figure out how big each legend step is going to be - cap at 50px
    extra_bar = 1 if probability else 0
    section_count = len(ordered_colors) + 1 + extra_bar
    step_size = int(
      min(max_legend_height, final_height / section_count)
    )
    # The remainder will be used as padding - odd pixel count adds to grey
    remainder = final_height - (step_size * section_count)
    vpadding = remainder // 2
    vextra = remainder % 2
    # Draw the hardcoded heatmap values for 100% (probability) and 0%
    for i in range(legend_width):
        if probability:
            for j in range(step_size):
                pixels[heatmap_x + i, vpadding + j] = heatmap_colors[100]
        for j in range(step_size + vextra):
            color = heatmap_colors[0]
            pixels[heatmap_x + i, final_height - 1 - vpadding - vextra - j] = color
    if probability:
        draw_legend_text(draw, heatmap_x, step_size, vpadding, 1)
    draw_legend_text(
      draw,
      heatmap_x,
      step_size + vextra,
      vpadding + ((len(ordered_colors) + extra_bar) * step_size),
      0,
      probability,
    )
    # Draw the remaining heatmap values, in order
    for c, color in enumerate(ordered_colors):
        offset_y = vpadding + ((c + extra_bar) * step_size)
        for i in range(legend_width):
            for j in range(step_size):
                pixels[heatmap_x + i, offset_y + j] = color
        # For the text, we always take the highest value in that color limit,
        # unless it's the final step, in which case we use the lowest one
        values = sorted(legend_colors[color], reverse=True)
        value = values[0] if c < (len(ordered_colors) - 1) else values[-1]
        draw_legend_text(
          draw, heatmap_x, step_size, offset_y, value, probability
        )
    # Paste the original map in this new image
    final_img.paste(image, (0, 0))
    return final_img


# Draws text next to the color, centered around the height of the color
def draw_legend_text(draw, heatmap_x, size, offset_y, value,
                     probability=True):
    if probability:
        rounded = round(value * 100, 2)
        rounded = 99.99 if value < 0.999999 and rounded >= 100 else rounded
        text = f"{rounded}%"
    else:
        text = str(round(value, 4))
    _, _, _, h_value = draw.textbbox((0, 0), text, font=text_font)
    h_text = (size - h_value) / 2
    draw.text(
      (heatmap_x + legend_width + legend_padding, offset_y + h_text),
      text,
      fill=legend_text_color,
      font=text_font,
    )
