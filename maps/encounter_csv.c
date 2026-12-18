/*
 * encounter_csv.c
 *
 * Standalone C port of the CSV export performed by
 * map_render_encounter.py -> mapdraw.heatmap.compute_odds(floor, False, True).
 *
 * It reproduces the enemy encounter simulation for a dungeon floor and writes:
 *   - encounter_expected_f.csv    (expected number of each enemy per tile)
 *   - encounter_probability_f.csv (probability of at least one of each enemy)
 *
 * The Python implementation brute-forces every possible battle outcome.  This
 * port computes the same quantities using a small dynamic program over the
 * remaining enemy slots, avoiding the exponential number of ordered battle
 * outcomes.  For cells whose result is close to a decimal rounding midpoint,
 * it falls back to Python's exact outcome enumeration order (cached by cell
 * inputs) so the rounded CSV output matches Python's floating-point behavior.
 *
 * Only the encounter CSV logic is ported here; image rendering, PNG loading,
 * and the optional text report are intentionally omitted.
 *
 * Build:
 *   cc -O3 -std=c11 -o encounter_csv encounter_csv.c
 *
 * Usage (run from the maps/ directory):
 *   ./encounter_csv                       # defaults to floor anguish_3f
 *   ./encounter_csv --floor oblivion_1f   # any floor listed by --list
 *   ./encounter_csv --list
 *   ./encounter_csv --data-dir data --out-dir .
 *
 * The floor map grids are read from the same data/XXXn_{OD,H,G,M}.txt files
 * used by mapdraw/floor.py.  Floor metadata (enemy weights, proximity tiles,
 * boundary conditions) is embedded below and was generated from
 * mapdraw/data.py.  Special icon tiles are rendering overlays only and do not
 * override encounter walkability/tile/decorator data.
 */

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GRID_DIM 150
#define MAX_ENEMIES 64
#define MAX_SLOTS 5
#define MAX_VICINITY 25

/*
 * Boundary conditions used by EnemyWeight entries.  These mirror the static
 * methods in mapdraw/boundary.py.  Coordinates are (x = column, y = row).
 */
typedef enum {
    COND_ALWAYS = 0,
    COND_ANGUISH2F_UPPER_CHECK,
    COND_ANGUISH2F_UPPER_CHECK_INV,
    COND_ANGUISH3F_LOWER_CHECK,
    COND_CHAOS1F_CENTER_CHECK,
    COND_CHAOS1F_CENTER_CHECK_INV,
    COND_CHAOS2F_CENTER_CHECK,
    COND_CHAOS3F_CENTER_CHECK,
    COND_DESPAIR1F_AREA_CHECK,
    COND_DESPAIR1F_AREA_CHECK_INV,
    COND_FRAGILE_TOP_LEFT_CHECK,
    COND_FRAGILE_TOP_LEFT_CHECK_INV,
    COND_O1_FAIRY_CHECK,
    COND_O1_START_AREA_CHECK,
    COND_O1_START_AREA_CHECK_INV,
    COND_O3_TOP_AREA_CHECK,
    COND_O3_TOP_AREA_CHECK_INV,
    COND_SOLITARY2F_CORNER_CHECK,
    COND_SOLITARY2F_CORNER_CHECK_INV,
    COND_UNFORGIVEN2F_LAVA_CHECK,
    COND_UNFORGIVEN2F_LAVA_CHECK_INV,
    COND_YUKARI_GAPS_CHECK,
    COND_COUNT
} CondId;

typedef struct {
    int value;
    uint8_t cond;
} EnemyWeightDef;

typedef struct {
    const char *name;
    uint16_t weight_offset;
    uint16_t weight_count;
} EnemyDef;

typedef struct {
    uint8_t graphic_id;
    uint8_t max_dist;
    uint16_t weight;
    int16_t enemy_idx; /* Index into floor enemies, or -1 if not an enemy. */
} ProximityDef;

typedef struct {
    const char *id;
    uint8_t stratum;
    uint8_t floor;
    uint8_t draw_walls;
    uint16_t enemy_offset;
    uint16_t enemy_count;
    uint16_t proximity_offset;
    uint16_t proximity_count;
} FloorDef;

typedef struct {
    uint8_t exists;
    uint8_t walkable;
    int tile;
    int decorator;
} Cell;

typedef struct {
    int enemy_idx;
    double probability;
} Check;

/* Generated from mapdraw/data.py - floor metadata. */

static const EnemyWeightDef enemy_weights[] = {
    {100, COND_O1_START_AREA_CHECK},
    {75, COND_O1_START_AREA_CHECK},
    {80, COND_O1_START_AREA_CHECK_INV},
    {50, COND_O1_START_AREA_CHECK},
    {100, COND_O1_START_AREA_CHECK_INV},
    {66, COND_O1_FAIRY_CHECK},
    {100, COND_O1_START_AREA_CHECK_INV},
    {80, COND_O1_START_AREA_CHECK_INV},
    {50, COND_O1_START_AREA_CHECK_INV},
    {5, COND_O1_START_AREA_CHECK_INV},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {80, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {40, COND_ALWAYS},
    {0, COND_ALWAYS},
    {3, COND_ALWAYS},
    {3, COND_ALWAYS},
    {3, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {40, COND_O3_TOP_AREA_CHECK},
    {0, COND_O3_TOP_AREA_CHECK_INV},
    {60, COND_O3_TOP_AREA_CHECK},
    {0, COND_O3_TOP_AREA_CHECK_INV},
    {80, COND_O3_TOP_AREA_CHECK},
    {40, COND_O3_TOP_AREA_CHECK_INV},
    {100, COND_O3_TOP_AREA_CHECK},
    {60, COND_O3_TOP_AREA_CHECK_INV},
    {100, COND_O3_TOP_AREA_CHECK},
    {80, COND_O3_TOP_AREA_CHECK_INV},
    {100, COND_ALWAYS},
    {0, COND_O3_TOP_AREA_CHECK},
    {120, COND_O3_TOP_AREA_CHECK_INV},
    {0, COND_O3_TOP_AREA_CHECK},
    {80, COND_O3_TOP_AREA_CHECK_INV},
    {3, COND_O3_TOP_AREA_CHECK},
    {4, COND_O3_TOP_AREA_CHECK_INV},
    {3, COND_O3_TOP_AREA_CHECK},
    {4, COND_O3_TOP_AREA_CHECK_INV},
    {3, COND_O3_TOP_AREA_CHECK},
    {4, COND_O3_TOP_AREA_CHECK_INV},
    {3, COND_O3_TOP_AREA_CHECK},
    {4, COND_O3_TOP_AREA_CHECK_INV},
    {40, COND_ALWAYS},
    {70, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {75, COND_ALWAYS},
    {50, COND_ALWAYS},
    {1, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {20, COND_ALWAYS},
    {40, COND_ALWAYS},
    {60, COND_ALWAYS},
    {80, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {50, COND_ALWAYS},
    {25, COND_ALWAYS},
    {3, COND_ALWAYS},
    {100, COND_DESPAIR1F_AREA_CHECK},
    {50, COND_DESPAIR1F_AREA_CHECK_INV},
    {100, COND_DESPAIR1F_AREA_CHECK},
    {50, COND_DESPAIR1F_AREA_CHECK_INV},
    {0, COND_DESPAIR1F_AREA_CHECK},
    {50, COND_DESPAIR1F_AREA_CHECK_INV},
    {0, COND_DESPAIR1F_AREA_CHECK},
    {100, COND_DESPAIR1F_AREA_CHECK_INV},
    {0, COND_DESPAIR1F_AREA_CHECK},
    {5, COND_DESPAIR1F_AREA_CHECK_INV},
    {50, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {33, COND_ALWAYS},
    {100, COND_ALWAYS},
    {3, COND_ALWAYS},
    {60, COND_ALWAYS},
    {33, COND_ALWAYS},
    {4, COND_ALWAYS},
    {1, COND_ALWAYS},
    {0, COND_ALWAYS},
    {25, COND_ANGUISH2F_UPPER_CHECK},
    {0, COND_ANGUISH2F_UPPER_CHECK_INV},
    {50, COND_ANGUISH2F_UPPER_CHECK},
    {0, COND_ANGUISH2F_UPPER_CHECK_INV},
    {50, COND_ALWAYS},
    {50, COND_ALWAYS},
    {100, COND_ANGUISH2F_UPPER_CHECK},
    {66, COND_ANGUISH2F_UPPER_CHECK_INV},
    {10, COND_ALWAYS},
    {100, COND_ANGUISH2F_UPPER_CHECK},
    {66, COND_ANGUISH2F_UPPER_CHECK_INV},
    {66, COND_ALWAYS},
    {50, COND_ANGUISH2F_UPPER_CHECK},
    {100, COND_ANGUISH2F_UPPER_CHECK_INV},
    {33, COND_ANGUISH2F_UPPER_CHECK},
    {100, COND_ANGUISH2F_UPPER_CHECK_INV},
    {2, COND_ANGUISH2F_UPPER_CHECK},
    {1, COND_ANGUISH2F_UPPER_CHECK_INV},
    {2, COND_ANGUISH2F_UPPER_CHECK},
    {1, COND_ANGUISH2F_UPPER_CHECK_INV},
    {0, COND_ANGUISH2F_UPPER_CHECK},
    {100, COND_ANGUISH2F_UPPER_CHECK_INV},
    {0, COND_ANGUISH2F_UPPER_CHECK},
    {100, COND_ANGUISH2F_UPPER_CHECK_INV},
    {0, COND_ANGUISH2F_UPPER_CHECK},
    {3, COND_ANGUISH2F_UPPER_CHECK_INV},
    {10, COND_ALWAYS},
    {25, COND_ALWAYS},
    {25, COND_ALWAYS},
    {25, COND_ALWAYS},
    {25, COND_ALWAYS},
    {25, COND_ALWAYS},
    {25, COND_ALWAYS},
    {25, COND_ALWAYS},
    {50, COND_ALWAYS},
    {50, COND_ALWAYS},
    {50, COND_ALWAYS},
    {50, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ANGUISH3F_LOWER_CHECK},
    {1, COND_ALWAYS},
    {2, COND_ALWAYS},
    {3, COND_ALWAYS},
    {4, COND_ALWAYS},
    {60, COND_ALWAYS},
    {80, COND_ALWAYS},
    {100, COND_ALWAYS},
    {80, COND_ALWAYS},
    {60, COND_ALWAYS},
    {40, COND_ALWAYS},
    {4, COND_ALWAYS},
    {1, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {66, COND_ALWAYS},
    {50, COND_FRAGILE_TOP_LEFT_CHECK},
    {0, COND_FRAGILE_TOP_LEFT_CHECK_INV},
    {50, COND_FRAGILE_TOP_LEFT_CHECK},
    {33, COND_FRAGILE_TOP_LEFT_CHECK_INV},
    {100, COND_FRAGILE_TOP_LEFT_CHECK},
    {66, COND_FRAGILE_TOP_LEFT_CHECK_INV},
    {60, COND_FRAGILE_TOP_LEFT_CHECK},
    {100, COND_FRAGILE_TOP_LEFT_CHECK_INV},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {1, COND_ALWAYS},
    {4, COND_ALWAYS},
    {0, COND_FRAGILE_TOP_LEFT_CHECK},
    {33, COND_FRAGILE_TOP_LEFT_CHECK_INV},
    {0, COND_FRAGILE_TOP_LEFT_CHECK},
    {100, COND_FRAGILE_TOP_LEFT_CHECK_INV},
    {0, COND_FRAGILE_TOP_LEFT_CHECK},
    {100, COND_FRAGILE_TOP_LEFT_CHECK_INV},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {25, COND_ALWAYS},
    {66, COND_ALWAYS},
    {25, COND_ALWAYS},
    {25, COND_ALWAYS},
    {25, COND_ALWAYS},
    {66, COND_ALWAYS},
    {50, COND_ALWAYS},
    {50, COND_ALWAYS},
    {50, COND_ALWAYS},
    {50, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {133, COND_FRAGILE_TOP_LEFT_CHECK},
    {33, COND_FRAGILE_TOP_LEFT_CHECK_INV},
    {6, COND_FRAGILE_TOP_LEFT_CHECK},
    {2, COND_FRAGILE_TOP_LEFT_CHECK_INV},
    {1, COND_ALWAYS},
    {2, COND_ALWAYS},
    {100, COND_ALWAYS},
    {90, COND_ALWAYS},
    {80, COND_ALWAYS},
    {70, COND_ALWAYS},
    {60, COND_ALWAYS},
    {5, COND_ALWAYS},
    {5, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {60, COND_UNFORGIVEN2F_LAVA_CHECK},
    {20, COND_UNFORGIVEN2F_LAVA_CHECK_INV},
    {70, COND_UNFORGIVEN2F_LAVA_CHECK},
    {30, COND_UNFORGIVEN2F_LAVA_CHECK_INV},
    {80, COND_UNFORGIVEN2F_LAVA_CHECK},
    {40, COND_UNFORGIVEN2F_LAVA_CHECK_INV},
    {90, COND_UNFORGIVEN2F_LAVA_CHECK},
    {50, COND_UNFORGIVEN2F_LAVA_CHECK_INV},
    {100, COND_UNFORGIVEN2F_LAVA_CHECK},
    {60, COND_UNFORGIVEN2F_LAVA_CHECK_INV},
    {5, COND_ALWAYS},
    {110, COND_UNFORGIVEN2F_LAVA_CHECK},
    {70, COND_UNFORGIVEN2F_LAVA_CHECK_INV},
    {120, COND_UNFORGIVEN2F_LAVA_CHECK},
    {80, COND_UNFORGIVEN2F_LAVA_CHECK_INV},
    {2, COND_ALWAYS},
    {5, COND_UNFORGIVEN2F_LAVA_CHECK},
    {4, COND_UNFORGIVEN2F_LAVA_CHECK_INV},
    {0, COND_UNFORGIVEN2F_LAVA_CHECK},
    {90, COND_UNFORGIVEN2F_LAVA_CHECK_INV},
    {0, COND_UNFORGIVEN2F_LAVA_CHECK},
    {100, COND_UNFORGIVEN2F_LAVA_CHECK_INV},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {66, COND_ALWAYS},
    {20, COND_ALWAYS},
    {30, COND_ALWAYS},
    {40, COND_ALWAYS},
    {50, COND_ALWAYS},
    {5, COND_ALWAYS},
    {60, COND_ALWAYS},
    {70, COND_ALWAYS},
    {80, COND_ALWAYS},
    {90, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {50, COND_ALWAYS},
    {2, COND_ALWAYS},
    {3, COND_ALWAYS},
    {5, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {90, COND_ALWAYS},
    {80, COND_ALWAYS},
    {70, COND_ALWAYS},
    {50, COND_ALWAYS},
    {4, COND_ALWAYS},
    {1, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {50, COND_SOLITARY2F_CORNER_CHECK},
    {10, COND_SOLITARY2F_CORNER_CHECK_INV},
    {50, COND_SOLITARY2F_CORNER_CHECK},
    {20, COND_SOLITARY2F_CORNER_CHECK_INV},
    {50, COND_SOLITARY2F_CORNER_CHECK},
    {30, COND_SOLITARY2F_CORNER_CHECK_INV},
    {66, COND_SOLITARY2F_CORNER_CHECK},
    {40, COND_SOLITARY2F_CORNER_CHECK_INV},
    {75, COND_SOLITARY2F_CORNER_CHECK},
    {50, COND_SOLITARY2F_CORNER_CHECK_INV},
    {50, COND_SOLITARY2F_CORNER_CHECK},
    {60, COND_SOLITARY2F_CORNER_CHECK_INV},
    {100, COND_SOLITARY2F_CORNER_CHECK},
    {70, COND_SOLITARY2F_CORNER_CHECK_INV},
    {100, COND_SOLITARY2F_CORNER_CHECK},
    {80, COND_SOLITARY2F_CORNER_CHECK_INV},
    {75, COND_SOLITARY2F_CORNER_CHECK},
    {90, COND_SOLITARY2F_CORNER_CHECK_INV},
    {1, COND_SOLITARY2F_CORNER_CHECK},
    {2, COND_SOLITARY2F_CORNER_CHECK_INV},
    {4, COND_SOLITARY2F_CORNER_CHECK},
    {5, COND_SOLITARY2F_CORNER_CHECK_INV},
    {0, COND_SOLITARY2F_CORNER_CHECK},
    {100, COND_SOLITARY2F_CORNER_CHECK_INV},
    {0, COND_SOLITARY2F_CORNER_CHECK},
    {100, COND_SOLITARY2F_CORNER_CHECK_INV},
    {0, COND_SOLITARY2F_CORNER_CHECK},
    {1, COND_SOLITARY2F_CORNER_CHECK_INV},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {33, COND_ALWAYS},
    {33, COND_ALWAYS},
    {33, COND_ALWAYS},
    {33, COND_ALWAYS},
    {33, COND_ALWAYS},
    {40, COND_ALWAYS},
    {66, COND_ALWAYS},
    {50, COND_ALWAYS},
    {70, COND_ALWAYS},
    {80, COND_ALWAYS},
    {90, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {50, COND_ALWAYS},
    {25, COND_ALWAYS},
    {2, COND_ALWAYS},
    {3, COND_ALWAYS},
    {6, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_YUKARI_GAPS_CHECK},
    {6, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {50, COND_ALWAYS},
    {50, COND_ALWAYS},
    {66, COND_ALWAYS},
    {66, COND_ALWAYS},
    {75, COND_ALWAYS},
    {100, COND_YUKARI_GAPS_CHECK},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {66, COND_ALWAYS},
    {2, COND_ALWAYS},
    {6, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {25, COND_ALWAYS},
    {25, COND_ALWAYS},
    {50, COND_ALWAYS},
    {50, COND_ALWAYS},
    {50, COND_ALWAYS},
    {60, COND_YUKARI_GAPS_CHECK},
    {70, COND_ALWAYS},
    {80, COND_ALWAYS},
    {100, COND_ALWAYS},
    {75, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {66, COND_ALWAYS},
    {33, COND_ALWAYS},
    {2, COND_ALWAYS},
    {3, COND_ALWAYS},
    {6, COND_ALWAYS},
    {1, COND_ALWAYS},
    {66, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {33, COND_ALWAYS},
    {33, COND_ALWAYS},
    {20, COND_ALWAYS},
    {10, COND_ALWAYS},
    {5, COND_ALWAYS},
    {50, COND_ALWAYS},
    {50, COND_ALWAYS},
    {25, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {33, COND_ALWAYS},
    {33, COND_ALWAYS},
    {12, COND_ALWAYS},
    {2, COND_ALWAYS},
    {4, COND_ALWAYS},
    {0, COND_ALWAYS},
    {33, COND_ALWAYS},
    {20, COND_ALWAYS},
    {75, COND_ALWAYS},
    {66, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {33, COND_ALWAYS},
    {16, COND_ALWAYS},
    {2, COND_ALWAYS},
    {2, COND_ALWAYS},
    {2, COND_ALWAYS},
    {33, COND_ALWAYS},
    {33, COND_ALWAYS},
    {33, COND_ALWAYS},
    {50, COND_ALWAYS},
    {100, COND_ALWAYS},
    {50, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {66, COND_ALWAYS},
    {33, COND_ALWAYS},
    {2, COND_ALWAYS},
    {2, COND_ALWAYS},
    {5, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_CHAOS1F_CENTER_CHECK},
    {66, COND_CHAOS1F_CENTER_CHECK_INV},
    {100, COND_CHAOS1F_CENTER_CHECK},
    {66, COND_CHAOS1F_CENTER_CHECK_INV},
    {100, COND_CHAOS1F_CENTER_CHECK},
    {50, COND_CHAOS1F_CENTER_CHECK_INV},
    {100, COND_CHAOS1F_CENTER_CHECK},
    {0, COND_CHAOS1F_CENTER_CHECK_INV},
    {100, COND_CHAOS1F_CENTER_CHECK},
    {0, COND_CHAOS1F_CENTER_CHECK_INV},
    {100, COND_CHAOS1F_CENTER_CHECK},
    {0, COND_CHAOS1F_CENTER_CHECK_INV},
    {100, COND_CHAOS1F_CENTER_CHECK},
    {10, COND_CHAOS1F_CENTER_CHECK_INV},
    {100, COND_CHAOS1F_CENTER_CHECK},
    {10, COND_CHAOS1F_CENTER_CHECK_INV},
    {100, COND_CHAOS1F_CENTER_CHECK},
    {0, COND_CHAOS1F_CENTER_CHECK_INV},
    {100, COND_CHAOS1F_CENTER_CHECK},
    {0, COND_CHAOS1F_CENTER_CHECK_INV},
    {100, COND_CHAOS1F_CENTER_CHECK},
    {10, COND_CHAOS1F_CENTER_CHECK_INV},
    {100, COND_CHAOS1F_CENTER_CHECK},
    {0, COND_CHAOS1F_CENTER_CHECK_INV},
    {100, COND_CHAOS1F_CENTER_CHECK},
    {10, COND_CHAOS1F_CENTER_CHECK_INV},
    {100, COND_CHAOS1F_CENTER_CHECK},
    {10, COND_CHAOS1F_CENTER_CHECK_INV},
    {200, COND_CHAOS1F_CENTER_CHECK},
    {10, COND_CHAOS1F_CENTER_CHECK_INV},
    {200, COND_CHAOS1F_CENTER_CHECK},
    {0, COND_CHAOS1F_CENTER_CHECK_INV},
    {200, COND_CHAOS1F_CENTER_CHECK},
    {0, COND_CHAOS1F_CENTER_CHECK_INV},
    {200, COND_CHAOS1F_CENTER_CHECK},
    {0, COND_CHAOS1F_CENTER_CHECK_INV},
    {200, COND_CHAOS1F_CENTER_CHECK},
    {0, COND_CHAOS1F_CENTER_CHECK_INV},
    {75, COND_ALWAYS},
    {75, COND_ALWAYS},
    {60, COND_ALWAYS},
    {50, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {33, COND_ALWAYS},
    {10, COND_ALWAYS},
    {10, COND_ALWAYS},
    {10, COND_ALWAYS},
    {5, COND_ALWAYS},
    {135, COND_CHAOS2F_CENTER_CHECK},
    {10, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {50, COND_ALWAYS},
    {50, COND_ALWAYS},
    {40, COND_ALWAYS},
    {40, COND_ALWAYS},
    {20, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {66, COND_ALWAYS},
    {10, COND_ALWAYS},
    {10, COND_ALWAYS},
    {5, COND_ALWAYS},
    {110, COND_CHAOS3F_CENTER_CHECK},
    {10, COND_ALWAYS},
    {5, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {33, COND_ALWAYS},
    {33, COND_ALWAYS},
    {33, COND_ALWAYS},
    {16, COND_ALWAYS},
    {16, COND_ALWAYS},
    {50, COND_ALWAYS},
    {66, COND_ALWAYS},
    {100, COND_ALWAYS},
    {100, COND_ALWAYS},
    {50, COND_ALWAYS},
    {5, COND_ALWAYS},
    {5, COND_ALWAYS},
    {5, COND_ALWAYS},
    {10, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
    {0, COND_ALWAYS},
};

static const EnemyDef enemies_all[] = {
    {"Weakling Kedama", 0, 1},
    {"Seed of Forgetfulness", 1, 2},
    {"Giant Walnut-Cracking Squirrel", 3, 2},
    {"Forest Flower Fairy", 5, 2},
    {"Fairytale Flower Girl", 7, 1},
    {"Sea of Trees Kedama", 8, 1},
    {"Golden Seed", 9, 1},
    {"Seed of Forgetfulness", 10, 1},
    {"Giant Walnut-Cracking Squirrel", 11, 1},
    {"Forest Flower Fairy", 12, 1},
    {"Fairytale Flower Girl", 13, 1},
    {"Sea of Trees Kedama", 14, 1},
    {"Nightmare Chrysalis", 15, 1},
    {"Juvenile Great Tree", 16, 1},
    {"Fairytale Man-Eating Wolf", 17, 1},
    {"Golden Seed", 18, 1},
    {"Giant Gold-Cracking Squirrel", 19, 1},
    {"Storybook Assassin Girl", 20, 1},
    {"Guardian Great Tree", 21, 1},
    {"Seed of Forgetfulness", 22, 1},
    {"Giant Walnut-Cracking Squirrel", 23, 1},
    {"Forest Flower Fairy", 24, 1},
    {"Fairytale Flower Girl", 25, 1},
    {"Sea of Trees Kedama", 26, 2},
    {"Nightmare Chrysalis", 28, 2},
    {"Juvenile Great Tree", 30, 2},
    {"Fairytale Man-Eating Wolf", 32, 2},
    {"Emerald Elemental", 34, 2},
    {"Bomb Fruit", 36, 1},
    {"Nightmare Disciple", 37, 2},
    {"Gluttonous Memorytrap", 39, 2},
    {"Golden Seed", 41, 2},
    {"Giant Gold-Cracking Squirrel", 43, 2},
    {"Storybook Assassin Girl", 45, 2},
    {"Guardian Great Tree", 47, 2},
    {"Nightmare Chrysalis", 49, 1},
    {"Nightmare Disciple", 50, 1},
    {"Magic Circle Kedama", 51, 1},
    {"Glaring Magic Doll", 52, 1},
    {"Mind Sphere", 53, 1},
    {"Amethyst Elemental", 54, 1},
    {"Hexagonal Mind", 55, 1},
    {"Shadowcat", 56, 1},
    {"Nightmare Foot Soldier", 57, 1},
    {"Nightmare Chrysalis", 58, 1},
    {"Nightmare Disciple", 59, 1},
    {"Magic Circle Kedama", 60, 1},
    {"Glaring Magic Doll", 61, 1},
    {"Mind Sphere", 62, 1},
    {"Amethyst Elemental", 63, 1},
    {"Shadowcat", 64, 1},
    {"Nightmare Foot Soldier", 65, 1},
    {"Hexagonal Mind", 66, 1},
    {"Nightmare Chrysalis", 67, 2},
    {"Nightmare Disciple", 69, 2},
    {"Nightmare Foot Soldier", 71, 2},
    {"?????", 73, 2},
    {"????????", 75, 2},
    {"Nightmare Disciple", 77, 1},
    {"Thieving Mouse", 78, 1},
    {"Blossoming Fairy", 79, 1},
    {"Old Sakura Informant", 80, 1},
    {"Nightmare Foot Soldier", 81, 1},
    {"Maneater Carp", 82, 1},
    {"Swaying Dream Chrysalis", 83, 1},
    {"Bakeneko Constable", 84, 1},
    {"Great Bandit Mouse", 85, 1},
    {"Affluent Manekineko", 86, 1},
    {"Brightwind Flutterers", 87, 1},
    {"Nightmare Disciple", 88, 2},
    {"Thieving Mouse", 90, 2},
    {"Blossoming Fairy", 92, 1},
    {"Old Sakura Informant", 93, 1},
    {"Nightmare Foot Soldier", 94, 2},
    {"Maneater Carp", 96, 1},
    {"Swaying Dream Chrysalis", 97, 2},
    {"Bakeneko Constable", 99, 1},
    {"Topaz Elemental", 100, 2},
    {"Brightwind Flutterers", 102, 2},
    {"Great Bandit Mouse", 104, 2},
    {"Affluent Manekineko", 106, 2},
    {"Oni Ginkgo Seed", 108, 2},
    {"Venerable Elder Ginkgo", 110, 2},
    {"Oni Ginkgo Sage", 112, 2},
    {"Nightmare Disciple", 114, 1},
    {"Thieving Mouse", 115, 1},
    {"Blossoming Fairy", 116, 1},
    {"Old Sakura Informant", 117, 1},
    {"Nightmare Foot Soldier", 118, 1},
    {"Maneater Carp", 119, 1},
    {"Swaying Dream Chrysalis", 120, 1},
    {"Bakeneko Constable", 121, 1},
    {"Topaz Elemental", 122, 1},
    {"Brightwind Flutterers", 123, 1},
    {"Oni Ginkgo Seed", 124, 1},
    {"Venerable Elder Ginkgo", 125, 1},
    {"Spring Breeze Kedama", 126, 1},
    {"Swaying Dream Apostle", 127, 1},
    {"Oni Ginkgo Blossom", 128, 1},
    {"Mist Beast of the Lost Dream", 129, 1},
    {"Great Bandit Mouse", 130, 1},
    {"Affluent Manekineko", 131, 1},
    {"Oni Ginkgo Sage", 132, 1},
    {"Symbol of Light and Wind", 133, 1},
    {"Terror-Sucking Sapling", 134, 1},
    {"Wetlands Onibi", 135, 1},
    {"Fluorescent Dimflower", 136, 1},
    {"Zirconia Elemental", 137, 1},
    {"Marsh Deathsprite", 138, 1},
    {"Wetlands Flier", 139, 1},
    {"Fluorescent Shineflower", 140, 1},
    {"Raging Swamp Monster", 141, 1},
    {"Swampstone Kedama", 142, 1},
    {"Swampland Assassin", 143, 1},
    {"Despair of the Drowning", 144, 1},
    {"Tin-Tinted Fairy", 145, 1},
    {"Moonlight Dancer", 146, 1},
    {"Terror-Gluttonizing Tree", 147, 1},
    {"Moonlight Necromancer", 148, 1},
    {"Soldier of the Sorrowful Dream", 149, 1},
    {"Wetlands Onibi", 150, 1},
    {"Fluorescent Dimflower", 151, 2},
    {"Zirconia Elemental", 153, 2},
    {"Marsh Deathsprite", 155, 2},
    {"Wetlands Flier", 157, 2},
    {"Swampstone Kedama", 159, 1},
    {"Moonlight Necromancer", 160, 1},
    {"Fluorescent Shineflower", 161, 1},
    {"Raging Swamp Monster", 162, 1},
    {"Terror-Sucking Sapling", 163, 2},
    {"Swampland Assassin", 165, 2},
    {"Despair of the Drowning", 167, 2},
    {"Tin-Tinted Fairy", 169, 1},
    {"Moonlight Dancer", 170, 1},
    {"Terror-Gluttonizing Tree", 171, 1},
    {"Soldier of the Sorrowful Dream", 172, 1},
    {"Terror-Sucking Sapling", 173, 1},
    {"Wetlands Onibi", 174, 1},
    {"Fluorescent Dimflower", 175, 1},
    {"Zirconia Elemental", 176, 1},
    {"Marsh Deathsprite", 177, 1},
    {"Wetlands Flier", 178, 1},
    {"Swampstone Kedama", 179, 1},
    {"Moonlight Necromancer", 180, 1},
    {"Swampland Assassin", 181, 1},
    {"Despair of the Drowning", 182, 1},
    {"Tin-Tinted Fairy", 183, 1},
    {"Soldier of the Sorrowful Dream", 184, 1},
    {"Moonlight Dancer", 185, 1},
    {"Terror-Gluttonizing Tree", 186, 2},
    {"Wildscream Seedbed", 188, 2},
    {"Fluorescent Shineflower", 190, 1},
    {"Raging Swamp Monster", 191, 1},
    {"Belligerent Hitodama", 192, 1},
    {"Lava Child", 193, 1},
    {"Watchdog of the Battlefield", 194, 1},
    {"Orb of Flame", 195, 1},
    {"Blazing Kedama", 196, 1},
    {"Lava Swallower", 197, 1},
    {"Circle of Flame", 198, 1},
    {"Victim of Slaughter", 199, 1},
    {"Blood-Sucking Blade", 200, 1},
    {"Slaughter Avenger", 201, 1},
    {"Belligerent Hitodama", 202, 2},
    {"Lava Child", 204, 2},
    {"Watchdog of the Battlefield", 206, 2},
    {"Orb of Flame", 208, 2},
    {"Blazing Kedama", 210, 2},
    {"Lava Swallower", 212, 1},
    {"Victim of Slaughter", 213, 2},
    {"Scarlet Fairy", 215, 2},
    {"Circle of Flame", 217, 1},
    {"Ruby Blaze Golem", 218, 2},
    {"Smelter Ruby", 220, 2},
    {"Blood-Sucking Blade", 222, 2},
    {"Blaze Golem", 224, 1},
    {"Nightmare Premonition", 225, 1},
    {"Slaughter Avenger", 226, 1},
    {"Belligerent Hitodama", 227, 1},
    {"Lava Child", 228, 1},
    {"Watchdog of the Battlefield", 229, 1},
    {"Orb of Flame", 230, 1},
    {"Blazing Kedama", 231, 1},
    {"Lava Swallower", 232, 1},
    {"Victim of Slaughter", 233, 1},
    {"Scarlet Fairy", 234, 1},
    {"Smelter Ruby", 235, 1},
    {"Blood-Sucking Blade", 236, 1},
    {"Blaze Golem", 237, 1},
    {"Ruby Elemental", 238, 1},
    {"Nightmare Premonition", 239, 1},
    {"Orthrus of the Battlefield", 240, 1},
    {"Circle of Flame", 241, 1},
    {"Ruby Blaze Golem", 242, 1},
    {"Slaughter Avenger", 243, 1},
    {"Solitude-Peddling Girl", 244, 1},
    {"Crystal Cracker", 245, 1},
    {"Frost Baby", 246, 1},
    {"Freezing Widow", 247, 1},
    {"Lapis-Blue Fairy", 248, 1},
    {"Frigid Shellbug", 249, 1},
    {"Crystal Eater", 250, 1},
    {"Silver Wolf Darling", 251, 1},
    {"Silver Wolf", 252, 1},
    {"Nightmare Manifest", 253, 1},
    {"Frost Golem", 254, 1},
    {"Crystal Seed", 255, 1},
    {"Twinkling Icicle", 256, 1},
    {"Ice Crystal Warlock", 257, 1},
    {"Solitude-Peddling Girl", 258, 2},
    {"Crystal Cracker", 260, 2},
    {"Frost Baby", 262, 2},
    {"Freezing Widow", 264, 2},
    {"Lapis-Blue Fairy", 266, 2},
    {"Frigid Shellbug", 268, 2},
    {"Ice Crystal Warlock", 270, 2},
    {"Poisonous Prison Bee", 272, 2},
    {"Silver Wolf", 274, 2},
    {"Crystal Eater", 276, 2},
    {"Silver Wolf Darling", 278, 2},
    {"Crystal Seed", 280, 2},
    {"Twinkling Icicle", 282, 2},
    {"Sapphire Frost Golem", 284, 2},
    {"Nightmare Manifest", 286, 1},
    {"Frost Golem", 287, 1},
    {"Solitude-Peddling Girl", 288, 1},
    {"Crystal Cracker", 289, 1},
    {"Frost Baby", 290, 1},
    {"Freezing Widow", 291, 1},
    {"Lapis-Blue Fairy", 292, 1},
    {"Frigid Shellbug", 293, 1},
    {"Ice Crystal Warlock", 294, 1},
    {"Poisonous Prison Bee", 295, 1},
    {"Silver Wolf", 296, 1},
    {"Crystal Seed", 297, 1},
    {"Twinkling Icicle", 298, 1},
    {"Sapphire Elemental", 299, 1},
    {"Ice Kedama", 300, 1},
    {"Nightmare Manifest", 301, 1},
    {"Frost Golem", 302, 1},
    {"Queen of the Blizzard", 303, 1},
    {"Crystal Eater", 304, 1},
    {"Silver Wolf Darling", 305, 1},
    {"Sapphire Frost Golem", 306, 1},
    {"Stirring Power", 307, 1},
    {"Child of the Sun", 308, 1},
    {"Dayflower Fairy", 309, 1},
    {"Ideal-Embracing Maiden", 310, 1},
    {"Stump of Order", 311, 1},
    {"Nightmare Glimpsed From the Gap", 312, 1},
    {"Emissary of the Sun", 313, 1},
    {"Holy Swarm Premonition", 314, 1},
    {"Twinkling Nightmare Warden", 315, 1},
    {"Masterless Ghostblade", 316, 1},
    {"Flowering Order", 317, 1},
    {"Detestable Brightblade", 318, 1},
    {"Wingdrake of Power", 319, 1},
    {"Infant Power Dragon", 320, 1},
    {"Stirring Power", 321, 1},
    {"Child of the Sun", 322, 1},
    {"Dayflower Fairy", 323, 1},
    {"Ideal-Embracing Maiden", 324, 1},
    {"Stump of Order", 325, 1},
    {"Nightmare Glimpsed From the Gap", 326, 1},
    {"Holy Swarm Premonition", 327, 1},
    {"Infant Power Dragon", 328, 1},
    {"Purelight Kedama", 329, 1},
    {"Sunlight Dancer", 330, 1},
    {"Emissary of the Sun", 331, 1},
    {"Untouchable Holystone", 332, 1},
    {"Opal Elemental", 333, 1},
    {"Twinkling Nightmare Warden", 334, 1},
    {"Detestable Brightblade", 335, 1},
    {"Masterless Ghostblade", 336, 1},
    {"Flowering Order", 337, 1},
    {"Wingdrake of Power", 338, 1},
    {"Stirring Power", 339, 1},
    {"Child of the Sun", 340, 1},
    {"Dayflower Fairy", 341, 1},
    {"Ideal-Embracing Maiden", 342, 1},
    {"Stump of Order", 343, 1},
    {"Nightmare Glimpsed From the Gap", 344, 1},
    {"Holy Swarm Premonition", 345, 1},
    {"Infant Power Dragon", 346, 1},
    {"Purelight Kedama", 347, 1},
    {"Sunlight Dancer", 348, 1},
    {"Ideal Swarmling", 349, 1},
    {"Opal Elemental", 350, 1},
    {"Twinkling Nightmare Warden", 351, 1},
    {"Masterless Ghostblade", 352, 1},
    {"Flowering Order", 353, 1},
    {"Emissary of the Sun", 354, 1},
    {"Untouchable Holystone", 355, 1},
    {"Detestable Brightblade", 356, 1},
    {"Wingdrake of Power", 357, 1},
    {"Miniscule One", 358, 1},
    {"Jet-Black Kedama", 359, 1},
    {"Symbol of Falsehood", 360, 1},
    {"Dreaming Queen of Fire", 361, 1},
    {"Nobody Wishing to Be Somebody", 362, 1},
    {"Hellfire Cerberus", 363, 1},
    {"Purple Ruin Fairy", 364, 1},
    {"Onyx Elemental", 365, 1},
    {"Symbol of Atrocity", 366, 1},
    {"Indolent Power", 367, 1},
    {"Miniscule One", 368, 1},
    {"Jet-Black Kedama", 369, 1},
    {"Symbol of Falsehood", 370, 1},
    {"Nobody Wishing to Be Somebody", 371, 1},
    {"Purple Ruin Fairy", 372, 1},
    {"Dreaming Queen of Wind", 373, 1},
    {"Citadel Beetle", 374, 1},
    {"Onyx Elemental", 375, 1},
    {"Symbol of Atrocity", 376, 1},
    {"Indolent Power", 377, 1},
    {"Bloated Avarice", 378, 1},
    {"Symbol of Avarice", 379, 1},
    {"Jet-Black Kedama", 380, 1},
    {"Symbol of Falsehood", 381, 1},
    {"Nobody Wishing to Be Somebody", 382, 1},
    {"Purple Ruin Fairy", 383, 1},
    {"Symbol of Jealousy", 384, 1},
    {"Onyx Elemental", 385, 1},
    {"Dreaming Queen of Cold", 386, 1},
    {"Ruthless Enforcer", 387, 1},
    {"Symbol of Atrocity", 388, 1},
    {"Indolent Power", 389, 1},
    {"Bloated Avarice", 390, 1},
    {"Despairing Nobodies", 391, 1},
    {"Miniscule One", 392, 1},
    {"Jet-Black Kedama", 393, 1},
    {"Symbol of Falsehood", 394, 1},
    {"Nobody Wishing to Be Somebody", 395, 1},
    {"Purple Ruin Fairy", 396, 1},
    {"Symbol of Jealousy", 397, 1},
    {"Onyx Elemental", 398, 1},
    {"Dreaming Queen of Nature", 399, 1},
    {"Rampaging Nature", 400, 1},
    {"Symbol of Atrocity", 401, 1},
    {"Indolent Power", 402, 1},
    {"Bloated Avarice", 403, 1},
    {"Despairing Nobodies", 404, 1},
    {"Dreaming Queen of Fire", 405, 1},
    {"Hellfire Cerberus", 406, 1},
    {"Dreaming Queen of Wind", 407, 1},
    {"Citadel Beetle", 408, 1},
    {"Dreaming Queen of Cold", 409, 1},
    {"Ruthless Enforcer", 410, 1},
    {"Dream Soul of the Weak", 411, 1},
    {"Chaos Egg", 412, 1},
    {"Multiworld Freesia", 413, 2},
    {"Splendorous Queen of Physical", 415, 2},
    {"Crystalline Lens of the Apocalypse", 417, 2},
    {"Essence Elemental", 419, 2},
    {"Crystal Guardian", 421, 2},
    {"Splendorous Queen of Darkness", 423, 2},
    {"Songstress of the End", 425, 2},
    {"Abyssal Chimera", 427, 2},
    {"Phlogiston of the Finale", 429, 2},
    {"Splendorous Queen of Mysticism", 431, 2},
    {"Chaos Butterfly", 433, 2},
    {"Splendorous Queen of Spirit", 435, 2},
    {"Sunken of the Shining Nightmare", 437, 2},
    {"Void Tree Icon", 439, 2},
    {"Lunacy of the Weak", 441, 2},
    {"Phlogiston Construct", 443, 2},
    {"World-Swallowing Blackness", 445, 2},
    {"Concept of Ruin", 447, 2},
    {"One Who Judges", 449, 2},
    {"Dream Soul of the Weak", 451, 1},
    {"Chaos Egg", 452, 1},
    {"Multiworld Freesia", 453, 1},
    {"Crystalline Lens of the Apocalypse", 454, 1},
    {"Splendorous Queen of Darkness", 455, 1},
    {"Songstress of the End", 456, 1},
    {"Abyssal Chimera", 457, 1},
    {"Chaos Butterfly", 458, 1},
    {"Sunken of the Shining Nightmare", 459, 1},
    {"Void Tree Icon", 460, 1},
    {"Lunacy of the Weak", 461, 1},
    {"World-Swallowing Blackness", 462, 2},
    {"Phlogiston Construct", 464, 1},
    {"Phlogiston of the Finale", 465, 1},
    {"Essence Elemental", 466, 1},
    {"Crystal Guardian", 467, 1},
    {"Dream Soul of the Weak", 468, 1},
    {"Chaos Egg", 469, 1},
    {"Multiworld Freesia", 470, 1},
    {"Crystalline Lens of the Apocalypse", 471, 1},
    {"Abyssal Chimera", 472, 1},
    {"Phlogiston of the Finale", 473, 1},
    {"Splendorous Queen of Mysticism", 474, 1},
    {"Chaos Butterfly", 475, 1},
    {"Sunken of the Shining Nightmare", 476, 1},
    {"Void Tree Icon", 477, 1},
    {"Lunacy of the Weak", 478, 1},
    {"Phlogiston Construct", 479, 2},
    {"World-Swallowing Blackness", 481, 1},
    {"Essence Elemental", 482, 1},
    {"Crystal Guardian", 483, 1},
    {"Songstress of the End", 484, 1},
    {"Dream Soul of the Weak", 485, 1},
    {"Multiworld Freesia", 486, 1},
    {"Crystalline Lens of the Apocalypse", 487, 1},
    {"Songstress of the End", 488, 1},
    {"Abyssal Chimera", 489, 1},
    {"Phlogiston of the Finale", 490, 1},
    {"Chaos Butterfly", 491, 1},
    {"Splendorous Queen of Spirit", 492, 1},
    {"Sunken of the Shining Nightmare", 493, 1},
    {"Void Tree Icon", 494, 1},
    {"Lunacy of the Weak", 495, 1},
    {"Phlogiston Construct", 496, 1},
    {"World-Swallowing Blackness", 497, 1},
    {"Concept of Ruin", 498, 1},
    {"Chaos Egg", 499, 1},
    {"Essence Elemental", 500, 1},
    {"Crystal Guardian", 501, 1},
};

static const ProximityDef proximities_all[] = {
    {4, 2, 100, 1},
    {5, 1, 200, 3},
    {8, 0, 100, 2},
    {9, 0, 100, 4},
    {10, 1, 100, 2},
    {11, 1, 200, -1},
    {12, 2, 50, -1},
    {13, 1, 100, -1},
    {14, 0, 100, -1},
    {15, 3, 50, -1},
    {16, 1, 200, -1},
    {18, 1, 200, -1},
    {19, 1, 200, -1},
    {20, 0, 100, -1},
    {23, 3, 100, 6},
    {24, 2, 50, -1},
    {4, 2, 100, 0},
    {5, 1, 200, 2},
    {7, 1, 100, 7},
    {8, 0, 100, 1},
    {9, 0, 100, 3},
    {10, 1, 100, 1},
    {11, 1, 200, 6},
    {12, 2, 50, 10},
    {13, 1, 100, 6},
    {14, 0, 100, 6},
    {15, 3, 50, 11},
    {16, 1, 200, 7},
    {18, 1, 200, -1},
    {19, 1, 200, -1},
    {20, 0, 100, -1},
    {23, 3, 100, 8},
    {24, 2, 50, 10},
    {5, 1, 200, 2},
    {7, 1, 100, 7},
    {9, 0, 100, 3},
    {10, 1, 100, 1},
    {11, 2, 50, 14},
    {12, 1, 100, 6},
    {13, 0, 100, 6},
    {14, 3, 50, 15},
    {15, 1, 100, 7},
    {18, 1, 200, 11},
    {19, 1, 100, 11},
    {20, 0, 100, 11},
    {21, 2, 100, 0},
    {8, 3, 200, 4},
    {14, 3, 200, 4},
    {11, 3, 200, 5},
    {12, 3, 200, 5},
    {13, 3, 200, 5},
    {17, 0, 100, 7},
    {2, 0, 25, 8},
    {3, 0, 50, 8},
    {16, 0, 100, 8},
    {18, 0, 100, 8},
    {8, 3, 200, 4},
    {14, 3, 200, 4},
    {11, 3, 200, 5},
    {12, 3, 200, 5},
    {13, 3, 200, 5},
    {17, 0, 100, 6},
    {2, 0, 25, 7},
    {3, 0, 50, 7},
    {16, 0, 100, 7},
    {18, 0, 100, 7},
    {6, 2, 200, 1},
    {7, 2, 200, 1},
    {12, 1, 200, 2},
    {21, 1, 200, 2},
    {26, 1, 200, 2},
    {30, 0, 66, 5},
    {9, 2, 200, 7},
    {10, 2, 200, 7},
    {20, 1, 100, 10},
    {13, 3, 60, 8},
    {25, 2, 40, 9},
    {22, 1, 100, 3},
    {35, 1, 200, -1},
    {31, 1, 40, 9},
    {36, 2, 50, -1},
    {33, 3, 300, -1},
    {34, 3, 300, -1},
    {37, 1, 100, -1},
    {38, 1, 20, -1},
    {2, 2, 200, 1},
    {11, 2, 200, 1},
    {39, 1, 30, -1},
    {27, 1, 80, 5},
    {6, 2, 200, 1},
    {7, 2, 200, 1},
    {12, 1, 200, 2},
    {21, 1, 200, 2},
    {26, 1, 200, 2},
    {30, 0, 66, 5},
    {9, 2, 200, 7},
    {10, 2, 200, 7},
    {20, 1, 100, 9},
    {13, 3, 60, 10},
    {25, 2, 40, 11},
    {22, 1, 100, 3},
    {35, 1, 200, 12},
    {31, 1, 40, 11},
    {36, 2, 50, 14},
    {33, 3, 300, 13},
    {34, 3, 300, 13},
    {37, 1, 100, -1},
    {38, 1, 20, 14},
    {2, 2, 200, 1},
    {11, 2, 200, 1},
    {39, 1, 30, -1},
    {27, 1, 80, 5},
    {6, 2, 200, 1},
    {7, 2, 200, 1},
    {12, 1, 200, 2},
    {21, 1, 200, 2},
    {26, 1, 200, 2},
    {30, 0, 66, 5},
    {9, 2, 200, 7},
    {10, 2, 200, 7},
    {20, 1, 100, 9},
    {13, 3, 60, 16},
    {25, 2, 40, 17},
    {22, 1, 100, 3},
    {35, 1, 200, 10},
    {31, 1, 40, 17},
    {36, 2, 50, 18},
    {33, 3, 300, 11},
    {34, 3, 300, 11},
    {37, 1, 100, 15},
    {38, 1, 20, 18},
    {2, 2, 200, 1},
    {11, 2, 200, 1},
    {39, 1, 30, -1},
    {27, 1, 80, 5},
    {1, 0, 100, 0},
    {3, 0, 100, 0},
    {4, 0, 100, 1},
    {2, 0, 100, 4},
    {7, 0, 100, 4},
    {18, 1, 200, 5},
    {13, 1, 200, 8},
    {24, 2, 100, 9},
    {30, 2, 100, 10},
    {31, 2, 100, 10},
    {32, 2, 100, 10},
    {33, 2, 100, 10},
    {13, 1, 200, 11},
    {19, 2, 100, 12},
    {20, 2, 100, 12},
    {25, 1, 100, 13},
    {34, 1, 200, 14},
    {12, 1, 200, 11},
    {16, 1, 100, 15},
    {17, 1, 200, 15},
    {23, 2, 100, 9},
    {5, 0, 100, 1},
    {35, 1, 66, 7},
    {15, 3, 132, 6},
    {1, 0, 100, 9},
    {3, 0, 100, 9},
    {4, 0, 100, 0},
    {2, 0, 100, 3},
    {7, 0, 100, 3},
    {18, 1, 200, 4},
    {13, 1, 200, 5},
    {24, 2, 100, 10},
    {30, 2, 100, 11},
    {31, 2, 100, 11},
    {32, 2, 100, 11},
    {33, 2, 100, 11},
    {13, 1, 200, 12},
    {19, 2, 100, 13},
    {20, 2, 100, 13},
    {25, 1, 100, 14},
    {34, 1, 200, 6},
    {12, 1, 200, 12},
    {16, 1, 100, 15},
    {17, 1, 200, 15},
    {23, 2, 100, 10},
    {5, 0, 100, 0},
    {35, 1, 66, 8},
    {15, 3, 132, 7},
    {1, 0, 100, 0},
    {3, 0, 100, 0},
    {4, 0, 100, 1},
    {2, 0, 100, 4},
    {7, 0, 100, 4},
    {18, 1, 200, 5},
    {13, 1, 200, 6},
    {24, 2, 100, 8},
    {30, 2, 100, 9},
    {31, 2, 100, 9},
    {32, 2, 100, 9},
    {33, 2, 100, 9},
    {13, 1, 200, 10},
    {19, 2, 100, 12},
    {20, 2, 100, 12},
    {25, 1, 100, 13},
    {34, 1, 200, 7},
    {12, 1, 200, 10},
    {16, 1, 100, 11},
    {17, 1, 200, 11},
    {23, 2, 100, 8},
    {5, 0, 100, 1},
    {35, 1, 66, 16},
    {15, 3, 132, 15},
    {2, 0, 100, 0},
    {18, 2, 80, 1},
    {11, 1, 40, 2},
    {12, 1, 60, 2},
    {13, 1, 80, 2},
    {14, 2, 80, 3},
    {13, 2, 50, 3},
    {5, 1, 100, 5},
    {17, 2, 100, 7},
    {19, 2, 60, 8},
    {3, 0, 20, 6},
    {23, 1, 50, 9},
    {4, 0, 20, 6},
    {22, 2, 80, -1},
    {20, 2, 60, -1},
    {28, 1, 50, -1},
    {21, 1, 32, -1},
    {2, 0, 100, 0},
    {18, 2, 80, 1},
    {11, 1, 40, 2},
    {12, 1, 60, 2},
    {13, 1, 80, 2},
    {14, 2, 80, 3},
    {13, 2, 50, 3},
    {5, 1, 100, 5},
    {17, 2, 100, 6},
    {19, 2, 60, 11},
    {3, 0, 20, 8},
    {23, 1, 50, 14},
    {4, 0, 20, 8},
    {22, 2, 80, 10},
    {20, 2, 60, 12},
    {28, 1, 50, 13},
    {21, 1, 32, 9},
    {2, 0, 100, 0},
    {18, 2, 80, 1},
    {11, 1, 40, 2},
    {12, 1, 60, 2},
    {13, 1, 80, 2},
    {14, 2, 80, 3},
    {13, 2, 50, 3},
    {5, 1, 100, 5},
    {17, 2, 100, 6},
    {19, 2, 60, 9},
    {3, 0, 20, 14},
    {23, 1, 50, 16},
    {4, 0, 20, 14},
    {22, 2, 80, 8},
    {20, 2, 60, 10},
    {28, 1, 50, 12},
    {21, 1, 32, 15},
    {1, 0, 50, 0},
    {15, 2, 100, 3},
    {2, 1, 200, 5},
    {3, 1, 200, 5},
    {12, 2, 100, 8},
    {28, 2, 60, 9},
    {10, 1, 200, 10},
    {45, 1, 50, 6},
    {45, 2, 30, 6},
    {18, 0, 50, 0},
    {31, 0, 50, 1},
    {42, 2, 100, 2},
    {43, 1, 100, 11},
    {44, 1, 100, 11},
    {25, 1, 200, 12},
    {26, 2, 60, 10},
    {27, 2, 60, 10},
    {32, 0, 50, 1},
    {33, 0, 50, 1},
    {40, 1, 200, 13},
    {41, 1, 200, 13},
    {23, 1, 200, 12},
    {24, 1, 200, 12},
    {20, 1, 30, 7},
    {21, 1, 30, 7},
    {22, 1, 30, 7},
    {29, 2, 60, 9},
    {30, 2, 60, 9},
    {49, 2, 60, -1},
    {19, 0, 50, 0},
    {1, 0, 50, 0},
    {15, 2, 100, 3},
    {2, 1, 200, 5},
    {3, 1, 200, 5},
    {12, 2, 100, 8},
    {28, 2, 60, 14},
    {10, 1, 200, 15},
    {45, 1, 50, 9},
    {45, 2, 30, 9},
    {18, 0, 50, 0},
    {31, 0, 50, 1},
    {42, 2, 100, 2},
    {43, 1, 100, 11},
    {44, 1, 100, 11},
    {25, 1, 200, 12},
    {26, 2, 60, 15},
    {27, 2, 60, 15},
    {32, 0, 50, 1},
    {33, 0, 50, 1},
    {40, 1, 200, 6},
    {41, 1, 200, 6},
    {23, 1, 200, 12},
    {24, 1, 200, 12},
    {20, 1, 30, 10},
    {21, 1, 30, 10},
    {22, 1, 30, 10},
    {29, 2, 60, 14},
    {30, 2, 60, 14},
    {49, 2, 60, -1},
    {19, 0, 50, 0},
    {1, 0, 50, 0},
    {15, 2, 100, 3},
    {2, 1, 200, 5},
    {3, 1, 200, 5},
    {12, 2, 100, 8},
    {28, 2, 60, 13},
    {10, 1, 200, 14},
    {45, 1, 50, 16},
    {45, 2, 30, 16},
    {18, 0, 50, 0},
    {31, 0, 50, 1},
    {42, 2, 100, 2},
    {43, 1, 100, 9},
    {44, 1, 100, 9},
    {25, 1, 200, 10},
    {26, 2, 60, 14},
    {27, 2, 60, 14},
    {32, 0, 50, 1},
    {33, 0, 50, 1},
    {40, 1, 200, 6},
    {41, 1, 200, 6},
    {23, 1, 200, 10},
    {24, 1, 200, 10},
    {20, 1, 30, 17},
    {21, 1, 30, 17},
    {22, 1, 30, 17},
    {29, 2, 60, 13},
    {30, 2, 60, 13},
    {49, 2, 60, 15},
    {19, 0, 50, 0},
    {25, 1, 200, 2},
    {17, 1, 200, 3},
    {18, 1, 200, 3},
    {19, 1, 200, 3},
    {20, 1, 200, 3},
    {21, 2, 60, 4},
    {22, 2, 60, 4},
    {29, 2, 60, 7},
    {26, 2, 80, 8},
    {28, 2, 80, 9},
    {23, 2, 60, 10},
    {13, 1, 40, 11},
    {16, 1, 40, 11},
    {8, 1, 100, 12},
    {32, 2, 80, 13},
    {15, 1, 40, 11},
    {39, 2, 100, -1},
    {44, 0, 100, -1},
    {27, 2, 80, 8},
    {24, 2, 100, 6},
    {43, 2, 32, -1},
    {14, 1, 40, 11},
    {25, 1, 200, 2},
    {17, 1, 200, 3},
    {18, 1, 200, 3},
    {19, 1, 200, 3},
    {20, 1, 200, 3},
    {21, 2, 60, 4},
    {22, 2, 60, 4},
    {29, 2, 60, 6},
    {26, 2, 80, 13},
    {28, 2, 80, 15},
    {23, 2, 60, 16},
    {13, 1, 40, 14},
    {16, 1, 40, 14},
    {8, 1, 100, 17},
    {32, 2, 80, 7},
    {15, 1, 40, 14},
    {39, 2, 100, 9},
    {44, 0, 100, 12},
    {27, 2, 80, 13},
    {24, 2, 100, 10},
    {43, 2, 32, 11},
    {14, 1, 40, 14},
    {25, 1, 200, 2},
    {17, 1, 200, 3},
    {18, 1, 200, 3},
    {19, 1, 200, 3},
    {20, 1, 200, 3},
    {21, 2, 60, 4},
    {22, 2, 60, 4},
    {29, 2, 60, 6},
    {26, 2, 80, 12},
    {28, 2, 80, 13},
    {23, 2, 60, 14},
    {13, 1, 40, 17},
    {16, 1, 40, 17},
    {8, 1, 100, 18},
    {32, 2, 80, 7},
    {15, 1, 40, 17},
    {39, 2, 100, 9},
    {44, 0, 100, 11},
    {27, 2, 80, 12},
    {24, 2, 100, 15},
    {43, 2, 32, 16},
    {14, 1, 40, 17},
    {17, 2, 100, 7},
    {15, 2, 100, 2},
    {16, 2, 100, 2},
    {13, 0, 100, 4},
    {4, 0, 100, 0},
    {25, 3, 120, 8},
    {24, 2, 100, 3},
    {20, 1, 60, 5},
    {45, 3, 120, 8},
    {44, 2, 100, -1},
    {49, 2, 50, -1},
    {51, 2, 100, -1},
    {56, 2, 100, -1},
    {73, 2, 80, -1},
    {70, 2, 40, -1},
    {71, 2, 40, -1},
    {66, 2, 40, -1},
    {47, 0, 100, -1},
    {48, 1, 33, -1},
    {50, 2, 75, -1},
    {57, 3, 120, 8},
    {72, 2, 40, 9},
    {18, 3, 120, 8},
    {78, 2, 100, -1},
    {86, 3, 120, -1},
    {89, 2, 40, 9},
    {90, 1, 50, -1},
    {79, 3, 120, 8},
    {17, 2, 100, 7},
    {15, 2, 100, 2},
    {16, 2, 100, 2},
    {13, 0, 100, 3},
    {4, 0, 100, 0},
    {25, 3, 120, 8},
    {24, 2, 100, -1},
    {20, 1, 60, -1},
    {45, 3, 120, 8},
    {44, 2, 100, 5},
    {49, 2, 50, 6},
    {51, 2, 100, 6},
    {56, 2, 100, -1},
    {73, 2, 80, -1},
    {70, 2, 40, 10},
    {71, 2, 40, 10},
    {66, 2, 40, -1},
    {47, 0, 100, 11},
    {48, 1, 33, 11},
    {50, 2, 75, 6},
    {57, 3, 120, 8},
    {72, 2, 40, 9},
    {18, 3, 120, 8},
    {78, 2, 100, -1},
    {86, 3, 120, -1},
    {89, 2, 40, 9},
    {90, 1, 50, -1},
    {79, 3, 120, 8},
    {17, 2, 100, 5},
    {15, 2, 100, 1},
    {16, 2, 100, 1},
    {13, 0, 100, 2},
    {4, 0, 100, -1},
    {25, 3, 120, 8},
    {24, 2, 100, -1},
    {20, 1, 60, -1},
    {45, 3, 120, 8},
    {44, 2, 100, -1},
    {49, 2, 50, -1},
    {51, 2, 100, -1},
    {56, 2, 100, 6},
    {73, 2, 80, 7},
    {70, 2, 40, 10},
    {71, 2, 40, 10},
    {66, 2, 40, 11},
    {47, 0, 100, -1},
    {48, 1, 33, -1},
    {50, 2, 75, -1},
    {57, 3, 120, 8},
    {72, 2, 40, 9},
    {18, 3, 120, 8},
    {78, 2, 100, -1},
    {86, 3, 120, -1},
    {89, 2, 40, 9},
    {90, 1, 50, 11},
    {79, 3, 120, 8},
    {17, 2, 100, 6},
    {15, 2, 100, 2},
    {16, 2, 100, 2},
    {13, 0, 100, 3},
    {4, 0, 100, 0},
    {25, 3, 120, 9},
    {24, 2, 100, 13},
    {20, 1, 60, 14},
    {45, 3, 120, 9},
    {44, 2, 100, 15},
    {49, 2, 50, 16},
    {51, 2, 100, 16},
    {56, 2, 100, 17},
    {73, 2, 80, 18},
    {70, 2, 40, 11},
    {71, 2, 40, 11},
    {66, 2, 40, 12},
    {47, 0, 100, -1},
    {48, 1, 33, -1},
    {50, 2, 75, 16},
    {57, 3, 120, 9},
    {72, 2, 40, 10},
    {18, 3, 120, 9},
    {78, 2, 100, 7},
    {86, 3, 120, 8},
    {89, 2, 40, 10},
    {90, 1, 50, 12},
    {79, 3, 120, 9},
    {30, 2, 80, 3},
    {16, 0, 100, 1},
    {24, 3, 160, 5},
    {27, 3, 160, 6},
    {28, 3, 160, 6},
    {14, 1, 200, 8},
    {9, 1, 200, 9},
    {10, 1, 200, 9},
    {12, 1, 200, 9},
    {13, 1, 100, 15},
    {31, 1, 30, 18},
    {39, 0, 100, 10},
    {17, 1, 200, 4},
    {18, 1, 200, 4},
    {23, 3, 160, 5},
    {25, 3, 160, 5},
    {26, 3, 160, 6},
    {15, 1, 200, 8},
    {11, 1, 200, 9},
    {37, 1, 100, 2},
    {42, 1, 100, 12},
    {40, 0, 100, 10},
    {70, 2, 80, 3},
    {54, 1, 200, 8},
    {55, 1, 200, 8},
    {53, 1, 100, 15},
    {38, 1, 60, 16},
    {43, 1, 100, 12},
    {19, 1, 200, 4},
    {21, 1, 200, 4},
    {20, 1, 200, 4},
    {41, 1, 100, 12},
    {78, 1, 60, 16},
    {30, 2, 80, 4},
    {16, 0, 100, 1},
    {24, 3, 160, 14},
    {27, 3, 160, 15},
    {28, 3, 160, 15},
    {14, 1, 200, 5},
    {9, 1, 200, 6},
    {10, 1, 200, 6},
    {12, 1, 200, 6},
    {13, 1, 100, 9},
    {31, 1, 30, 11},
    {39, 0, 100, 13},
    {17, 1, 200, 3},
    {18, 1, 200, 3},
    {23, 3, 160, 14},
    {25, 3, 160, 14},
    {26, 3, 160, 15},
    {15, 1, 200, 5},
    {11, 1, 200, 6},
    {37, 1, 100, 2},
    {42, 1, 100, 7},
    {40, 0, 100, 13},
    {70, 2, 80, 4},
    {54, 1, 200, 5},
    {55, 1, 200, 5},
    {53, 1, 100, 9},
    {38, 1, 60, 10},
    {43, 1, 100, 7},
    {19, 1, 200, 3},
    {21, 1, 200, 3},
    {20, 1, 200, 3},
    {41, 1, 100, 7},
    {78, 1, 60, 10},
    {30, 2, 80, 6},
    {16, 0, 100, 1},
    {24, 3, 160, 13},
    {27, 3, 160, 14},
    {28, 3, 160, 14},
    {14, 1, 200, 15},
    {9, 1, 200, 4},
    {10, 1, 200, 4},
    {12, 1, 200, 4},
    {13, 1, 100, 9},
    {31, 1, 30, 12},
    {39, 0, 100, 5},
    {17, 1, 200, 3},
    {18, 1, 200, 3},
    {23, 3, 160, 13},
    {25, 3, 160, 13},
    {26, 3, 160, 14},
    {15, 1, 200, 15},
    {11, 1, 200, 4},
    {37, 1, 100, 2},
    {42, 1, 100, 7},
    {40, 0, 100, 5},
    {70, 2, 80, 6},
    {54, 1, 200, 15},
    {55, 1, 200, 15},
    {53, 1, 100, 9},
    {38, 1, 60, 10},
    {43, 1, 100, 7},
    {19, 1, 200, 3},
    {21, 1, 200, 3},
    {20, 1, 200, 3},
    {41, 1, 100, 7},
    {78, 1, 60, 10},
    {16, 0, 100, 14},
    {24, 3, 160, 15},
    {27, 3, 160, 16},
    {28, 3, 160, 16},
    {14, 1, 200, 3},
    {9, 1, 200, 4},
    {10, 1, 200, 4},
    {12, 1, 200, 4},
    {13, 1, 100, 9},
    {31, 1, 30, 12},
    {39, 0, 100, 5},
    {17, 1, 200, 2},
    {18, 1, 200, 2},
    {23, 3, 160, 15},
    {25, 3, 160, 15},
    {26, 3, 160, 16},
    {15, 1, 200, 3},
    {11, 1, 200, 4},
    {37, 1, 100, 1},
    {42, 1, 100, 6},
    {40, 0, 100, 5},
    {54, 1, 200, 3},
    {55, 1, 200, 3},
    {53, 1, 100, 9},
    {38, 1, 60, 10},
    {43, 1, 100, 6},
    {19, 1, 200, 2},
    {21, 1, 200, 2},
    {20, 1, 200, 2},
    {41, 1, 100, 6},
    {78, 1, 60, 10},
};


static const FloorDef floors[] = {
    {"oblivion_1f", 1, 1, 0, 0, 7, 0, 16},
    {"oblivion_2f", 1, 2, 0, 7, 12, 16, 17},
    {"oblivion_3f", 1, 3, 0, 19, 16, 33, 13},
    {"dreampath_1f", 2, 1, 0, 35, 9, 46, 10},
    {"dreampath_2f", 2, 2, 0, 44, 9, 56, 10},
    {"despair_1f", 3, 1, 0, 53, 5, 66, 0},
    {"anguish_1f", 4, 1, 0, 58, 11, 66, 23},
    {"anguish_2f", 4, 2, 0, 69, 15, 89, 23},
    {"anguish_3f", 4, 3, 0, 84, 20, 112, 23},
    {"fragile_1f", 5, 1, 1, 104, 16, 135, 24},
    {"fragile_2f", 5, 2, 1, 120, 16, 159, 24},
    {"fragile_3f", 5, 3, 1, 136, 17, 183, 24},
    {"unforgiven_1f", 6, 1, 1, 153, 10, 207, 17},
    {"unforgiven_2f", 6, 2, 1, 163, 15, 224, 17},
    {"unforgiven_3f", 6, 3, 1, 178, 17, 241, 17},
    {"solitary_1f", 7, 1, 0, 195, 14, 258, 30},
    {"solitary_2f", 7, 2, 0, 209, 16, 288, 30},
    {"solitary_3f", 7, 3, 0, 225, 19, 318, 30},
    {"utopia_1f", 8, 1, 0, 244, 14, 348, 22},
    {"utopia_2f", 8, 2, 0, 258, 18, 370, 22},
    {"utopia_3f", 8, 3, 0, 276, 19, 392, 22},
    {"greatnightmare_1f", 9, 1, 1, 295, 10, 414, 28},
    {"greatnightmare_2f", 9, 2, 1, 305, 12, 442, 28},
    {"greatnightmare_3f", 9, 3, 0, 317, 12, 470, 28},
    {"greatnightmare_4f", 9, 4, 0, 329, 19, 498, 28},
    {"chaos_1f", 10, 1, 0, 348, 21, 526, 33},
    {"chaos_2f", 10, 2, 0, 369, 16, 559, 33},
    {"chaos_3f", 10, 3, 0, 385, 16, 592, 33},
    {"chaos_4f", 10, 4, 0, 401, 17, 625, 31},
};


static int o1_start_area_check(int x, int y) {
    if (x > 83) {
        return 1;
    }
    if (x > 71 && x < 84 && y > 47 && y < 76) {
        return 1;
    }
    return 0;
}

static int eval_condition(uint8_t cond, int x, int y) {
    switch (cond) {
        case COND_ALWAYS:
            return 1;
        case COND_ANGUISH2F_UPPER_CHECK:
            return y > 69;
        case COND_ANGUISH2F_UPPER_CHECK_INV:
            return !(y > 69);
        case COND_ANGUISH3F_LOWER_CHECK:
            return y < 78;
        case COND_CHAOS1F_CENTER_CHECK:
            return x > 63 && x < 77 && y > 60 && y < 74;
        case COND_CHAOS1F_CENTER_CHECK_INV:
            return !(x > 63 && x < 77 && y > 60 && y < 74);
        case COND_CHAOS2F_CENTER_CHECK:
            return x > 68 && x < 82 && y > 68 && y < 82;
        case COND_CHAOS3F_CENTER_CHECK:
            return x > 66 && x < 80 && y > 66 && y < 80;
        case COND_DESPAIR1F_AREA_CHECK:
            return x > 69 && x < 81 && y > 39 && y < 67;
        case COND_DESPAIR1F_AREA_CHECK_INV:
            return !(x > 69 && x < 81 && y > 39 && y < 67);
        case COND_FRAGILE_TOP_LEFT_CHECK:
            return x < 72 && y < 72;
        case COND_FRAGILE_TOP_LEFT_CHECK_INV:
            return !(x < 72 && y < 72);
        case COND_O1_FAIRY_CHECK:
            return o1_start_area_check(x, y) && x < 87 && y > 55;
        case COND_O1_START_AREA_CHECK:
            return o1_start_area_check(x, y);
        case COND_O1_START_AREA_CHECK_INV:
            return !o1_start_area_check(x, y);
        case COND_O3_TOP_AREA_CHECK:
            return x < 71 && y < 71;
        case COND_O3_TOP_AREA_CHECK_INV:
            return !(x < 71 && y < 71);
        case COND_SOLITARY2F_CORNER_CHECK:
            return x > 69 && y > 69;
        case COND_SOLITARY2F_CORNER_CHECK_INV:
            return !(x > 69 && y > 69);
        case COND_UNFORGIVEN2F_LAVA_CHECK:
            return (x > 59 && y > 74) ||
                   (x > 74 && y > 59) ||
                   (x > 89 && y > 44);
        case COND_UNFORGIVEN2F_LAVA_CHECK_INV:
            return !((x > 59 && y > 74) ||
                     (x > 74 && y > 59) ||
                     (x > 89 && y > 44));
        case COND_YUKARI_GAPS_CHECK:
            return 1;
        default:
            return 0;
    }
}

static int enemy_weight_at(const EnemyDef *enemy, int x, int y) {
    for (uint16_t i = 0; i < enemy->weight_count; i++) {
        const EnemyWeightDef *weight =
            &enemy_weights[enemy->weight_offset + i];
        if (eval_condition(weight->cond, x, y)) {
            return weight->value;
        }
    }
    return 0;
}

static void die(const char *message) {
    fprintf(stderr, "encounter_csv: %s\n", message);
    exit(1);
}

static void die_path(const char *message, const char *path) {
    fprintf(stderr, "encounter_csv: %s: %s\n", message, path);
    exit(1);
}

static void make_path(char *out, size_t out_size, const char *dir,
                      const char *name) {
    size_t len = strlen(dir);
    if (len > 0 && dir[len - 1] == '/') {
        snprintf(out, out_size, "%s%s", dir, name);
    } else {
        snprintf(out, out_size, "%s/%s", dir, name);
    }
}

static void parse_grid_line(const char *line, int values[GRID_DIM]) {
    const char *p = line;
    for (int col = 0; col < GRID_DIM; col++) {
        while (*p != '\0' &&
               (*p == ',' || isspace((unsigned char)*p))) {
            p++;
        }
        char *end = NULL;
        long value = strtol(p, &end, 10);
        if (end == p) {
            values[col] = 0;
        } else {
            values[col] = (int)value;
            p = end;
        }
    }
}

static void read_grid_row(FILE *file, const char *path,
                          int values[GRID_DIM]) {
    char line[4096];
    if (fgets(line, sizeof(line), file) == NULL) {
        die_path("unexpected end of file", path);
    }
    parse_grid_line(line, values);
}

/*
 * Load a floor grid following mapdraw/floor.py's Floor.init_grid / make_cell.
 * Icon/special tiles (treasures, stairs, warps, etc.) are rendering overlays
 * only; they must not override the raw map walkability, tile, or decorator
 * values used by encounter calculations.
 */
static void load_grid(const char *data_dir, const FloorDef *floor_def,
                      Cell grid[GRID_DIM][GRID_DIM]) {
    char name[64];
    char path[1024];
    unsigned char od[GRID_DIM * GRID_DIM];

    snprintf(name, sizeof(name), "%02d%02d_OD.txt",
             floor_def->stratum, floor_def->floor);
    make_path(path, sizeof(path), data_dir, name);
    FILE *od_file = fopen(path, "rb");
    if (od_file == NULL) {
        die_path("cannot open map file", path);
    }
    if (fread(od, 1, sizeof(od), od_file) != sizeof(od)) {
        fclose(od_file);
        die_path("short read in map file", path);
    }
    fclose(od_file);

    snprintf(name, sizeof(name), "%02d%02d_H.txt",
             floor_def->stratum, floor_def->floor);
    make_path(path, sizeof(path), data_dir, name);
    FILE *hidden_file = fopen(path, "r");
    if (hidden_file == NULL) {
        die_path("cannot open map file", path);
    }
    char hidden_path[1024];
    snprintf(hidden_path, sizeof(hidden_path), "%s", path);

    snprintf(name, sizeof(name), "%02d%02d_G.txt",
             floor_def->stratum, floor_def->floor);
    make_path(path, sizeof(path), data_dir, name);
    FILE *graphic_file = fopen(path, "r");
    if (graphic_file == NULL) {
        die_path("cannot open map file", path);
    }
    char graphic_path[1024];
    snprintf(graphic_path, sizeof(graphic_path), "%s", path);

    snprintf(name, sizeof(name), "%02d%02d_M.txt",
             floor_def->stratum, floor_def->floor);
    make_path(path, sizeof(path), data_dir, name);
    FILE *decorator_file = fopen(path, "r");
    if (decorator_file == NULL) {
        die_path("cannot open map file", path);
    }
    char decorator_path[1024];
    snprintf(decorator_path, sizeof(decorator_path), "%s", path);

    int hidden_vals[GRID_DIM];
    int graphic_vals[GRID_DIM];
    int decorator_vals[GRID_DIM];

    for (int row = 0; row < GRID_DIM; row++) {
        read_grid_row(hidden_file, hidden_path, hidden_vals);
        read_grid_row(graphic_file, graphic_path, graphic_vals);
        read_grid_row(decorator_file, decorator_path, decorator_vals);

        for (int col = 0; col < GRID_DIM; col++) {
            int od_value = od[row * GRID_DIM + col];
            int walkable = (od_value == 2);
            int visible = (od_value >= 1);
            int hidden = (hidden_vals[col] != 0);
            int graphic = graphic_vals[col];
            int decorator = decorator_vals[col];

            int exists = walkable || hidden || graphic != 0 ||
                         decorator != 0 ||
                         (floor_def->draw_walls && visible);

            Cell *cell = &grid[row][col];
            memset(cell, 0, sizeof(*cell));
            cell->exists = (uint8_t)(exists ? 1 : 0);
            if (!exists) {
                continue;
            }

            cell->walkable = (uint8_t)((walkable || hidden) ? 1 : 0);
            cell->tile = graphic;
            cell->decorator = decorator;
        }
    }

    fclose(hidden_file);
    fclose(graphic_file);
    fclose(decorator_file);
}

/*
 * Collect proximity spawn checks in the exact order used by
 * heatmap.proximity_spawn_probabilities.
 */
static int gather_checks(const FloorDef *floor_def,
                         Cell grid[GRID_DIM][GRID_DIM],
                         int row, int col, Check *out) {
    static const int offsets[MAX_VICINITY][3] = {
        {0, 0, 0},
        {0, 1, 1}, {0, -1, 1}, {1, 0, 1}, {-1, 0, 1},
        {0, 2, 2}, {0, -2, 2}, {2, 0, 2}, {-2, 0, 2},
        {1, 1, 2}, {-1, -1, 2}, {-1, 1, 2}, {1, -1, 2},
        {0, 3, 3}, {0, -3, 3}, {3, 0, 3}, {-3, 0, 3},
        {1, 2, 3}, {-1, -2, 3}, {2, 1, 3}, {-2, -1, 3},
        {-1, 2, 3}, {1, -2, 3}, {2, -1, 3}, {-2, 1, 3}
    };

    int count = 0;
    for (int i = 0; i < MAX_VICINITY; i++) {
        int dr = offsets[i][0];
        int dc = offsets[i][1];
        int dist = offsets[i][2];

        int rr = row + dr;
        int cc = col + dc;
        /* Python permits small negative indices; mirror that behavior. */
        if (rr < 0) {
            rr += GRID_DIM;
        }
        if (cc < 0) {
            cc += GRID_DIM;
        }
        if (rr < 0 || rr >= GRID_DIM || cc < 0 || cc >= GRID_DIM) {
            continue;
        }
        if (!grid[rr][cc].exists) {
            continue;
        }

        const Cell *cell = &grid[rr][cc];
        for (uint16_t pi = 0; pi < floor_def->proximity_count; pi++) {
            const ProximityDef *prox =
                &proximities_all[floor_def->proximity_offset + pi];
            int matches = (cell->tile == prox->graphic_id ||
                           cell->decorator == prox->graphic_id);
            if (matches && dist <= prox->max_dist) {
                double probability =
                    (double)prox->weight / (100.0 * (dist + 1));
                if (probability > 1.0) {
                    probability = 1.0;
                }
                out[count].enemy_idx = prox->enemy_idx;
                out[count].probability = probability;
                count++;
            }
        }
    }
    return count;
}

static void format_python_round(char *buffer, size_t buffer_size,
                                double value, int decimals) {
    snprintf(buffer, buffer_size, "%.*f", decimals, value);

    char *dot = strchr(buffer, '.');
    if (dot == NULL) {
        return;
    }
    char *end = buffer + strlen(buffer);
    while (end > dot + 2 && end[-1] == '0') {
        end--;
    }
    *end = '\0';
}

/*
 * Compute expected counts and at-least-one spawn probabilities for one tile.
 *
 * This is an optimized equivalent of heatmap.compute_odds's brute force:
 * for each possible enemy count n (1..5), process proximity checks in order
 * with a DP over the number of remaining slots r.  For each target enemy we
 * track total probability mass, probability mass where the enemy has not yet
 * spawned, and the probability-weighted expected count of that enemy.  Once
 * proximity checks are exhausted, the r remaining slots are filled from the
 * global enemy weight distribution; for each enemy the additional count is
 * r * w and the chance of at least one is 1 - (1 - w)^r.
 */
static int compute_cell(const FloorDef *floor_def,
                        Cell grid[GRID_DIM][GRID_DIM],
                        int row, int col,
                        const Check *checks, int check_count,
                        double *expected, double *spawn_probability,
                        uint8_t *ever_spawned) {
    (void)grid;
    int enemy_count = floor_def->enemy_count;
    int weights[MAX_ENEMIES];
    double normalized[MAX_ENEMIES];
    int weight_sum = 0;

    for (int i = 0; i < enemy_count; i++) {
        const EnemyDef *enemy =
            &enemies_all[floor_def->enemy_offset + i];
        weights[i] = enemy_weight_at(enemy, col, row);
        weight_sum += weights[i];
    }
    for (int i = 0; i < enemy_count; i++) {
        normalized[i] = weight_sum > 0
                            ? (double)weights[i] / (double)weight_sum
                            : 0.0;
        expected[i] = 0.0;
        spawn_probability[i] = 0.0;
        ever_spawned[i] = 0;
    }

    /* Break-item flags are all false in heatmap.py. */
    int lower = (floor_def->floor < 4) ? 1 : 2;
    int upper = floor_def->floor + 2;
    if (upper > MAX_SLOTS) {
        upper = MAX_SLOTS;
    }
    if (upper < lower) {
        return 0;
    }

    /*
     * Python leaves spawn_probability as int 0 (formatted "0%") only when the
     * enemy never appears in any brute-forced battle outcome, including
     * zero-probability outcomes from proximity branches.  Otherwise it is a
     * float and formats as "0.0%" when it rounds to zero.
     */
    uint8_t target_in_checks[MAX_ENEMIES] = {0};
    for (int ci = 0; ci < check_count; ci++) {
        int idx = checks[ci].enemy_idx;
        if (idx >= 0 && idx < enemy_count) {
            target_in_checks[idx] = 1;
        }
    }
    for (int i = 0; i < enemy_count; i++) {
        if (weight_sum > 0) {
            ever_spawned[i] =
                (uint8_t)((weights[i] > 0 || target_in_checks[i]) ? 1 : 0);
        } else {
            ever_spawned[i] = (uint8_t)(
                (check_count >= lower && target_in_checks[i]) ? 1 : 0);
        }
    }

    double count_probability = 1.0 / (double)(upper - lower + 1);

    for (int slots = lower; slots <= upper; slots++) {
        for (int target = 0; target < enemy_count; target++) {
            double total[MAX_SLOTS + 1] = {0.0};
            double no_target[MAX_SLOTS + 1] = {0.0};
            double expected_count[MAX_SLOTS + 1] = {0.0};

            total[slots] = 1.0;
            no_target[slots] = 1.0;

            for (int ci = 0; ci < check_count; ci++) {
                double probability = checks[ci].probability;
                double failure = 1.0 - probability;
                int is_target = (checks[ci].enemy_idx == target);

                double next_total[MAX_SLOTS + 1] = {0.0};
                double next_no_target[MAX_SLOTS + 1] = {0.0};
                double next_expected[MAX_SLOTS + 1] = {0.0};

                /* r == 0 absorbs: Python stops recursing immediately. */
                next_total[0] += total[0];
                next_no_target[0] += no_target[0];
                next_expected[0] += expected_count[0];

                for (int r = 1; r <= slots; r++) {
                    double t = total[r];
                    double nt = no_target[r];
                    double ec = expected_count[r];

                    next_total[r] += t * failure;
                    next_no_target[r] += nt * failure;
                    next_expected[r] += ec * failure;

                    next_total[r - 1] += t * probability;
                    if (is_target) {
                        next_expected[r - 1] += (ec + t) * probability;
                    } else {
                        next_no_target[r - 1] += nt * probability;
                        next_expected[r - 1] += ec * probability;
                    }
                }

                for (int r = 0; r <= slots; r++) {
                    total[r] = next_total[r];
                    no_target[r] = next_no_target[r];
                    expected_count[r] = next_expected[r];
                }
            }

            if (weight_sum == 0) {
                /* No global weights: outcomes with slots left are discarded. */
                expected[target] +=
                    count_probability * expected_count[0];
                spawn_probability[target] +=
                    count_probability * (total[0] - no_target[0]);
            } else {
                double w = normalized[target];
                double expected_add = 0.0;
                double spawn_add = 0.0;
                double no_spawn_power = 1.0; /* (1 - w)^r */
                double one_minus_w = 1.0 - w;

                for (int r = 0; r <= slots; r++) {
                    double t = total[r];
                    double nt = no_target[r];

                    expected_add +=
                        expected_count[r] + t * (double)r * w;
                    spawn_add +=
                        (t - nt) + nt * (1.0 - no_spawn_power);
                    no_spawn_power *= one_minus_w;
                }

                expected[target] += count_probability * expected_add;
                spawn_probability[target] +=
                    count_probability * spawn_add;
            }
        }
    }

    return weight_sum > 0 || check_count >= lower;
}

/*
 * Python's brute-force accumulation produces slightly different last-bit
 * results than the analytical DP.  That only matters when a value sits very
 * close to a decimal rounding midpoint.  Detect that case and reproduce
 * Python's exact outcome enumeration order for the cell.
 */
static int near_rounding_midpoint(double value) {
    double scaled = value * 10000.0;
    long long whole = (long long)scaled;
    double frac = scaled - (double)whole;
    double distance = frac >= 0.5 ? frac - 0.5 : 0.5 - frac;
    return distance < 1e-4;
}

typedef struct {
    int enemy_count;
    double normalized[MAX_ENEMIES];
    const Check *checks;
    int check_count;
    int spawned_counts[MAX_ENEMIES];
    int active[MAX_SLOTS + 1];
    int active_pos[MAX_ENEMIES];
    int active_len;
    double *expected;
    double *spawn_probability;
    uint8_t *ever_spawned;
    int has_battles;
} BruteForceState;

static void brute_spawn_add(BruteForceState *state, int idx) {
    if (state->spawned_counts[idx] == 0) {
        int pos = state->active_len++;
        state->active[pos] = idx;
        state->active_pos[idx] = pos;
    }
    state->spawned_counts[idx]++;
}

static void brute_spawn_remove(BruteForceState *state, int idx) {
    state->spawned_counts[idx]--;
    if (state->spawned_counts[idx] == 0) {
        int pos = state->active_pos[idx];
        int last = state->active[--state->active_len];
        state->active[pos] = last;
        state->active_pos[last] = pos;
    }
}

static void brute_force_outcomes(BruteForceState *state, int remaining,
                                 double base_probability, int check_index) {
    if (remaining == 0) {
        state->has_battles = 1;
        for (int k = 0; k < state->active_len; k++) {
            int i = state->active[k];
            int count = state->spawned_counts[i];
            state->expected[i] += (double)count * base_probability;
            state->spawn_probability[i] += base_probability;
            state->ever_spawned[i] = 1;
        }
        return;
    }

    if (check_index < state->check_count) {
        const Check *check = &state->checks[check_index];
        int idx = check->enemy_idx;
        int tracked = idx >= 0 && idx < state->enemy_count;
        if (tracked) {
            brute_spawn_add(state, idx);
        }
        brute_force_outcomes(
            state, remaining - 1,
            base_probability * check->probability,
            check_index + 1);
        if (tracked) {
            brute_spawn_remove(state, idx);
        }
        brute_force_outcomes(
            state, remaining,
            base_probability * (1.0 - check->probability),
            check_index + 1);
        return;
    }

    for (int i = 0; i < state->enemy_count; i++) {
        double probability = state->normalized[i];
        if (probability == 0.0) {
            continue;
        }
        brute_spawn_add(state, i);
        brute_force_outcomes(
            state, remaining - 1,
            base_probability * probability,
            check_index);
        brute_spawn_remove(state, i);
    }
}

typedef struct {
    uint64_t hash;
    int enemy_count;
    int check_count;
    Check *checks;
    int weights[MAX_ENEMIES];
    double expected[MAX_ENEMIES];
    double spawn_probability[MAX_ENEMIES];
    uint8_t ever_spawned[MAX_ENEMIES];
    int has_battles;
} BruteCacheEntry;

typedef struct {
    BruteCacheEntry *entries;
    size_t count;
    size_t capacity;
} BruteCache;

static uint64_t hash_bytes(uint64_t hash, const void *data, size_t size) {
    const unsigned char *bytes = (const unsigned char *)data;
    for (size_t i = 0; i < size; i++) {
        hash ^= bytes[i];
        hash *= 1099511628211ULL;
    }
    return hash;
}

static uint64_t brute_key_hash(int enemy_count, const int *weights,
                               const Check *checks, int check_count) {
    uint64_t hash = 1469598103934665603ULL;
    hash = hash_bytes(hash, &enemy_count, sizeof(enemy_count));
    hash = hash_bytes(hash, weights, (size_t)enemy_count * sizeof(int));
    hash = hash_bytes(hash, &check_count, sizeof(check_count));
    for (int i = 0; i < check_count; i++) {
        hash = hash_bytes(hash, &checks[i].enemy_idx,
                          sizeof(checks[i].enemy_idx));
        hash = hash_bytes(hash, &checks[i].probability,
                          sizeof(checks[i].probability));
    }
    return hash;
}

static int brute_checks_equal(const Check *a, const Check *b, int count) {
    for (int i = 0; i < count; i++) {
        if (a[i].enemy_idx != b[i].enemy_idx ||
            a[i].probability != b[i].probability) {
            return 0;
        }
    }
    return 1;
}

static int brute_cache_lookup(BruteCache *cache, int enemy_count,
                              const int *weights, const Check *checks,
                              int check_count, double *expected,
                              double *spawn_probability,
                              uint8_t *ever_spawned) {
    uint64_t hash = brute_key_hash(enemy_count, weights, checks, check_count);
    for (size_t e = 0; e < cache->count; e++) {
        BruteCacheEntry *entry = &cache->entries[e];
        if (entry->hash != hash ||
            entry->enemy_count != enemy_count ||
            entry->check_count != check_count ||
            memcmp(entry->weights, weights,
                   (size_t)enemy_count * sizeof(int)) != 0 ||
            !brute_checks_equal(entry->checks, checks, check_count)) {
            continue;
        }
        memcpy(expected, entry->expected,
               (size_t)enemy_count * sizeof(double));
        memcpy(spawn_probability, entry->spawn_probability,
               (size_t)enemy_count * sizeof(double));
        memcpy(ever_spawned, entry->ever_spawned,
               (size_t)enemy_count * sizeof(uint8_t));
        return entry->has_battles;
    }
    return -1;
}

static void brute_cache_store(BruteCache *cache, int enemy_count,
                              const int *weights, const Check *checks,
                              int check_count, const double *expected,
                              const double *spawn_probability,
                              const uint8_t *ever_spawned,
                              int has_battles) {
    if (cache->count == cache->capacity) {
        size_t new_capacity = cache->capacity == 0 ? 64 : cache->capacity * 2;
        BruteCacheEntry *grown =
            realloc(cache->entries, new_capacity * sizeof(*grown));
        if (grown == NULL) {
            die("out of memory");
        }
        cache->entries = grown;
        cache->capacity = new_capacity;
    }

    BruteCacheEntry *entry = &cache->entries[cache->count++];
    memset(entry, 0, sizeof(*entry));
    entry->hash = brute_key_hash(enemy_count, weights, checks, check_count);
    entry->enemy_count = enemy_count;
    entry->check_count = check_count;
    entry->checks = malloc((size_t)check_count * sizeof(Check));
    if (entry->checks == NULL) {
        die("out of memory");
    }
    memcpy(entry->checks, checks, (size_t)check_count * sizeof(Check));
    memcpy(entry->weights, weights, (size_t)enemy_count * sizeof(int));
    memcpy(entry->expected, expected, (size_t)enemy_count * sizeof(double));
    memcpy(entry->spawn_probability, spawn_probability,
           (size_t)enemy_count * sizeof(double));
    memcpy(entry->ever_spawned, ever_spawned,
           (size_t)enemy_count * sizeof(uint8_t));
    entry->has_battles = has_battles;
}

static int compute_cell_bruteforce(BruteCache *cache,
                                   const FloorDef *floor_def,
                                   int row, int col,
                                   const Check *checks, int check_count,
                                   double *expected,
                                   double *spawn_probability,
                                   uint8_t *ever_spawned) {
    int enemy_count = floor_def->enemy_count;
    int weights[MAX_ENEMIES];
    int weight_sum = 0;

    for (int i = 0; i < enemy_count; i++) {
        const EnemyDef *enemy =
            &enemies_all[floor_def->enemy_offset + i];
        weights[i] = enemy_weight_at(enemy, col, row);
        weight_sum += weights[i];
    }

    int cached = brute_cache_lookup(
        cache, enemy_count, weights, checks, check_count,
        expected, spawn_probability, ever_spawned);
    if (cached >= 0) {
        return cached;
    }

    BruteForceState state;
    memset(&state, 0, sizeof(state));
    state.enemy_count = enemy_count;
    state.checks = checks;
    state.check_count = check_count;
    state.expected = expected;
    state.spawn_probability = spawn_probability;
    state.ever_spawned = ever_spawned;

    for (int i = 0; i < enemy_count; i++) {
        expected[i] = 0.0;
        spawn_probability[i] = 0.0;
        ever_spawned[i] = 0;
        state.normalized[i] = weight_sum > 0
                                  ? (double)weights[i] / (double)weight_sum
                                  : 0.0;
    }

    int lower = (floor_def->floor < 4) ? 1 : 2;
    int upper = floor_def->floor + 2;
    if (upper > MAX_SLOTS) {
        upper = MAX_SLOTS;
    }
    if (upper < lower) {
        return 0;
    }

    double count_probability = 1.0 / (double)(upper - lower + 1);
    for (int slots = lower; slots <= upper; slots++) {
        brute_force_outcomes(&state, slots, count_probability, 0);
    }

    brute_cache_store(cache, enemy_count, weights, checks, check_count,
                      expected, spawn_probability, ever_spawned,
                      state.has_battles);
    return state.has_battles;
}

static char *normalize_floor_id(const char *id) {
    size_t len = strlen(id);
    char *out = malloc(len + 1);
    if (out == NULL) {
        die("out of memory");
    }
    size_t j = 0;
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)id[i];
        if (c == '_' || c == '-' || isspace(c)) {
            continue;
        }
        out[j++] = (char)tolower(c);
    }
    out[j] = '\0';
    return out;
}

static const FloorDef *find_floor(const char *wanted) {
    char *needle = normalize_floor_id(wanted);
    const FloorDef *result = NULL;
    size_t floor_count = sizeof(floors) / sizeof(floors[0]);
    for (size_t i = 0; i < floor_count; i++) {
        char *candidate = normalize_floor_id(floors[i].id);
        if (strcmp(needle, candidate) == 0) {
            result = &floors[i];
            free(candidate);
            break;
        }
        free(candidate);
    }
    free(needle);
    return result;
}

static void list_floors(void) {
    size_t floor_count = sizeof(floors) / sizeof(floors[0]);
    for (size_t i = 0; i < floor_count; i++) {
        printf("%s\n", floors[i].id);
    }
}

static void print_usage(FILE *out, const char *program) {
    fprintf(out,
            "Usage: %s [OPTIONS]\n"
            "\n"
            "Generate encounter_expected_f.csv and encounter_probability_f.csv\n"
            "for a dungeon floor without running the Python/image pipeline.\n"
            "\n"
            "Options:\n"
            "  -f, --floor NAME     Floor id (default: anguish_3f)\n"
            "  -d, --data-dir DIR   Directory with map data files (default: data)\n"
            "  -o, --out-dir DIR    Directory for CSV output (default: .)\n"
            "      --list           List supported floor ids and exit\n"
            "  -h, --help           Show this help and exit\n",
            program);
}

int main(int argc, char **argv) {
    const char *floor_id = "anguish_3f";
    const char *data_dir = "data";
    const char *out_dir = ".";

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0) {
            print_usage(stdout, argv[0]);
            return 0;
        } else if (strcmp(arg, "--list") == 0) {
            list_floors();
            return 0;
        } else if (strcmp(arg, "-f") == 0 ||
                   strcmp(arg, "--floor") == 0) {
            if (++i >= argc) {
                die("missing argument for --floor");
            }
            floor_id = argv[i];
        } else if (strcmp(arg, "-d") == 0 ||
                   strcmp(arg, "--data-dir") == 0) {
            if (++i >= argc) {
                die("missing argument for --data-dir");
            }
            data_dir = argv[i];
        } else if (strcmp(arg, "-o") == 0 ||
                   strcmp(arg, "--out-dir") == 0) {
            if (++i >= argc) {
                die("missing argument for --out-dir");
            }
            out_dir = argv[i];
        } else {
            fprintf(stderr, "encounter_csv: unknown option: %s\n", arg);
            print_usage(stderr, argv[0]);
            return 1;
        }
    }

    const FloorDef *floor_def = find_floor(floor_id);
    if (floor_def == NULL) {
        fprintf(stderr, "encounter_csv: unknown floor: %s\n", floor_id);
        fprintf(stderr, "Use --list to see supported floors.\n");
        return 1;
    }

    static Cell grid[GRID_DIM][GRID_DIM];
    load_grid(data_dir, floor_def, grid);

    char expected_name[256];
    char probability_name[256];
    char expected_path[1024];
    char probability_path[1024];
    snprintf(expected_name, sizeof(expected_name),
             "encounter_expected_f.csv");
    snprintf(probability_name, sizeof(probability_name),
             "encounter_probability_f.csv");
    make_path(expected_path, sizeof(expected_path), out_dir,
              expected_name);
    make_path(probability_path, sizeof(probability_path), out_dir,
              probability_name);

    FILE *expected_file = fopen(expected_path, "w");
    if (expected_file == NULL) {
        die_path("cannot open output file", expected_path);
    }
    FILE *probability_file = fopen(probability_path, "w");
    if (probability_file == NULL) {
        fclose(expected_file);
        die_path("cannot open output file", probability_path);
    }

    fputs("X,Y", expected_file);
    fputs("X,Y", probability_file);
    for (int i = 0; i < floor_def->enemy_count; i++) {
        const char *name =
            enemies_all[floor_def->enemy_offset + i].name;
        fputc(',', expected_file);
        fputs(name, expected_file);
        fputc(',', probability_file);
        fputs(name, probability_file);
    }
    fputc('\n', expected_file);
    fputc('\n', probability_file);

    size_t checks_capacity =
        (size_t)MAX_VICINITY * (size_t)floor_def->proximity_count;
    if (checks_capacity == 0) {
        checks_capacity = 1;
    }
    Check *checks = malloc(checks_capacity * sizeof(*checks));
    if (checks == NULL) {
        die("out of memory");
    }

    BruteCache brute_cache = {0};
    double expected[MAX_ENEMIES];
    double spawn_probability[MAX_ENEMIES];
    uint8_t ever_spawned[MAX_ENEMIES];
    char buffer[64];

    for (int row = 2; row < GRID_DIM - 2; row++) {
        for (int col = 2; col < GRID_DIM - 2; col++) {
            Cell *cell = &grid[row][col];
            if (!cell->exists || !cell->walkable) {
                continue;
            }

            int check_count =
                gather_checks(floor_def, grid, row, col, checks);
            int has_battles =
                compute_cell(floor_def, grid, row, col, checks, check_count,
                             expected, spawn_probability, ever_spawned);
            for (int i = 0; i < floor_def->enemy_count; i++) {
                if (near_rounding_midpoint(expected[i]) ||
                    near_rounding_midpoint(spawn_probability[i])) {
                    has_battles = compute_cell_bruteforce(
                        &brute_cache, floor_def, row, col,
                        checks, check_count,
                        expected, spawn_probability, ever_spawned);
                    break;
                }
            }

            fprintf(expected_file, "%d,%d", col, row);
            for (int i = 0; i < floor_def->enemy_count; i++) {
                fputc(',', expected_file);
                if (!has_battles) {
                    fputs("0", expected_file);
                } else {
                    format_python_round(buffer, sizeof(buffer),
                                        expected[i], 4);
                    fputs(buffer, expected_file);
                }
            }
            fputc('\n', expected_file);

            fprintf(probability_file, "%d,%d", col, row);
            for (int i = 0; i < floor_def->enemy_count; i++) {
                fputc(',', probability_file);
                if (spawn_probability[i] == 0.0 && !ever_spawned[i]) {
                    fputs("0%", probability_file);
                } else {
                    format_python_round(buffer, sizeof(buffer),
                                        spawn_probability[i] * 100.0, 2);
                    fputs(buffer, probability_file);
                    fputc('%', probability_file);
                }
            }
            fputc('\n', probability_file);
        }
    }

    for (size_t i = 0; i < brute_cache.count; i++) {
        free(brute_cache.entries[i].checks);
    }
    free(brute_cache.entries);
    free(checks);
    if (fclose(expected_file) != 0) {
        die_path("error writing output file", expected_path);
    }
    if (fclose(probability_file) != 0) {
        die_path("error writing output file", probability_path);
    }
    return 0;
}
