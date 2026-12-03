/* bt-utils.h - Small helpers shared by the portable core.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <stdarg.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(__GNUC__) || defined(__clang__)
#define BT_PRINTF_FORMAT(fmt_idx, arg_idx) __attribute__ ((format (printf, fmt_idx, arg_idx)))
#else
#define BT_PRINTF_FORMAT(fmt_idx, arg_idx)
#endif

/* Allocation helpers, abort on out of memory. */
void *bt_malloc0  (size_t size);
void *bt_realloc  (void *ptr, size_t size);
char *bt_strdup   (const char *str);
char *bt_strndup  (const char *str, size_t len);

/* Growable string. */
typedef struct {
  char  *str;
  size_t len;
  size_t cap;
} BtStrBuf;

void  bt_strbuf_init     (BtStrBuf *buf);
void  bt_strbuf_append   (BtStrBuf *buf, const char *str);
void  bt_strbuf_append_n (BtStrBuf *buf, const char *str, size_t len);
void  bt_strbuf_append_c (BtStrBuf *buf, char c);
void  bt_strbuf_printf   (BtStrBuf *buf, const char *format, ...) BT_PRINTF_FORMAT (2, 3);
void  bt_strbuf_vprintf  (BtStrBuf *buf, const char *format, va_list args);
/* Returns the string, the caller owns it. The buffer is left empty. */
char *bt_strbuf_steal    (BtStrBuf *buf);
void  bt_strbuf_clear    (BtStrBuf *buf);

/* Growable array of pointers. */
typedef struct {
  void **data;
  size_t len;
  size_t cap;
} BtPtrArray;

/* Inserts @ptr at @index. Negative indexes count from the end, -1 appends. */
void      bt_ptr_array_insert  (BtPtrArray *array, ptrdiff_t index, void *ptr);
void      bt_ptr_array_append  (BtPtrArray *array, void *ptr);
/* Removes all occurrences of @ptr. */
void      bt_ptr_array_remove  (BtPtrArray *array, const void *ptr);
void     *bt_ptr_array_remove_index (BtPtrArray *array, size_t index);
/* Returns the index of @ptr or -1 when not found. */
ptrdiff_t bt_ptr_array_index   (const BtPtrArray *array, const void *ptr);
void      bt_ptr_array_clear   (BtPtrArray *array);

#ifdef __cplusplus
}
#endif
