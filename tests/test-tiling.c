/* test-tiling.c - Tests for the tiling model, ported from the Crystal specs.
 *
 * SPDX-License-Identifier: MIT
 */
#include "bt-test.h"

#include "bt-cycler.h"
#include "bt-tiling.h"

#define W 1920
#define H 1080

#define LEFT   BT_DIRECTION_LEFT
#define RIGHT  BT_DIRECTION_RIGHT
#define TOP    BT_DIRECTION_TOP
#define BOTTOM BT_DIRECTION_BOTTOM

/* Animations are disabled on tests, so the layout settles right after each layout change. */

static BtTileItem *
add (BtTiling *tiling)
{
  BtTileItem *item = bt_tiling_add_item (tiling, NULL);

  bt_tiling_settle (tiling);
  return item;
}

static void
add_n (BtTiling *tiling,
       int n)
{
  for (int i = 0; i < n; i++)
    add (tiling);
}

static bool
move (BtTiling *tiling,
      BtDirection direction)
{
  bool moved = bt_tiling_move (tiling, direction);

  bt_tiling_settle (tiling);
  return moved;
}

static void
remove_current (BtTiling *tiling)
{
  bt_tiling_remove_current_item (tiling);
  bt_tiling_settle (tiling);
}

#define focus(tiling, direction) bt_tiling_focus (tiling, direction)
#define list(tiling)             bt_tiling_dump_list (tiling)
#define tree(tiling)             bt_tiling_dump_tree (tiling, W, H)

static char *
nth_name (BtTiling *tiling,
          unsigned n)
{
  BtTileItem *item = bt_tiling_get_nth_item (tiling, n);
  char *name = malloc (32);

  snprintf (name, 32, "Item%u", item ? bt_tile_item_get_id (item) : 0);
  return name;
}

static void
test_can_be_empty (void)
{
  BtTiling *tiling = bt_tiling_new ();

  BT_ASSERT (bt_tiling_is_empty (tiling));
  BT_ASSERT (bt_tiling_get_nth_item (tiling, 0) == NULL);
  BT_ASSERT_STR (tree (tiling), "∅");
  BT_ASSERT_STR (list (tiling), "∅");
  bt_tiling_free (tiling);
}

static void
test_can_iterate_over_items (void)
{
  BtTiling *tiling = bt_tiling_new ();

  add_n (tiling, 4);
  BT_ASSERT_STR (list (tiling), "LeafNode1 {Item4,Item3,Item2,Item1,}➜Nil");
  move (tiling, RIGHT);
  BT_ASSERT_STR (list (tiling), "LeafNode2 {Item4,}➜LeafNode1 {Item3,Item2,Item1,}➜Nil");
  focus (tiling, LEFT);
  BT_ASSERT_STR (list (tiling), "LeafNode1 {Item3,Item2,Item1,}➜LeafNode2 {Item4,}➜Nil");
  move (tiling, TOP);
  BT_ASSERT_STR (list (tiling), "LeafNode3 {Item3,}➜LeafNode1 {Item2,Item1,}➜LeafNode2 {Item4,}➜Nil");
  BT_ASSERT (bt_tiling_get_n_items (tiling) == 4);
  bt_tiling_free (tiling);
}

static void
test_tracks_number_of_items (void)
{
  BtTiling *tiling = bt_tiling_new ();

  BT_ASSERT (bt_tiling_get_n_items (tiling) == 0);
  add_n (tiling, 2);
  BT_ASSERT_STR (list (tiling), "LeafNode1 {Item2,Item1,}➜Nil");
  BT_ASSERT (bt_tiling_get_n_items (tiling) == 2);

  move (tiling, TOP);
  BT_ASSERT_STR (list (tiling), "LeafNode2 {Item2,}➜LeafNode1 {Item1,}➜Nil");
  BT_ASSERT (bt_tiling_get_n_items (tiling) == 2);

  remove_current (tiling);
  BT_ASSERT_STR (list (tiling), "LeafNode1 {Item1,}➜Nil");
  BT_ASSERT (bt_tiling_get_n_items (tiling) == 1);

  remove_current (tiling);
  BT_ASSERT_STR (list (tiling), "∅");
  BT_ASSERT (bt_tiling_get_n_items (tiling) == 0);
  bt_tiling_free (tiling);
}

static void
test_stores_an_ordered_list_of_items (void)
{
  BtTiling *tiling = bt_tiling_new ();

  add_n (tiling, 2);
  BT_ASSERT_STR (list (tiling), "LeafNode1 {Item2,Item1,}➜Nil");
  move (tiling, LEFT);
  BT_ASSERT_STR (list (tiling), "LeafNode2 {Item2,}➜LeafNode1 {Item1,}➜Nil");
  bt_tiling_free (tiling);
}

static void
test_cleans_next_node_reference (void)
{
  BtTiling *tiling = bt_tiling_new ();

  add_n (tiling, 2);
  move (tiling, LEFT);
  move (tiling, RIGHT);
  BT_ASSERT_STR (list (tiling), "LeafNode1 {Item2,Item1,}➜Nil");
  bt_tiling_free (tiling);
}

static void
test_can_fetch_items_by_index (void)
{
  BtTiling *tiling = bt_tiling_new ();

  add_n (tiling, 4);
  BT_ASSERT_STR (list (tiling), "LeafNode1 {Item4,Item3,Item2,Item1,}➜Nil");
  move (tiling, LEFT);
  BT_ASSERT_STR (list (tiling), "LeafNode2 {Item4,}➜LeafNode1 {Item3,Item2,Item1,}➜Nil");
  focus (tiling, RIGHT);
  BT_ASSERT_STR (list (tiling), "LeafNode1 {Item3,Item2,Item1,}➜LeafNode2 {Item4,}➜Nil");
  move (tiling, TOP);
  BT_ASSERT_STR (list (tiling), "LeafNode3 {Item3,}➜LeafNode1 {Item2,Item1,}➜LeafNode2 {Item4,}➜Nil");
  BT_ASSERT_STR (nth_name (tiling, 0), "Item3");
  BT_ASSERT_STR (nth_name (tiling, 1), "Item2");
  BT_ASSERT_STR (nth_name (tiling, 2), "Item1");
  BT_ASSERT_STR (nth_name (tiling, 3), "Item4");

  focus (tiling, BOTTOM);
  BT_ASSERT_STR (list (tiling), "LeafNode1 {Item2,Item1,}➜LeafNode3 {Item3,}➜LeafNode2 {Item4,}➜Nil");
  move (tiling, LEFT);
  BT_ASSERT_STR (list (tiling),
                 "LeafNode4 {Item2,}➜LeafNode1 {Item1,}➜LeafNode3 {Item3,}➜LeafNode2 {Item4,}➜Nil");
  BT_ASSERT_STR (nth_name (tiling, 0), "Item2");
  BT_ASSERT_STR (nth_name (tiling, 1), "Item1");
  BT_ASSERT_STR (nth_name (tiling, 2), "Item3");
  BT_ASSERT_STR (nth_name (tiling, 3), "Item4");
  BT_ASSERT (bt_tiling_get_nth_item (tiling, 4) == NULL);
  bt_tiling_free (tiling);
}

static void
test_has_a_stack_of_items (void)
{
  BtTiling *tiling = bt_tiling_new ();

  add_n (tiling, 1);
  BT_ASSERT (!bt_tiling_is_empty (tiling));
  BT_ASSERT_STR (tree (tiling),
                 "---\n"
                 "Horizontal:\n"
                 "- LeafNode1:\n"
                 "  - =Item1  [0,0 1920x1080]");
  BT_ASSERT_STR (list (tiling), "LeafNode1 {Item1,}➜Nil");

  add_n (tiling, 2);
  BT_ASSERT_STR (tree (tiling),
                 "---\n"
                 "Horizontal:\n"
                 "- LeafNode1:\n"
                 "  - =Item3  [0,0 1920x1080]\n"
                 "  - Item2\n"
                 "  - Item1");
  BT_ASSERT_STR (list (tiling), "LeafNode1 {Item3,Item2,Item1,}➜Nil");
  bt_tiling_free (tiling);
}

static void
test_can_move_stacks_to_top_and_unite_back (void)
{
  BtTiling *tiling = bt_tiling_new ();

  add_n (tiling, 2);
  move (tiling, TOP);
  BT_ASSERT_STR (tree (tiling),
                 "---\n"
                 "Vertical:\n"
                 "- LeafNode2:\n"
                 "  - =Item2  [0,0 1920x540]\n"
                 "- LeafNode1:\n"
                 "  - Item1  [0,540 1920x540]");
  BT_ASSERT_STR (list (tiling), "LeafNode2 {Item2,}➜LeafNode1 {Item1,}➜Nil");
  move (tiling, BOTTOM);
  BT_ASSERT_STR (tree (tiling),
                 "---\n"
                 "Vertical:\n"
                 "- LeafNode1:\n"
                 "  - =Item2  [0,0 1920x1080]\n"
                 "  - Item1");
  BT_ASSERT_STR (list (tiling), "LeafNode1 {Item2,Item1,}➜Nil");
  bt_tiling_free (tiling);
}

static void
test_can_move_stacks_to_bottom_and_unite_back (void)
{
  BtTiling *tiling = bt_tiling_new ();

  add_n (tiling, 2);
  move (tiling, BOTTOM);
  BT_ASSERT_STR (tree (tiling),
                 "---\n"
                 "Vertical:\n"
                 "- LeafNode1:\n"
                 "  - Item1  [0,0 1920x540]\n"
                 "- LeafNode2:\n"
                 "  - =Item2  [0,540 1920x540]");
  BT_ASSERT_STR (list (tiling), "LeafNode2 {Item2,}➜LeafNode1 {Item1,}➜Nil");
  move (tiling, TOP);
  BT_ASSERT_STR (tree (tiling),
                 "---\n"
                 "Vertical:\n"
                 "- LeafNode1:\n"
                 "  - =Item2  [0,0 1920x1080]\n"
                 "  - Item1");
  BT_ASSERT_STR (list (tiling), "LeafNode1 {Item2,Item1,}➜Nil");
  bt_tiling_free (tiling);
}

static void
test_can_move_stacks_to_left_and_unite_back (void)
{
  BtTiling *tiling = bt_tiling_new ();

  add_n (tiling, 2);
  move (tiling, LEFT);
  BT_ASSERT_STR (tree (tiling),
                 "---\n"
                 "Horizontal:\n"
                 "- LeafNode2:\n"
                 "  - =Item2  [0,0 960x1080]\n"
                 "- LeafNode1:\n"
                 "  - Item1  [960,0 960x1080]");
  BT_ASSERT_STR (list (tiling), "LeafNode2 {Item2,}➜LeafNode1 {Item1,}➜Nil");
  move (tiling, RIGHT);
  BT_ASSERT_STR (tree (tiling),
                 "---\n"
                 "Horizontal:\n"
                 "- LeafNode1:\n"
                 "  - =Item2  [0,0 1920x1080]\n"
                 "  - Item1");
  BT_ASSERT_STR (list (tiling), "LeafNode1 {Item2,Item1,}➜Nil");
  bt_tiling_free (tiling);
}

static void
test_can_move_stacks_to_right_and_unite_back (void)
{
  BtTiling *tiling = bt_tiling_new ();

  add_n (tiling, 2);
  move (tiling, RIGHT);
  BT_ASSERT_STR (tree (tiling),
                 "---\n"
                 "Horizontal:\n"
                 "- LeafNode1:\n"
                 "  - Item1  [0,0 960x1080]\n"
                 "- LeafNode2:\n"
                 "  - =Item2  [960,0 960x1080]");
  BT_ASSERT_STR (list (tiling), "LeafNode2 {Item2,}➜LeafNode1 {Item1,}➜Nil");
  move (tiling, LEFT);
  BT_ASSERT_STR (tree (tiling),
                 "---\n"
                 "Horizontal:\n"
                 "- LeafNode1:\n"
                 "  - =Item2  [0,0 1920x1080]\n"
                 "  - Item1");
  BT_ASSERT_STR (list (tiling), "LeafNode1 {Item2,Item1,}➜Nil");
  bt_tiling_free (tiling);
}

static void
test_can_split_in_3_columns_then_split_middle_column_in_2_rows (void)
{
  BtTiling *tiling = bt_tiling_new ();

  add_n (tiling, 4);
  move (tiling, RIGHT);
  focus (tiling, LEFT);
  move (tiling, LEFT);
  focus (tiling, RIGHT);
  move (tiling, BOTTOM);
  BT_ASSERT_STR (tree (tiling),
                 "---\n"
                 "Horizontal:\n"
                 "- LeafNode3:\n"
                 "  - Item3  [0,0 640x1080]\n"
                 "- Vertical:\n"
                 "  - LeafNode1:\n"
                 "    - Item1  [640,0 640x540]\n"
                 "  - LeafNode4:\n"
                 "    - =Item2  [640,540 640x540]\n"
                 "- LeafNode2:\n"
                 "  - Item4  [1280,0 640x1080]");
  bt_tiling_free (tiling);
}

static void
test_can_split_in_3_columns_then_split_middle_column_in_2_rows_2 (void)
{
  BtTiling *tiling = bt_tiling_new ();

  add_n (tiling, 4);
  move (tiling, RIGHT);
  focus (tiling, LEFT);
  move (tiling, LEFT);
  focus (tiling, RIGHT);
  move (tiling, TOP);
  BT_ASSERT_STR (tree (tiling),
                 "---\n"
                 "Horizontal:\n"
                 "- LeafNode3:\n"
                 "  - Item3  [0,0 640x1080]\n"
                 "- Vertical:\n"
                 "  - LeafNode4:\n"
                 "    - =Item2  [640,0 640x540]\n"
                 "  - LeafNode1:\n"
                 "    - Item1  [640,540 640x540]\n"
                 "- LeafNode2:\n"
                 "  - Item4  [1280,0 640x1080]");
  BT_ASSERT_STR (list (tiling),
                 "LeafNode4 {Item2,}➜LeafNode1 {Item1,}➜LeafNode3 {Item3,}➜LeafNode2 {Item4,}➜Nil");
  bt_tiling_free (tiling);
}

static void
test_does_nothing_if_cant_move (void)
{
  BtTiling *tiling = bt_tiling_new ();
  BtDirection directions[] = { TOP, RIGHT, LEFT };

  add_n (tiling, 2);
  move (tiling, TOP);
  BT_ASSERT_STR (list (tiling), "LeafNode2 {Item2,}➜LeafNode1 {Item1,}➜Nil");

  for (size_t i = 0; i < 3; i++)
    {
      BT_ASSERT (!move (tiling, directions[i]));
      BT_ASSERT_STR (tree (tiling),
                     "---\n"
                     "Vertical:\n"
                     "- LeafNode2:\n"
                     "  - =Item2  [0,0 1920x540]\n"
                     "- LeafNode1:\n"
                     "  - Item1  [0,540 1920x540]");
      BT_ASSERT_STR (list (tiling), "LeafNode2 {Item2,}➜LeafNode1 {Item1,}➜Nil");
    }
  bt_tiling_free (tiling);
}

static void
test_can_do_complex_split (void)
{
  BtTiling *tiling = bt_tiling_new ();

  add_n (tiling, 4);
  move (tiling, LEFT);
  focus (tiling, RIGHT);
  move (tiling, TOP);
  focus (tiling, BOTTOM);
  move (tiling, LEFT);
  BT_ASSERT_STR (tree (tiling),
                 "---\n"
                 "Horizontal:\n"
                 "- LeafNode2:\n"
                 "  - Item4  [0,0 960x1080]\n"
                 "- Vertical:\n"
                 "  - LeafNode3:\n"
                 "    - Item3  [960,0 960x540]\n"
                 "  - Horizontal:\n"
                 "    - LeafNode4:\n"
                 "      - =Item2  [960,540 480x540]\n"
                 "    - LeafNode1:\n"
                 "      - Item1  [1440,540 480x540]");
  BT_ASSERT_STR (list (tiling),
                 "LeafNode4 {Item2,}➜LeafNode1 {Item1,}➜LeafNode3 {Item3,}➜LeafNode2 {Item4,}➜Nil");

  move (tiling, LEFT);
  BT_ASSERT_STR (tree (tiling),
                 "---\n"
                 "Horizontal:\n"
                 "- LeafNode2:\n"
                 "  - =Item2  [0,0 960x1080]\n"
                 "  - Item4\n"
                 "- Vertical:\n"
                 "  - LeafNode3:\n"
                 "    - Item3  [960,0 960x540]\n"
                 "  - Horizontal:\n"
                 "    - LeafNode1:\n"
                 "      - Item1  [960,540 960x540]");
  BT_ASSERT_STR (list (tiling), "LeafNode2 {Item2,Item4,}➜LeafNode1 {Item1,}➜LeafNode3 {Item3,}➜Nil");
  bt_tiling_free (tiling);
}

static void
test_remove_keeps_a_selected_item (void)
{
  BtTiling *tiling = bt_tiling_new ();
  BtTileItem *item1 = add (tiling);

  add (tiling);
  remove_current (tiling);
  BT_ASSERT (bt_tile_item_get_selected (item1));
  bt_tiling_free (tiling);
}

static void
test_can_remove_the_last_item (void)
{
  BtTiling *tiling = bt_tiling_new ();
  int user_data = 42;

  bt_tiling_add_item (tiling, &user_data);
  BT_ASSERT (bt_tiling_remove_current_item (tiling) == &user_data);
  BT_ASSERT (bt_tiling_is_empty (tiling));
  BT_ASSERT_STR (list (tiling), "∅");
  BT_ASSERT (bt_tiling_remove_current_item (tiling) == NULL);
  bt_tiling_free (tiling);
}

static void
test_can_remove_nodes (void)
{
  BtTiling *tiling = bt_tiling_new ();

  add_n (tiling, 2);
  move (tiling, LEFT);
  remove_current (tiling);
  BT_ASSERT_STR (tree (tiling),
                 "---\n"
                 "Horizontal:\n"
                 "- LeafNode1:\n"
                 "  - =Item1  [0,0 1920x1080]");
  bt_tiling_free (tiling);
}

static void
test_can_remove_items_not_on_top (void)
{
  BtTiling *tiling = bt_tiling_new ();
  BtTileItem *item1;
  BtTileItem *item3;

  item1 = add (tiling);
  add (tiling);
  item3 = add (tiling);
  move (tiling, RIGHT);
  /* Horizontal[LeafNode1{Item2,Item1}, LeafNode2{Item3}] */
  bt_tiling_remove_item (tiling, bt_tiling_get_nth_item (tiling, 1));
  bt_tiling_settle (tiling);
  BT_ASSERT_STR (list (tiling), "LeafNode2 {Item3,}➜LeafNode1 {Item1,}➜Nil");
  BT_ASSERT (bt_tile_item_get_visible (item1));
  BT_ASSERT (bt_tile_item_get_stack_size (item1) == 1);

  bt_tiling_remove_item (tiling, item1);
  bt_tiling_settle (tiling);
  BT_ASSERT_STR (tree (tiling),
                 "---\n"
                 "Horizontal:\n"
                 "- LeafNode2:\n"
                 "  - =Item3  [0,0 1920x1080]");
  BT_ASSERT (bt_tile_item_get_selected (item3));
  bt_tiling_free (tiling);
}

static void
test_removing_a_stack_out_of_the_current_path_normalizes_the_tree (void)
{
  BtTiling *tiling = bt_tiling_new ();
  BtTileItem *item1;

  item1 = add (tiling);
  add_n (tiling, 2);
  move (tiling, RIGHT);
  focus (tiling, LEFT);
  move (tiling, BOTTOM);
  /* Horizontal[Vertical[LeafNode1{Item1}, LeafNode3{Item2}], LeafNode2{Item3}] */
  focus (tiling, RIGHT);
  bt_tiling_remove_item (tiling, item1);
  bt_tiling_settle (tiling);
  BT_ASSERT_STR (tree (tiling),
                 "---\n"
                 "Horizontal:\n"
                 "- LeafNode3:\n"
                 "  - Item2  [0,0 960x1080]\n"
                 "- LeafNode2:\n"
                 "  - =Item3  [960,0 960x1080]");
  bt_tiling_free (tiling);
}

static void
test_focus_change_clears_selection_of_all_items_in_unfocused_stack (void)
{
  BtTiling *tiling = bt_tiling_new ();
  BtTileItem *item1 = add (tiling);
  BtTileItem *item2 = add (tiling);
  BtTileItem *item3;

  move (tiling, RIGHT);
  item3 = add (tiling);
  focus (tiling, LEFT);
  BT_ASSERT (bt_tile_item_get_selected (item1));
  BT_ASSERT (!bt_tile_item_get_selected (item2));
  BT_ASSERT (!bt_tile_item_get_selected (item3));
  bt_tiling_free (tiling);
}

static void
test_adding_to_a_stack_hides_the_pushed_down_item (void)
{
  BtTiling *tiling = bt_tiling_new ();
  BtTileItem *item1 = add (tiling);
  BtTileItem *item2 = add (tiling);
  BtTileItem *item3;

  move (tiling, RIGHT);
  item3 = add (tiling);
  BT_ASSERT_STR (list (tiling), "LeafNode2 {Item3,Item2,}➜LeafNode1 {Item1,}➜Nil");
  BT_ASSERT (bt_tile_item_get_visible (item1));
  BT_ASSERT (!bt_tile_item_get_visible (item2));
  BT_ASSERT (bt_tile_item_get_visible (item3));
  BT_ASSERT (bt_tile_item_get_stack_size (item3) == 2);
  BT_ASSERT (bt_tile_item_get_color (item3) != bt_tile_item_get_color (item1));
  bt_tiling_free (tiling);
}

static void
test_focus_right_into_vertical_split_goes_to_topmost_leaf (void)
{
  BtTiling *tiling = bt_tiling_new ();

  add_n (tiling, 3);
  move (tiling, RIGHT);
  add (tiling);
  move (tiling, BOTTOM);
  focus (tiling, LEFT);
  focus (tiling, RIGHT);
  BT_ASSERT_STR (list (tiling), "LeafNode2 {Item3,}➜LeafNode1 {Item2,Item1,}➜LeafNode3 {Item4,}➜Nil");
  bt_tiling_free (tiling);
}

static void
test_focus_bottom_into_horizontal_split_goes_to_leftmost_leaf (void)
{
  BtTiling *tiling = bt_tiling_new ();

  add_n (tiling, 3);
  move (tiling, BOTTOM);
  add (tiling);
  move (tiling, RIGHT);
  focus (tiling, TOP);
  focus (tiling, BOTTOM);
  BT_ASSERT_STR (list (tiling), "LeafNode2 {Item3,}➜LeafNode1 {Item2,Item1,}➜LeafNode3 {Item4,}➜Nil");
  bt_tiling_free (tiling);
}

static void
test_keeps_tree_normalized (void)
{
  BtTiling *tiling = bt_tiling_new ();

  add_n (tiling, 3);
  move (tiling, LEFT);
  focus (tiling, RIGHT);
  move (tiling, BOTTOM);
  BT_ASSERT_STR (tree (tiling),
                 "---\n"
                 "Horizontal:\n"
                 "- LeafNode2:\n"
                 "  - Item3  [0,0 960x1080]\n"
                 "- Vertical:\n"
                 "  - LeafNode1:\n"
                 "    - Item1  [960,0 960x540]\n"
                 "  - LeafNode3:\n"
                 "    - =Item2  [960,540 960x540]");
  move (tiling, TOP);
  BT_ASSERT_STR (tree (tiling),
                 "---\n"
                 "Horizontal:\n"
                 "- LeafNode2:\n"
                 "  - Item3  [0,0 960x1080]\n"
                 "- LeafNode1:\n"
                 "  - =Item2  [960,0 960x1080]\n"
                 "  - Item1");
  bt_tiling_free (tiling);
}

static void
test_removes_empty_non_leaf_nodes_creating_a_new_root (void)
{
  BtTiling *tiling = bt_tiling_new ();

  add_n (tiling, 3);
  move (tiling, RIGHT);
  focus (tiling, LEFT);
  move (tiling, BOTTOM);
  focus (tiling, RIGHT);
  BT_ASSERT_STR (tree (tiling),
                 "---\n"
                 "Horizontal:\n"
                 "- Vertical:\n"
                 "  - LeafNode1:\n"
                 "    - Item1  [0,0 960x540]\n"
                 "  - LeafNode3:\n"
                 "    - Item2  [0,540 960x540]\n"
                 "- LeafNode2:\n"
                 "  - =Item3  [960,0 960x1080]");
  BT_ASSERT_STR (list (tiling), "LeafNode2 {Item3,}➜LeafNode3 {Item2,}➜LeafNode1 {Item1,}➜Nil");

  move (tiling, LEFT);
  BT_ASSERT_STR (tree (tiling),
                 "---\n"
                 "Vertical:\n"
                 "- LeafNode1:\n"
                 "  - Item1  [0,0 1920x540]\n"
                 "- LeafNode3:\n"
                 "  - =Item3  [0,540 1920x540]\n"
                 "  - Item2");
  bt_tiling_free (tiling);
}

static void
test_removes_empty_non_leaf_nodes_and_merges_nodes_with_same_orientation (void)
{
  BtTiling *tiling = bt_tiling_new ();

  add_n (tiling, 2);
  move (tiling, TOP);
  add_n (tiling, 3);
  move (tiling, RIGHT);
  focus (tiling, LEFT);
  move (tiling, BOTTOM);
  focus (tiling, RIGHT);
  move (tiling, LEFT);
  BT_ASSERT_STR (tree (tiling),
                 "---\n"
                 "Vertical:\n"
                 "- LeafNode2:\n"
                 "  - Item3  [0,0 1920x360]\n"
                 "  - Item2\n"
                 "- LeafNode4:\n"
                 "  - =Item5  [0,360 1920x360]\n"
                 "  - Item4\n"
                 "- LeafNode1:\n"
                 "  - Item1  [0,720 1920x360]");
  bt_tiling_free (tiling);
}

static void
test_preview_selects_only_the_shown_item (void)
{
  BtTiling *tiling = bt_tiling_new ();
  BtTileItem *item1 = add (tiling);
  BtTileItem *item2 = add (tiling);
  BtTileItem *item3 = add (tiling);

  bt_tiling_preview_item (tiling, item2);
  BT_ASSERT (!bt_tile_item_get_selected (item1));
  BT_ASSERT (bt_tile_item_get_selected (item2));
  BT_ASSERT (!bt_tile_item_get_selected (item3));
  BT_ASSERT (bt_tile_item_get_visible (item2));
  BT_ASSERT (!bt_tile_item_get_visible (item3));
  bt_tiling_free (tiling);
}

static void
test_maximize (void)
{
  BtTiling *tiling = bt_tiling_new ();
  BtTileItem *item1 = add (tiling);
  BtTileItem *item2 = add (tiling);
  BtTileItem *item3;

  /* Can't maximize a single stack. */
  BT_ASSERT (!bt_tiling_set_maximized (tiling, true));
  move (tiling, RIGHT);
  BT_ASSERT (bt_tiling_set_maximized (tiling, true));
  bt_tiling_settle (tiling);
  BT_ASSERT (bt_tile_item_get_maximized (item2));
  BT_ASSERT (bt_tile_item_get_visible (item2));
  BT_ASSERT (!bt_tile_item_get_visible (item1));
  BT_ASSERT_STR (tree (tiling),
                 "---\n"
                 "Horizontal:\n"
                 "- LeafNode1:\n"
                 "  - Item1  [0,0 960x1080]\n"
                 "- LeafNode2:\n"
                 "  - =Item2  [0,0 1920x1080]");

  /* Can't move nor focus while maximized. */
  BT_ASSERT (!move (tiling, LEFT));
  BT_ASSERT (!focus (tiling, LEFT));

  /* New items replace the maximized one. */
  item3 = add (tiling);
  BT_ASSERT (bt_tile_item_get_maximized (item3));
  BT_ASSERT (!bt_tile_item_get_maximized (item2));
  BT_ASSERT (!bt_tile_item_get_visible (item2));

  BT_ASSERT (bt_tiling_set_maximized (tiling, false));
  bt_tiling_settle (tiling);
  BT_ASSERT (!bt_tile_item_get_maximized (item3));
  BT_ASSERT (bt_tile_item_get_visible (item1));
  BT_ASSERT (bt_tile_item_get_visible (item3));
  BT_ASSERT (!bt_tile_item_get_visible (item2));
  BT_ASSERT (bt_tiling_check_visibility (tiling) == NULL);
  bt_tiling_free (tiling);
}

static void
test_remove_unmaximizes (void)
{
  BtTiling *tiling = bt_tiling_new ();

  add_n (tiling, 2);
  move (tiling, RIGHT);
  bt_tiling_set_maximized (tiling, true);
  bt_tiling_settle (tiling);
  remove_current (tiling);
  BT_ASSERT (!bt_tiling_get_maximized (tiling));
  BT_ASSERT (bt_tile_item_get_visible (bt_tiling_get_current_item (tiling)));
  bt_tiling_free (tiling);
}

/* Switcher */

static void
switch_to (BtTiling *tiling,
           BtCycler *cycler)
{
  int position = bt_cycler_stop (cycler);

  if (position >= 0)
    bt_tiling_set_current_item (tiling, bt_tiling_get_nth_item (tiling, (unsigned) position));
}

static void
test_switcher_rotates_items_in_a_single_stack (void)
{
  BtTiling *tiling = bt_tiling_new ();
  BtCycler cycler = BT_CYCLER_INIT;
  unsigned n;

  add_n (tiling, 3);
  n = bt_tiling_get_n_items (tiling);
  BT_ASSERT_STR (list (tiling), "LeafNode1 {Item3,Item2,Item1,}➜Nil");
  bt_cycler_rotate (&cycler, n, false);
  switch_to (tiling, &cycler);
  BT_ASSERT_STR (list (tiling), "LeafNode1 {Item2,Item3,Item1,}➜Nil");
  bt_cycler_rotate (&cycler, n, false);
  bt_cycler_rotate (&cycler, n, false);
  switch_to (tiling, &cycler);
  BT_ASSERT_STR (list (tiling), "LeafNode1 {Item1,Item2,Item3,}➜Nil");
  bt_tiling_free (tiling);
}

static void
test_switcher_rotates_with_a_single_item (void)
{
  BtCycler cycler = BT_CYCLER_INIT;

  BT_ASSERT (bt_cycler_rotate (&cycler, 1, false) == 0);
  BT_ASSERT (bt_cycler_rotate (&cycler, 1, false) == 0);
  BT_ASSERT (bt_cycler_rotate (&cycler, 1, true) == 0);
  BT_ASSERT (bt_cycler_stop (&cycler) == 0);
  BT_ASSERT (bt_cycler_stop (&cycler) == -1);
  BT_ASSERT (bt_cycler_rotate (&cycler, 0, false) == -1);
}

static void
test_switcher_rotates_in_reverse (void)
{
  BtCycler cycler = BT_CYCLER_INIT;

  BT_ASSERT (bt_cycler_rotate (&cycler, 3, true) == 1);
  BT_ASSERT (bt_cycler_rotate (&cycler, 3, true) == 0);
  BT_ASSERT (bt_cycler_rotate (&cycler, 3, true) == 2);
  BT_ASSERT (bt_cycler_rotate (&cycler, 3, false) == 0);
}

static void
test_switcher_rotates_stacks (void)
{
  BtTiling *tiling = bt_tiling_new ();
  BtCycler cycler = BT_CYCLER_INIT;
  unsigned n;

  add_n (tiling, 4);
  move (tiling, RIGHT);
  focus (tiling, LEFT);
  move (tiling, RIGHT);
  move (tiling, RIGHT);
  n = bt_tiling_get_n_items (tiling);

  BT_ASSERT_STR (list (tiling), "LeafNode2 {Item3,Item4,}➜LeafNode1 {Item2,Item1,}➜Nil");
  bt_cycler_rotate (&cycler, n, false);
  switch_to (tiling, &cycler);
  BT_ASSERT_STR (list (tiling), "LeafNode2 {Item4,Item3,}➜LeafNode1 {Item2,Item1,}➜Nil");
  bt_cycler_rotate (&cycler, n, false);
  bt_cycler_rotate (&cycler, n, false);
  switch_to (tiling, &cycler);
  BT_ASSERT_STR (list (tiling), "LeafNode1 {Item2,Item1,}➜LeafNode2 {Item4,Item3,}➜Nil");
  bt_cycler_rotate (&cycler, n, false);
  bt_cycler_rotate (&cycler, n, false);
  bt_cycler_rotate (&cycler, n, false);
  switch_to (tiling, &cycler);
  BT_ASSERT_STR (list (tiling), "LeafNode2 {Item3,Item4,}➜LeafNode1 {Item2,Item1,}➜Nil");
  bt_tiling_free (tiling);
}

static void
test_allocate_reports_all_items (void)
{
  BtTiling *tiling = bt_tiling_new ();
  BtTileItem *item1 = add (tiling);

  add (tiling);
  move (tiling, RIGHT);
  BT_ASSERT (bt_tiling_check_visibility (tiling) == NULL);
  BT_ASSERT (bt_tile_item_get_visible (item1));
  bt_tiling_free (tiling);
}

int
main (void)
{
  BT_TEST (test_can_be_empty);
  BT_TEST (test_can_iterate_over_items);
  BT_TEST (test_tracks_number_of_items);
  BT_TEST (test_stores_an_ordered_list_of_items);
  BT_TEST (test_cleans_next_node_reference);
  BT_TEST (test_can_fetch_items_by_index);
  BT_TEST (test_has_a_stack_of_items);
  BT_TEST (test_can_move_stacks_to_top_and_unite_back);
  BT_TEST (test_can_move_stacks_to_bottom_and_unite_back);
  BT_TEST (test_can_move_stacks_to_left_and_unite_back);
  BT_TEST (test_can_move_stacks_to_right_and_unite_back);
  BT_TEST (test_can_split_in_3_columns_then_split_middle_column_in_2_rows);
  BT_TEST (test_can_split_in_3_columns_then_split_middle_column_in_2_rows_2);
  BT_TEST (test_does_nothing_if_cant_move);
  BT_TEST (test_can_do_complex_split);
  BT_TEST (test_remove_keeps_a_selected_item);
  BT_TEST (test_can_remove_the_last_item);
  BT_TEST (test_can_remove_nodes);
  BT_TEST (test_can_remove_items_not_on_top);
  BT_TEST (test_removing_a_stack_out_of_the_current_path_normalizes_the_tree);
  BT_TEST (test_focus_change_clears_selection_of_all_items_in_unfocused_stack);
  BT_TEST (test_adding_to_a_stack_hides_the_pushed_down_item);
  BT_TEST (test_focus_right_into_vertical_split_goes_to_topmost_leaf);
  BT_TEST (test_focus_bottom_into_horizontal_split_goes_to_leftmost_leaf);
  BT_TEST (test_keeps_tree_normalized);
  BT_TEST (test_removes_empty_non_leaf_nodes_creating_a_new_root);
  BT_TEST (test_removes_empty_non_leaf_nodes_and_merges_nodes_with_same_orientation);
  BT_TEST (test_preview_selects_only_the_shown_item);
  BT_TEST (test_maximize);
  BT_TEST (test_remove_unmaximizes);
  BT_TEST (test_switcher_rotates_items_in_a_single_stack);
  BT_TEST (test_switcher_rotates_with_a_single_item);
  BT_TEST (test_switcher_rotates_in_reverse);
  BT_TEST (test_switcher_rotates_stacks);
  BT_TEST (test_allocate_reports_all_items);
  return bt_test_finish ();
}
