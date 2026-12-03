/* bt-tiling.c
 *
 * SPDX-License-Identifier: MIT
 */
#include "bt-tiling.h"

#include <stdlib.h>

#include "bt-utils.h"

typedef struct _BtNode BtNode;

struct _BtTileItem {
  BtNode  *leaf;
  void    *user_data;
  unsigned id;
  unsigned stack_size;
  unsigned color;
  bool     visible;
  bool     selected;
  bool     maximized;
};

/* A tree node, either a split (inner node) or a leaf (a stack of items). */
struct _BtNode {
  BtNode       *parent;
  bool          is_leaf;
  bool          marked; /* Used by the garbage collector. */

  /* Split */
  BtOrientation orientation;
  BtPtrArray    children;

  /* Leaf */
  unsigned      id;
  unsigned      color;
  bool          selected;
  BtPtrArray    stack; /* Index 0 is the top. */
  BtNode       *next;  /* MRU chain */
  BtNode       *previous;
};

struct _BtTiling {
  BtNode    *root;
  BtNode    *current;
  bool       maximized;
  unsigned   n_items;
  unsigned   last_item_id;
  unsigned   last_leaf_id;
  unsigned   next_color;
  /* All nodes ever allocated and not freed yet, nodes are dropped from the tree and the MRU chain at different
   * moments, so they are freed by bt_tiling_collect() at the end of each public operation. */
  BtPtrArray nodes;
};

/* Items */

static void
item_set_maximized (BtTileItem *item,
                    bool maximized)
{
  item->visible = maximized;
  item->maximized = maximized;
}

/* Nodes */

static BtNode *
node_alloc (BtTiling *tiling)
{
  BtNode *node = bt_malloc0 (sizeof (BtNode));

  bt_ptr_array_append (&tiling->nodes, node);
  return node;
}

static void
node_free (BtNode *node)
{
  bt_ptr_array_clear (&node->children);
  bt_ptr_array_clear (&node->stack);
  free (node);
}

static BtNode *
node_child (const BtNode *node,
            size_t index)
{
  return node->children.data[index];
}

static void
node_insert_child (BtNode *node,
                   ptrdiff_t index,
                   BtNode *child)
{
  bt_ptr_array_insert (&node->children, index, child);
  child->parent = node;
}

static void
node_remove_child (BtNode *node,
                   BtNode *child)
{
  bt_ptr_array_remove (&node->children, child);
  child->parent = NULL;
  if (node->parent && node->children.len == 0)
    node_remove_child (node->parent, node);
}

static BtNode *
split_new (BtTiling *tiling,
           BtNode *first_child,
           BtOrientation orientation)
{
  BtNode *node = node_alloc (tiling);

  node->orientation = orientation;
  node_insert_child (node, 0, first_child);
  return node;
}

static BtNode *
node_leftist_child (BtNode *node)
{
  while (!node->is_leaf)
    node = node_child (node, 0);
  return node;
}

static BtNode *
node_rightist_child (BtNode *node)
{
  while (!node->is_leaf)
    node = node_child (node, node->children.len - 1);
  return node;
}

/* Leaves */

static BtTileItem *
leaf_top (const BtNode *leaf)
{
  return leaf->stack.len ? leaf->stack.data[0] : NULL;
}

/* For leaves known to be non-empty. */
static BtTileItem *
leaf_top_item (const BtNode *leaf)
{
  return leaf->stack.data[0];
}

static bool
leaf_contains (const BtNode *leaf,
               const BtTileItem *item)
{
  return bt_ptr_array_index (&leaf->stack, item) >= 0;
}

static void
leaf_update_item_properties (BtNode *leaf)
{
  for (size_t i = 0; i < leaf->stack.len; i++)
    {
      BtTileItem *item = leaf->stack.data[i];

      item->selected = leaf->selected;
      item->stack_size = (unsigned) leaf->stack.len;
    }
}

static void
leaf_push_item (BtNode *leaf,
                BtTileItem *item)
{
  BtTileItem *previous_item = leaf_top (leaf);

  item->color = leaf->color;
  item->leaf = leaf;
  if (previous_item)
    {
      previous_item->selected = false;
      if (previous_item->maximized)
        {
          item_set_maximized (item, true);
          /* Only hide it when maximized, otherwise the previous item must be kept visible because of animations. */
          previous_item->visible = false;
          item_set_maximized (previous_item, false);
        }
    }

  bt_ptr_array_insert (&leaf->stack, 0, item);
  leaf_update_item_properties (leaf);
}

static BtNode *
leaf_new (BtTiling *tiling,
          BtTileItem *item)
{
  BtNode *leaf = node_alloc (tiling);

  leaf->is_leaf = true;
  leaf->id = ++tiling->last_leaf_id;
  leaf->color = tiling->next_color++ % BT_TILING_N_COLORS;
  leaf_push_item (leaf, item);
  return leaf;
}

/* Removes the item at @index, removing the leaf from the tree if it gets empty. */
static BtTileItem *
leaf_take_item (BtNode *leaf,
                size_t index)
{
  BtTileItem *item = bt_ptr_array_remove_index (&leaf->stack, index);

  item->selected = false;
  item->leaf = NULL;

  if (leaf->parent && leaf->stack.len == 0)
    node_remove_child (leaf->parent, leaf);
  else if (leaf->selected && leaf->stack.len)
    leaf_top (leaf)->visible = true;

  leaf_update_item_properties (leaf);
  return item;
}

static BtTileItem *
leaf_pop_item (BtNode *leaf)
{
  return leaf_take_item (leaf, 0);
}

static void
leaf_bring_to_front (BtNode *leaf,
                     BtTileItem *item)
{
  leaf_top_item (leaf)->visible = false;
  bt_ptr_array_remove (&leaf->stack, item);
  leaf_push_item (leaf, item);
  item->visible = true;
}

static void
leaf_remove_from_chain (BtNode *leaf)
{
  if (leaf->previous)
    leaf->previous->next = leaf->next;
  if (leaf->next)
    leaf->next->previous = leaf->previous;
  leaf->next = leaf->previous = NULL;
}

static void
leaf_set_selected (BtNode *leaf,
                   bool selected)
{
  leaf->selected = selected;
  for (size_t i = 0; i < leaf->stack.len; i++)
    ((BtTileItem *) leaf->stack.data[i])->selected = selected;
}

/* Tree wide operations */

static void
tree_show_item (BtNode *node,
                BtTileItem *item)
{
  if (!node->is_leaf)
    {
      for (size_t i = 0; i < node->children.len; i++)
        tree_show_item (node_child (node, i), item);
      return;
    }

  if (leaf_contains (node, item))
    {
      for (size_t i = 0; i < node->stack.len; i++)
        {
          BtTileItem *stack_item = node->stack.data[i];
          bool found = stack_item == item;

          stack_item->visible = found;
          stack_item->selected = found;
        }
    }
  else
    {
      for (size_t i = 0; i < node->stack.len; i++)
        ((BtTileItem *) node->stack.data[i])->selected = false;
    }
}

static void
tree_maximize (BtNode *node,
               BtNode *maximized_leaf)
{
  if (node->is_leaf)
    {
      if (node->stack.len)
        item_set_maximized (leaf_top (node), node == maximized_leaf);
      return;
    }

  for (size_t i = 0; i < node->children.len; i++)
    tree_maximize (node_child (node, i), maximized_leaf);
}

static void
tree_hide_overlapped_items (BtNode *node)
{
  if (node->is_leaf)
    {
      for (size_t i = 0; i < node->stack.len; i++)
        ((BtTileItem *) node->stack.data[i])->visible = i == 0;
      return;
    }

  for (size_t i = 0; i < node->children.len; i++)
    tree_hide_overlapped_items (node_child (node, i));
}

static void
tree_allocate (BtNode *node,
               BtRect rect,
               BtTilingAllocateFunc func,
               void *data)
{
  BtRect child_rect = rect;
  size_t n_children = node->children.len;

  if (n_children == 0)
    return;

  if (node->orientation == BT_ORIENTATION_HORIZONTAL)
    child_rect.width = rect.width / (int) n_children;
  else
    child_rect.height = rect.height / (int) n_children;

  for (size_t i = 0; i < n_children; i++)
    {
      BtNode *child = node_child (node, i);

      if (child->is_leaf)
        {
          for (size_t j = 0; j < child->stack.len; j++)
            func (child->stack.data[j], child_rect, data);
        }
      else
        {
          tree_allocate (child, child_rect, func, data);
        }

      if (node->orientation == BT_ORIENTATION_HORIZONTAL)
        child_rect.x += child_rect.width;
      else
        child_rect.y += child_rect.height;
    }
}

static void
tree_mark (BtNode *node)
{
  node->marked = true;
  if (!node->is_leaf)
    {
      for (size_t i = 0; i < node->children.len; i++)
        tree_mark (node_child (node, i));
    }
}

/* Frees nodes no longer reachable from the tree root or from the MRU chain. */
static void
bt_tiling_collect (BtTiling *tiling)
{
  size_t i = 0;

  for (i = 0; i < tiling->nodes.len; i++)
    ((BtNode *) tiling->nodes.data[i])->marked = false;

  if (tiling->root)
    tree_mark (tiling->root);
  for (BtNode *leaf = tiling->current; leaf; leaf = leaf->next)
    leaf->marked = true;

  i = 0;
  while (i < tiling->nodes.len)
    {
      BtNode *node = tiling->nodes.data[i];

      if (node->marked)
        {
          i++;
          continue;
        }
      bt_ptr_array_remove_index (&tiling->nodes, i);
      node_free (node);
    }
}

/* Tree normalization */

static void
remove_non_root_nodes_with_single_child (BtTiling *tiling,
                                         BtNode *leaf)
{
  BtNode *node = leaf->parent;

  while (node)
    {
      BtNode *parent = node->parent;

      if (node->children.len == 1)
        {
          BtNode *child = node_child (node, 0);

          if (parent == NULL)
            {
              if (!child->is_leaf)
                {
                  node_remove_child (node, child);
                  tiling->root = child;
                }
            }
          else
            {
              ptrdiff_t index = bt_ptr_array_index (&parent->children, node);

              node_remove_child (parent, node);
              node_insert_child (parent, index, child);
            }
        }
      node = parent;
    }
}

static void
merge_nodes_with_same_orientation (BtNode *leaf)
{
  BtNode *node = leaf->parent;

  while (node)
    {
      BtNode *parent = node->parent;

      if (parent && node->orientation == parent->orientation)
        {
          ptrdiff_t index = bt_ptr_array_index (&parent->children, node);

          node_remove_child (parent, node);
          for (size_t i = 0; i < node->children.len; i++)
            node_insert_child (parent, index++, node_child (node, i));
          node->children.len = 0;
        }
      node = parent;
    }
}

static void
normalize_tree (BtTiling *tiling,
                BtNode *leaf)
{
  remove_non_root_nodes_with_single_child (tiling, leaf);
  merge_nodes_with_same_orientation (leaf);
}

/* Normalizes the whole tree, used when a stack not in the current path is removed. */
static void
normalize_subtree (BtNode *node)
{
  size_t i = 0;

  while (i < node->children.len)
    {
      BtNode *child = node_child (node, i);

      if (child->is_leaf)
        {
          i++;
          continue;
        }

      normalize_subtree (child);
      if (child->children.len == 1 || child->orientation == node->orientation)
        {
          bt_ptr_array_remove_index (&node->children, i);
          child->parent = NULL;
          for (size_t j = 0; j < child->children.len; j++)
            node_insert_child (node, (ptrdiff_t) (i + j), node_child (child, j));
          i += child->children.len;
          child->children.len = 0;
        }
      else if (child->children.len == 0)
        {
          bt_ptr_array_remove_index (&node->children, i);
          child->parent = NULL;
        }
      else
        {
          i++;
        }
    }
}

static void
normalize_whole_tree (BtTiling *tiling)
{
  if (tiling->root == NULL)
    return;

  normalize_subtree (tiling->root);
  while (tiling->root->children.len == 1 && !node_child (tiling->root, 0)->is_leaf)
    {
      BtNode *child = node_child (tiling->root, 0);

      node_remove_child (tiling->root, child);
      tiling->root = child;
    }
}

/* Navigation */

static void
set_current_node (BtTiling *tiling,
                  BtNode *leaf)
{
  BtNode *old_current = tiling->current;

  if (old_current == leaf)
    return;

  tiling->current = leaf;
  if (old_current)
    {
      leaf_remove_from_chain (leaf);
      leaf_set_selected (old_current, false);
      leaf->next = old_current;
      if (old_current->next == leaf)
        old_current->next = NULL;
      old_current->previous = leaf;
    }

  leaf_set_selected (leaf, true);
  normalize_tree (tiling, leaf);
}

static BtNode *
find_leaf (BtNode *leaf,
           BtDirection direction)
{
  BtOrientation orientation = bt_direction_get_orientation (direction);
  BtNode *parent = leaf->parent;
  BtNode *child = leaf;
  ptrdiff_t child_index = -1;
  BtNode *sibling;

  while (parent)
    {
      if (parent->orientation == orientation)
        {
          child_index = bt_ptr_array_index (&parent->children, child);
          child_index += bt_direction_is_forward (direction) ? 1 : -1;
          if (child_index >= 0 && (size_t) child_index < parent->children.len)
            break;
        }
      child = parent;
      parent = parent->parent;
    }

  if (parent == NULL)
    return NULL;

  sibling = node_child (parent, (size_t) child_index);
  if (direction == BT_DIRECTION_LEFT || direction == BT_DIRECTION_TOP)
    return node_rightist_child (sibling);
  return node_leftist_child (sibling);
}

static void
change_orientation_if_possible (BtNode *node,
                                BtDirection direction)
{
  if (node->children.len == 1)
    node->orientation = bt_direction_get_orientation (direction);
}

static BtNode *
split_child (BtTiling *tiling,
             BtNode *node,
             BtNode *child,
             BtDirection direction)
{
  BtOrientation orientation = bt_direction_get_orientation (direction);
  bool forward = bt_direction_is_forward (direction);
  BtTileItem *item = leaf_pop_item (child);
  ptrdiff_t child_index = bt_ptr_array_index (&node->children, child);
  BtNode *new_leaf;

  change_orientation_if_possible (node, direction);

  new_leaf = leaf_new (tiling, item);
  if (forward)
    child_index++;

  if (orientation == node->orientation)
    {
      node_insert_child (node, child_index, new_leaf);
    }
  else
    {
      BtNode *new_node;

      node_remove_child (child->parent, child);
      new_node = split_new (tiling, child, orientation);
      node_insert_child (new_node, forward ? -1 : 0, new_leaf);
      if (forward)
        child_index--;
      node_insert_child (node, child_index, new_node);
    }
  return new_leaf;
}

/* Public API */

BtTiling *
bt_tiling_new (void)
{
  return bt_malloc0 (sizeof (BtTiling));
}

static void
free_item (BtTileItem *item,
           void *data)
{
  (void) data;
  free (item);
}

void
bt_tiling_free (BtTiling *tiling)
{
  if (tiling == NULL)
    return;

  bt_tiling_foreach_item (tiling, free_item, NULL);
  for (size_t i = 0; i < tiling->nodes.len; i++)
    node_free (tiling->nodes.data[i]);
  bt_ptr_array_clear (&tiling->nodes);
  free (tiling);
}

bool
bt_tiling_is_empty (const BtTiling *tiling)
{
  return tiling->root == NULL;
}

unsigned
bt_tiling_get_n_items (const BtTiling *tiling)
{
  return tiling->n_items;
}

BtTileItem *
bt_tiling_get_nth_item (const BtTiling *tiling,
                        unsigned position)
{
  unsigned offset = 0;

  for (BtNode *leaf = tiling->current; leaf; leaf = leaf->next)
    {
      if (position < offset + leaf->stack.len)
        return leaf->stack.data[position - offset];
      offset += (unsigned) leaf->stack.len;
    }
  return NULL;
}

void
bt_tiling_foreach_item (const BtTiling *tiling,
                        BtTilingItemFunc func,
                        void *data)
{
  BtNode *leaf = tiling->current;

  while (leaf)
    {
      BtNode *next = leaf->next;

      for (size_t i = 0; i < leaf->stack.len; i++)
        func (leaf->stack.data[i], data);
      leaf = next;
    }
}

BtTileItem *
bt_tiling_get_current_item (const BtTiling *tiling)
{
  return tiling->current ? leaf_top (tiling->current) : NULL;
}

bool
bt_tiling_get_maximized (const BtTiling *tiling)
{
  return tiling->maximized;
}

BtTileItem *
bt_tiling_add_item (BtTiling *tiling,
                    void *user_data)
{
  BtTileItem *item = bt_malloc0 (sizeof (BtTileItem));

  item->id = ++tiling->last_item_id;
  item->user_data = user_data;
  item->visible = true;

  if (tiling->current)
    {
      leaf_push_item (tiling->current, item);
    }
  else
    {
      BtNode *leaf = leaf_new (tiling, item);

      tiling->root = split_new (tiling, leaf, BT_ORIENTATION_HORIZONTAL);
      set_current_node (tiling, leaf);
    }

  tiling->n_items++;
  return item;
}

void *
bt_tiling_remove_current_item (BtTiling *tiling)
{
  BtNode *root = tiling->root;
  BtNode *leaf = tiling->current;
  BtTileItem *item;
  void *user_data;

  if (root == NULL || leaf == NULL)
    return NULL;

  if (tiling->maximized)
    bt_tiling_set_maximized (tiling, false);

  item = leaf_pop_item (leaf);
  if (root->children.len == 0)
    {
      tiling->root = NULL;
      tiling->current = NULL;
    }
  else if (leaf->stack.len == 0)
    {
      BtNode *next = leaf->next ? leaf->next : node_leftist_child (root);

      /* Set the current node to NULL, otherwise it's re-added to the chain. */
      tiling->current = NULL;
      leaf_remove_from_chain (leaf);
      set_current_node (tiling, next);
    }

  tiling->n_items--;
  user_data = item->user_data;
  free (item);
  bt_tiling_collect (tiling);
  return user_data;
}

void *
bt_tiling_remove_item (BtTiling *tiling,
                       BtTileItem *item)
{
  BtNode *leaf = item->leaf;
  size_t index;
  void *user_data;

  if (tiling->current && item == leaf_top (tiling->current))
    return bt_tiling_remove_current_item (tiling);

  if (leaf->stack.len == 1 && tiling->maximized)
    bt_tiling_set_maximized (tiling, false);

  index = (size_t) bt_ptr_array_index (&leaf->stack, item);
  leaf_take_item (leaf, index);
  if (leaf->stack.len == 0)
    {
      leaf_remove_from_chain (leaf);
      normalize_whole_tree (tiling);
    }
  else if (index == 0)
    {
      leaf_top (leaf)->visible = true;
    }

  tiling->n_items--;
  user_data = item->user_data;
  free (item);
  bt_tiling_collect (tiling);
  return user_data;
}

bool
bt_tiling_focus (BtTiling *tiling,
                 BtDirection direction)
{
  BtNode *found;

  if (tiling->current == NULL)
    return false;

  found = find_leaf (tiling->current, direction);
  if (found == NULL || tiling->maximized)
    return false;

  set_current_node (tiling, found);
  bt_tiling_collect (tiling);
  return true;
}

bool
bt_tiling_move (BtTiling *tiling,
                BtDirection direction)
{
  BtNode *leaf = tiling->current;
  BtNode *destination;

  if (leaf == NULL || tiling->maximized)
    return false;

  if (leaf->stack.len > 1)
    {
      destination = split_child (tiling, leaf->parent, leaf, direction);
    }
  else
    {
      destination = find_leaf (leaf, direction);
      if (destination == NULL)
        return false;
      leaf_push_item (destination, leaf_pop_item (leaf));
    }

  set_current_node (tiling, destination);
  if (leaf->stack.len == 0)
    leaf_remove_from_chain (leaf);

  bt_tiling_collect (tiling);
  return true;
}

bool
bt_tiling_set_maximized (BtTiling *tiling,
                         bool maximized)
{
  /* Do not maximize if there's no other stack. */
  if (tiling->current == NULL || tiling->current->next == NULL)
    return false;

  tiling->maximized = maximized;
  if (!maximized)
    tree_hide_overlapped_items (tiling->root);
  return true;
}

void
bt_tiling_set_current_item (BtTiling *tiling,
                            BtTileItem *item)
{
  BtNode *leaf = item->leaf;

  if (leaf == NULL)
    return;

  leaf_bring_to_front (leaf, item);
  set_current_node (tiling, leaf);
  bt_tiling_collect (tiling);
}

void
bt_tiling_set_current_stack (BtTiling *tiling,
                             BtTileItem *item)
{
  if (item->leaf == NULL)
    return;

  set_current_node (tiling, item->leaf);
  bt_tiling_collect (tiling);
}

void
bt_tiling_preview_item (BtTiling *tiling,
                        BtTileItem *item)
{
  if (tiling->root)
    tree_show_item (tiling->root, item);
}

void
bt_tiling_settle (BtTiling *tiling)
{
  if (tiling->root == NULL)
    return;

  if (tiling->maximized)
    {
      tree_maximize (tiling->root, tiling->current);
    }
  else
    {
      tree_maximize (tiling->root, NULL);
      tree_hide_overlapped_items (tiling->root);
    }
}

typedef struct {
  const BtTiling      *tiling;
  BtTilingAllocateFunc func;
  void                *data;
  BtRect               full;
} AllocateData;

static void
allocate_item (BtTileItem *item,
               BtRect rect,
               void *user_data)
{
  AllocateData *data = user_data;

  if (data->tiling->maximized && item == bt_tiling_get_current_item (data->tiling))
    rect = data->full;
  data->func (item, rect, data->data);
}

void
bt_tiling_allocate (const BtTiling *tiling,
                    int width,
                    int height,
                    BtTilingAllocateFunc func,
                    void *data)
{
  AllocateData allocate_data = { tiling, func, data, { 0, 0, width, height } };

  if (tiling->root)
    tree_allocate (tiling->root, allocate_data.full, allocate_item, &allocate_data);
}

/* Debug */

static void
dump_leaf (BtStrBuf *buf,
           const BtNode *leaf)
{
  bt_strbuf_printf (buf, "LeafNode%u {", leaf->id);
  for (size_t i = 0; i < leaf->stack.len; i++)
    bt_strbuf_printf (buf, "Item%u,", ((BtTileItem *) leaf->stack.data[i])->id);
  bt_strbuf_append (buf, "}");
}

char *
bt_tiling_dump_list (const BtTiling *tiling)
{
  BtStrBuf buf;

  if (tiling->current == NULL)
    return bt_strdup ("∅");

  bt_strbuf_init (&buf);
  for (BtNode *leaf = tiling->current; leaf; leaf = leaf->next)
    {
      dump_leaf (&buf, leaf);
      bt_strbuf_append (&buf, "➜");
    }
  bt_strbuf_append (&buf, "Nil");
  return bt_strbuf_steal (&buf);
}

typedef struct {
  BtTileItem *item;
  BtRect      rect;
} ItemPosition;

typedef struct {
  ItemPosition *positions;
  size_t        len;
} PositionList;

static void
collect_position (BtTileItem *item,
                  BtRect rect,
                  void *data)
{
  PositionList *list = data;

  list->positions[list->len].item = item;
  list->positions[list->len].rect = rect;
  list->len++;
}

static void
dump_indent (BtStrBuf *buf,
             int indent)
{
  for (int i = 0; i < indent; i++)
    bt_strbuf_append_c (buf, ' ');
}

static void
dump_node (BtStrBuf *buf,
           const BtTiling *tiling,
           const BtNode *node,
           const PositionList *positions,
           int indent,
           bool in_sequence)
{
  int children_indent = in_sequence ? indent + 2 : indent;

  dump_indent (buf, indent);
  if (in_sequence)
    bt_strbuf_append (buf, "- ");

  if (!node->is_leaf)
    {
      bt_strbuf_printf (buf, "%s:\n", bt_orientation_to_string (node->orientation));
      for (size_t i = 0; i < node->children.len; i++)
        dump_node (buf, tiling, node_child (node, i), positions, children_indent, true);
      return;
    }

  bt_strbuf_printf (buf, "LeafNode%u:\n", node->id);
  for (size_t i = 0; i < node->stack.len; i++)
    {
      BtTileItem *item = node->stack.data[i];

      dump_indent (buf, children_indent);
      bt_strbuf_append (buf, "- ");
      if (item == bt_tiling_get_current_item (tiling))
        bt_strbuf_append_c (buf, '=');
      bt_strbuf_printf (buf, "Item%u", item->id);
      if (i == 0)
        {
          for (size_t j = 0; j < positions->len; j++)
            {
              BtRect rect = positions->positions[j].rect;

              if (positions->positions[j].item != item)
                continue;
              bt_strbuf_printf (buf, "  [%d,%d %dx%d]", rect.x, rect.y, rect.width, rect.height);
              break;
            }
        }
      bt_strbuf_append_c (buf, '\n');
    }
}

char *
bt_tiling_dump_tree (const BtTiling *tiling,
                     int width,
                     int height)
{
  PositionList positions = { NULL, 0 };
  BtStrBuf buf;

  if (tiling->root == NULL)
    return bt_strdup ("∅");

  positions.positions = bt_malloc0 (sizeof (ItemPosition) * (tiling->n_items + 1));
  bt_tiling_allocate (tiling, width, height, collect_position, &positions);

  bt_strbuf_init (&buf);
  bt_strbuf_append (&buf, "---\n");
  dump_node (&buf, tiling, tiling->root, &positions, 0, false);
  free (positions.positions);

  /* Remove the trailing new line. */
  if (buf.len && buf.str[buf.len - 1] == '\n')
    buf.str[--buf.len] = '\0';
  return bt_strbuf_steal (&buf);
}

static void
check_visibility (const BtNode *node,
                  BtStrBuf *buf)
{
  size_t n_visible = 0;
  bool top_visible;

  if (!node->is_leaf)
    {
      for (size_t i = 0; i < node->children.len; i++)
        check_visibility (node_child (node, i), buf);
      return;
    }

  if (node->stack.len == 0)
    return;

  for (size_t i = 0; i < node->stack.len; i++)
    n_visible += ((BtTileItem *) node->stack.data[i])->visible;

  top_visible = leaf_top_item (node)->visible;
  if (n_visible == 1 && top_visible)
    return;

  if (buf->len)
    bt_strbuf_append (buf, "; ");
  bt_strbuf_printf (buf, "LeafNode%u shows ", node->id);
  for (size_t i = 0, n = 0; i < node->stack.len; i++)
    {
      BtTileItem *item = node->stack.data[i];

      if (!item->visible)
        continue;
      bt_strbuf_printf (buf, "%sItem%u", n++ ? "," : "", item->id);
    }
  bt_strbuf_printf (buf, " but stack top is Item%u", leaf_top_item (node)->id);
}

char *
bt_tiling_check_visibility (const BtTiling *tiling)
{
  BtStrBuf buf;

  if (tiling->root == NULL)
    return NULL;

  bt_strbuf_init (&buf);
  check_visibility (tiling->root, &buf);
  return buf.len ? bt_strbuf_steal (&buf) : NULL;
}

/* Item accessors */

void *
bt_tile_item_get_user_data (const BtTileItem *item)
{
  return item->user_data;
}

unsigned
bt_tile_item_get_id (const BtTileItem *item)
{
  return item->id;
}

bool
bt_tile_item_get_visible (const BtTileItem *item)
{
  return item->visible;
}

bool
bt_tile_item_get_selected (const BtTileItem *item)
{
  return item->selected;
}

bool
bt_tile_item_get_maximized (const BtTileItem *item)
{
  return item->maximized;
}

unsigned
bt_tile_item_get_stack_size (const BtTileItem *item)
{
  return item->stack_size;
}

unsigned
bt_tile_item_get_color (const BtTileItem *item)
{
  return item->color;
}
