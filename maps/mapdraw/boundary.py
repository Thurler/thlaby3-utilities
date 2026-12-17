# Helper class because python is stupid and can't do static members properly
class BoundaryCheck:
    # Oblivion 1F starting area
    def o1_start_area_check(x, y):
        if x > 83:
            return True
        if x > 71 and x < 84 and y > 47 and y < 76:
            return True
        return False

    # And its inverse
    def o1_start_area_check_inv(x, y):
        return not BoundaryCheck.o1_start_area_check(x, y)

    # Oblivion 1F starting area plus the extra fairy check
    def o1_fairy_check(x, y):
        return BoundaryCheck.o1_start_area_check(x, y) and x < 87 and y > 55

    # Oblivion 3F top area
    def o3_top_area_check(x, y):
        return x < 71 and y < 71

    # And its inverse
    def o3_top_area_check_inv(x, y):
        return not BoundaryCheck.o3_top_area_check(x, y)

    # Nightmare of a Ray of Hope Wrapped in Despair 1F special area
    def despair1f_area_check(x, y):
        return 69 < x < 81 and 39 < y < 67

    # And its inverse
    def despair1f_area_check_inv(x, y):
        return not BoundaryCheck.despair1f_area_check(x, y)

    # Anguish of the Lost 2F upper area
    def anguish2f_upper_check(x, y):
        return y > 69

    # And its inverse
    def anguish2f_upper_check_inv(x, y):
        return not BoundaryCheck.anguish2f_upper_check(x, y)

    # Anguish of the Lost 3F extra Mist Beast area
    def anguish3f_lower_check(x, y):
        return y < 78

    # Sorrow of the Fragile 2F/3F top-left area
    def fragile_top_left_check(x, y):
        return x < 72 and y < 72

    # And its inverse
    def fragile_top_left_check_inv(x, y):
        return not BoundaryCheck.fragile_top_left_check(x, y)

    # Battleground of the Unforgiven 2F hot area
    def unforgiven2f_lava_check(x, y):
        return (
          (x > 59 and y > 74) or
          (x > 74 and y > 59) or
          (x > 89 and y > 44)
        )

    # And its inverse
    def unforgiven2f_lava_check_inv(x, y):
        return not BoundaryCheck.unforgiven2f_lava_check(x, y)

    # Prison of the Solitary 2F top-right area
    def solitary2f_corner_check(x, y):
        return x > 69 and y > 69

    # And its inverse
    def solitary2f_corner_check_inv(x, y):
        return not BoundaryCheck.solitary2f_corner_check(x, y)

    # Whether Yukari's 1F gaps have been defeated
    yukari_gaps_defeated = True

    def yukari_gaps_check(x, y):
        return BoundaryCheck.yukari_gaps_defeated

    # Heart of Chaos 1F central area
    def chaos1f_center_check(x, y):
        return 63 < x < 77 and 60 < y < 74

    # And its inverse
    def chaos1f_center_check_inv(x, y):
        return not BoundaryCheck.chaos1f_center_check(x, y)

    # Heart of Chaos 2F central area
    def chaos2f_center_check(x, y):
        return 68 < x < 82 and 68 < y < 82

    # Heart of Chaos 3F central area
    def chaos3f_center_check(x, y):
        return 66 < x < 80 and 66 < y < 80
