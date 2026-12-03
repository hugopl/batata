/* bt-geometry.c
 *
 * SPDX-License-Identifier: MIT
 */
#include "bt-geometry.h"

BtOrientation
bt_direction_get_orientation (BtDirection direction)
{
  switch (direction)
    {
    case BT_DIRECTION_RIGHT:
    case BT_DIRECTION_LEFT:
      return BT_ORIENTATION_HORIZONTAL;
    case BT_DIRECTION_TOP:
    case BT_DIRECTION_BOTTOM:
    default:
      return BT_ORIENTATION_VERTICAL;
    }
}

bool
bt_direction_is_forward (BtDirection direction)
{
  return direction == BT_DIRECTION_RIGHT || direction == BT_DIRECTION_BOTTOM;
}

const char *
bt_direction_to_string (BtDirection direction)
{
  switch (direction)
    {
    case BT_DIRECTION_RIGHT:
      return "right";
    case BT_DIRECTION_LEFT:
      return "left";
    case BT_DIRECTION_TOP:
      return "top";
    case BT_DIRECTION_BOTTOM:
      return "bottom";
    default:
      return "?";
    }
}

const char *
bt_orientation_to_string (BtOrientation orientation)
{
  return orientation == BT_ORIENTATION_HORIZONTAL ? "Horizontal" : "Vertical";
}

static int
lerp (int from, int to, double t)
{
  return from + (int) ((to - from) * t);
}

BtRect
bt_rect_interpolate (BtRect from,
                     BtRect to,
                     double t)
{
  BtRect rect = {
    lerp (from.x, to.x, t),
    lerp (from.y, to.y, t),
    lerp (from.width, to.width, t),
    lerp (from.height, to.height, t),
  };
  return rect;
}

bool
bt_rect_equal (BtRect a,
               BtRect b)
{
  return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}
