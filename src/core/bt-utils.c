/* bt-utils.c
 *
 * SPDX-License-Identifier: MIT
 */
#include "bt-utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void *
bt_malloc0 (size_t size)
{
  void *ptr = calloc (1, size ? size : 1);

  if (ptr == NULL)
    abort ();
  return ptr;
}

void *
bt_realloc (void *ptr,
            size_t size)
{
  void *new_ptr = realloc (ptr, size ? size : 1);

  if (new_ptr == NULL)
    abort ();
  return new_ptr;
}

char *
bt_strdup (const char *str)
{
  return str ? bt_strndup (str, strlen (str)) : NULL;
}

char *
bt_strndup (const char *str,
            size_t len)
{
  char *copy;

  if (str == NULL)
    return NULL;
  copy = bt_malloc0 (len + 1);
  memcpy (copy, str, len);
  return copy;
}

void
bt_strbuf_init (BtStrBuf *buf)
{
  buf->str = NULL;
  buf->len = 0;
  buf->cap = 0;
}

static void
bt_strbuf_reserve (BtStrBuf *buf,
                   size_t extra)
{
  size_t needed = buf->len + extra + 1;

  if (needed <= buf->cap)
    return;

  buf->cap = buf->cap ? buf->cap : 64;
  while (buf->cap < needed)
    buf->cap *= 2;
  buf->str = bt_realloc (buf->str, buf->cap);
}

void
bt_strbuf_append_n (BtStrBuf *buf,
                    const char *str,
                    size_t len)
{
  bt_strbuf_reserve (buf, len);
  memcpy (buf->str + buf->len, str, len);
  buf->len += len;
  buf->str[buf->len] = '\0';
}

void
bt_strbuf_append (BtStrBuf *buf,
                  const char *str)
{
  bt_strbuf_append_n (buf, str, strlen (str));
}

void
bt_strbuf_append_c (BtStrBuf *buf,
                    char c)
{
  bt_strbuf_append_n (buf, &c, 1);
}

void
bt_strbuf_vprintf (BtStrBuf *buf,
                   const char *format,
                   va_list args)
{
  va_list copy;
  int len;

  va_copy (copy, args);
  len = vsnprintf (NULL, 0, format, copy);
  va_end (copy);
  if (len < 0)
    return;

  bt_strbuf_reserve (buf, (size_t) len);
  vsnprintf (buf->str + buf->len, (size_t) len + 1, format, args);
  buf->len += (size_t) len;
}

void
bt_strbuf_printf (BtStrBuf *buf,
                  const char *format,
                  ...)
{
  va_list args;

  va_start (args, format);
  bt_strbuf_vprintf (buf, format, args);
  va_end (args);
}

char *
bt_strbuf_steal (BtStrBuf *buf)
{
  char *str = buf->str ? buf->str : bt_strdup ("");

  bt_strbuf_init (buf);
  return str;
}

void
bt_strbuf_clear (BtStrBuf *buf)
{
  free (buf->str);
  bt_strbuf_init (buf);
}

static void
bt_ptr_array_reserve (BtPtrArray *array,
                      size_t needed)
{
  if (needed <= array->cap)
    return;

  array->cap = array->cap ? array->cap * 2 : 4;
  if (array->cap < needed)
    array->cap = needed;
  array->data = bt_realloc (array->data, array->cap * sizeof (void *));
}

void
bt_ptr_array_insert (BtPtrArray *array,
                     ptrdiff_t index,
                     void *ptr)
{
  size_t pos;

  if (index < 0)
    index += (ptrdiff_t) array->len + 1;
  if (index < 0)
    index = 0;
  pos = (size_t) index > array->len ? array->len : (size_t) index;

  bt_ptr_array_reserve (array, array->len + 1);
  memmove (array->data + pos + 1, array->data + pos, (array->len - pos) * sizeof (void *));
  array->data[pos] = ptr;
  array->len++;
}

void
bt_ptr_array_append (BtPtrArray *array,
                     void *ptr)
{
  bt_ptr_array_insert (array, -1, ptr);
}

void *
bt_ptr_array_remove_index (BtPtrArray *array,
                           size_t index)
{
  void *ptr;

  if (index >= array->len)
    return NULL;

  ptr = array->data[index];
  memmove (array->data + index, array->data + index + 1, (array->len - index - 1) * sizeof (void *));
  array->len--;
  return ptr;
}

void
bt_ptr_array_remove (BtPtrArray *array,
                     const void *ptr)
{
  size_t i = 0;

  while (i < array->len)
    {
      if (array->data[i] == ptr)
        bt_ptr_array_remove_index (array, i);
      else
        i++;
    }
}

ptrdiff_t
bt_ptr_array_index (const BtPtrArray *array,
                    const void *ptr)
{
  for (size_t i = 0; i < array->len; i++)
    {
      if (array->data[i] == ptr)
        return (ptrdiff_t) i;
    }
  return -1;
}

void
bt_ptr_array_clear (BtPtrArray *array)
{
  free (array->data);
  array->data = NULL;
  array->len = 0;
  array->cap = 0;
}
