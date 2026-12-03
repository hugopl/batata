/* bt-geometry.h - Directions, orientations and rectangles.
 *
 * Part of the Batata portable core: plain C11, no GLib/GTK dependencies.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
  BT_ORIENTATION_HORIZONTAL,
  BT_ORIENTATION_VERTICAL,
} BtOrientation;

typedef enum {
  BT_DIRECTION_RIGHT,
  BT_DIRECTION_LEFT,
  BT_DIRECTION_TOP,
  BT_DIRECTION_BOTTOM,
} BtDirection;

typedef struct {
  int x;
  int y;
  int width;
  int height;
} BtRect;

BtOrientation bt_direction_get_orientation (BtDirection direction);

/* TRUE for right and bottom, i.e. directions that increase the coordinates. */
bool          bt_direction_is_forward      (BtDirection direction);

const char   *bt_direction_to_string       (BtDirection direction);
const char   *bt_orientation_to_string     (BtOrientation orientation);

/* Linear interpolation between @from (t = 0.0) and @to (t = 1.0). */
BtRect        bt_rect_interpolate          (BtRect from,
                                            BtRect to,
                                            double t);

bool          bt_rect_equal                (BtRect a,
                                            BtRect b);

#ifdef __cplusplus
}
#endif
