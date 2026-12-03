/* bt-tiling.h - Toolkit independent tiling model.
 *
 * Part of the Batata portable core: plain C11, no GLib/GTK dependencies.
 *
 * A BtTiling holds the arrangement of the items (terminals) of a tab. Items are grouped in stacks, only the top
 * item of each stack is visible. Stacks are the leaves of a tree where inner nodes split the space horizontally
 * or vertically. Stacks are also kept in a most-recently-used chain starting at the current stack, used to
 * cycle between items in MRU order.
 *
 * The model knows nothing about widgets: each item carries an opaque `user_data` pointer that the frontend uses
 * to map it to its own view, and the frontend is expected to mirror the item state (visible, selected,
 * maximized, stack size and color) on its views after each operation.
 *
 * Operations that change the layout may keep overlapped items visible so the frontend can animate the
 * transition, call bt_tiling_settle() once the animation is done (or right away if not animating).
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <stdbool.h>

#include "bt-geometry.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Number of distinct colors assigned to stacks, see bt_tile_item_get_color(). */
#define BT_TILING_N_COLORS 9

typedef struct _BtTiling   BtTiling;
typedef struct _BtTileItem BtTileItem;

typedef void (*BtTilingItemFunc)     (BtTileItem *item, void *data);
typedef void (*BtTilingAllocateFunc) (BtTileItem *item, BtRect rect, void *data);

BtTiling   *bt_tiling_new                (void);
/* Frees the model and all its items, user data isn't touched. */
void        bt_tiling_free               (BtTiling *tiling);

bool        bt_tiling_is_empty           (const BtTiling *tiling);
unsigned    bt_tiling_get_n_items        (const BtTiling *tiling);
/* Items in MRU order: stacks from the current one, top to bottom inside each stack. */
BtTileItem *bt_tiling_get_nth_item       (const BtTiling *tiling, unsigned position);
void        bt_tiling_foreach_item       (const BtTiling *tiling, BtTilingItemFunc func, void *data);
/* The top item of the current stack. */
BtTileItem *bt_tiling_get_current_item   (const BtTiling *tiling);
bool        bt_tiling_get_maximized      (const BtTiling *tiling);

/* Pushes a new item on top of the current stack and returns it. */
BtTileItem *bt_tiling_add_item           (BtTiling *tiling, void *user_data);
/* Removes the current item, returning its user data. Check bt_tiling_is_empty() after it. */
void       *bt_tiling_remove_current_item (BtTiling *tiling);
/* Removes any item, returning its user data. */
void       *bt_tiling_remove_item        (BtTiling *tiling, BtTileItem *item);

/* Moves the focus to the stack in that direction, false if there's none. */
bool        bt_tiling_focus              (BtTiling *tiling, BtDirection direction);
/* Moves the current item to the stack in that direction, splitting the current stack if it has more than one
 * item. Returns false if nothing was done. */
bool        bt_tiling_move               (BtTiling *tiling, BtDirection direction);
/* Returns false if it can't be (un)maximized, i.e. there's a single stack. */
bool        bt_tiling_set_maximized      (BtTiling *tiling, bool maximized);
/* Brings @item to the top of its stack and makes that stack the current one. */
void        bt_tiling_set_current_item   (BtTiling *tiling, BtTileItem *item);
/* Makes the stack containing @item the current one, e.g. when the frontend focus changes. */
void        bt_tiling_set_current_stack  (BtTiling *tiling, BtTileItem *item);
/* Shows @item in its stack without changing the model, used to preview items while cycling them. */
void        bt_tiling_preview_item       (BtTiling *tiling, BtTileItem *item);
/* Hides overlapped items, to be called after the layout change animation. */
void        bt_tiling_settle             (BtTiling *tiling);

/* Computes the geometry of all items, overlapped items share the rectangle of their stack top. */
void        bt_tiling_allocate           (const BtTiling *tiling,
                                          int width,
                                          int height,
                                          BtTilingAllocateFunc func,
                                          void *data);

/* Debug helpers, the returned strings must be freed with free(). */
char       *bt_tiling_dump_list          (const BtTiling *tiling);
char       *bt_tiling_dump_tree          (const BtTiling *tiling, int width, int height);
/* Describes stacks where the visible items don't match the stack top, NULL if all is fine. */
char       *bt_tiling_check_visibility   (const BtTiling *tiling);

void       *bt_tile_item_get_user_data   (const BtTileItem *item);
unsigned    bt_tile_item_get_id          (const BtTileItem *item);
bool        bt_tile_item_get_visible     (const BtTileItem *item);
bool        bt_tile_item_get_selected    (const BtTileItem *item);
bool        bt_tile_item_get_maximized   (const BtTileItem *item);
unsigned    bt_tile_item_get_stack_size  (const BtTileItem *item);
/* Color index of the item stack, in the [0, BT_TILING_N_COLORS) range. */
unsigned    bt_tile_item_get_color       (const BtTileItem *item);

#ifdef __cplusplus
}
#endif
