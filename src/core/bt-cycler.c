/* bt-cycler.c
 *
 * SPDX-License-Identifier: MIT
 */
#include "bt-cycler.h"

int
bt_cycler_rotate (BtCycler *cycler,
                  unsigned n_items,
                  bool reverse)
{
  unsigned max_pos;

  if (n_items == 0)
    return -1;

  max_pos = n_items - 1;
  if (!cycler->active)
    {
      cycler->active = true;
      cycler->position = n_items > 1 ? 1 : 0;
    }
  else if (cycler->position > max_pos)
    {
      cycler->position = 0;
    }
  else if (reverse)
    {
      cycler->position = cycler->position == 0 ? max_pos : cycler->position - 1;
    }
  else
    {
      cycler->position = cycler->position == max_pos ? 0 : cycler->position + 1;
    }
  return (int) cycler->position;
}

int
bt_cycler_stop (BtCycler *cycler)
{
  if (!cycler->active)
    return -1;

  cycler->active = false;
  return (int) cycler->position;
}
