/* bt-cycler.h - Ctrl+Tab style cycling over a list of items.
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

typedef struct {
  bool     active;
  unsigned position;
} BtCycler;

#define BT_CYCLER_INIT { false, 0 }

/* Starts cycling (selecting the second item, i.e. the previous one in MRU order) or moves to the next/previous
 * item. Returns the selected position, or -1 if there are no items. */
int  bt_cycler_rotate (BtCycler *cycler, unsigned n_items, bool reverse);
/* Stops cycling, returning the selected position or -1 if it wasn't cycling. */
int  bt_cycler_stop   (BtCycler *cycler);

#ifdef __cplusplus
}
#endif
