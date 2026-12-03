/* bt-json.h - Minimal JSON reader, enough for theme files.
 *
 * Part of the Batata portable core: plain C11, no GLib/GTK dependencies.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
  BT_JSON_NULL,
  BT_JSON_BOOLEAN,
  BT_JSON_NUMBER,
  BT_JSON_STRING,
  BT_JSON_ARRAY,
  BT_JSON_OBJECT,
} BtJsonType;

typedef struct _BtJson BtJson;

struct _BtJson {
  BtJsonType type;
  bool       boolean;
  double     number;
  char      *string;
  /* Array items or object values. */
  BtJson   **items;
  /* Object keys, same size as items. */
  char     **keys;
  size_t     len;
};

/* Returns NULL on error, setting @error (to be freed with free()) when not NULL. */
BtJson       *bt_json_parse      (const char *text, char **error);
void          bt_json_free       (BtJson *json);
const BtJson *bt_json_object_get (const BtJson *object, const char *key);
/* Returns the string value of @key, NULL if missing or not a string. */
const char   *bt_json_object_get_string (const BtJson *object, const char *key);

#ifdef __cplusplus
}
#endif
