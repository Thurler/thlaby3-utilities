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
