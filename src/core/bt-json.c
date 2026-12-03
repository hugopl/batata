/* bt-json.c
 *
 * SPDX-License-Identifier: MIT
 */
#include "bt-json.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bt-utils.h"

#define MAX_DEPTH 64

typedef struct {
  const char *start;
  const char *pos;
  char       *error;
} Parser;

static BtJson *parse_value (Parser *parser, int depth);

static void
set_error (Parser *parser,
           const char *message)
{
  BtStrBuf buf;

  if (parser->error)
    return;

  bt_strbuf_init (&buf);
  bt_strbuf_printf (&buf, "%s at offset %ld", message, (long) (parser->pos - parser->start));
  parser->error = bt_strbuf_steal (&buf);
}

static void
skip_spaces (Parser *parser)
{
  while (*parser->pos == ' ' || *parser->pos == '\t' || *parser->pos == '\n' || *parser->pos == '\r')
    parser->pos++;
}

static BtJson *
json_new (BtJsonType type)
{
  BtJson *json = bt_malloc0 (sizeof (BtJson));

  json->type = type;
  return json;
}

static int
hex_value (char c)
{
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return -1;
}

static bool
parse_hex4 (Parser *parser,
            uint32_t *value)
{
  *value = 0;
  for (int i = 0; i < 4; i++)
    {
      int digit = hex_value (parser->pos[i]);

      if (digit < 0)
        {
          set_error (parser, "Invalid unicode escape");
          return false;
        }
      *value = (*value << 4) | (uint32_t) digit;
    }
  parser->pos += 4;
  return true;
}

static void
append_utf8 (BtStrBuf *buf,
             uint32_t cp)
{
  if (cp < 0x80)
    {
      bt_strbuf_append_c (buf, (char) cp);
    }
  else if (cp < 0x800)
    {
      bt_strbuf_append_c (buf, (char) (0xC0 | (cp >> 6)));
      bt_strbuf_append_c (buf, (char) (0x80 | (cp & 0x3F)));
    }
  else if (cp < 0x10000)
    {
      bt_strbuf_append_c (buf, (char) (0xE0 | (cp >> 12)));
      bt_strbuf_append_c (buf, (char) (0x80 | ((cp >> 6) & 0x3F)));
      bt_strbuf_append_c (buf, (char) (0x80 | (cp & 0x3F)));
    }
  else
    {
      bt_strbuf_append_c (buf, (char) (0xF0 | (cp >> 18)));
      bt_strbuf_append_c (buf, (char) (0x80 | ((cp >> 12) & 0x3F)));
      bt_strbuf_append_c (buf, (char) (0x80 | ((cp >> 6) & 0x3F)));
      bt_strbuf_append_c (buf, (char) (0x80 | (cp & 0x3F)));
    }
}

static char *
parse_string_literal (Parser *parser)
{
  BtStrBuf buf;

  if (*parser->pos != '"')
    {
      set_error (parser, "Expected string");
      return NULL;
    }
  parser->pos++;

  bt_strbuf_init (&buf);
  bt_strbuf_append (&buf, "");
  while (*parser->pos != '"')
    {
      char c = *parser->pos;

      if (c == '\0' || (unsigned char) c < 0x20)
        {
          set_error (parser, "Unterminated string");
          bt_strbuf_clear (&buf);
          return NULL;
        }

      parser->pos++;
      if (c != '\\')
        {
          bt_strbuf_append_c (&buf, c);
          continue;
        }

      c = *parser->pos++;
      switch (c)
        {
        case '"':
        case '\\':
        case '/':
          bt_strbuf_append_c (&buf, c);
          break;
        case 'b':
          bt_strbuf_append_c (&buf, '\b');
          break;
        case 'f':
          bt_strbuf_append_c (&buf, '\f');
          break;
        case 'n':
          bt_strbuf_append_c (&buf, '\n');
          break;
        case 'r':
          bt_strbuf_append_c (&buf, '\r');
          break;
        case 't':
          bt_strbuf_append_c (&buf, '\t');
          break;
        case 'u':
          {
            uint32_t cp;

            if (!parse_hex4 (parser, &cp))
              {
                bt_strbuf_clear (&buf);
                return NULL;
              }
            if (cp >= 0xD800 && cp <= 0xDBFF && parser->pos[0] == '\\' && parser->pos[1] == 'u')
              {
                uint32_t low;

                parser->pos += 2;
                if (!parse_hex4 (parser, &low))
                  {
                    bt_strbuf_clear (&buf);
                    return NULL;
                  }
                cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
              }
            append_utf8 (&buf, cp);
            break;
          }
        default:
          set_error (parser, "Invalid escape sequence");
          bt_strbuf_clear (&buf);
          return NULL;
        }
    }
  parser->pos++;
  return bt_strbuf_steal (&buf);
}

static BtJson *
parse_array (Parser *parser,
             int depth)
{
  BtJson *array = json_new (BT_JSON_ARRAY);
  size_t cap = 0;

  parser->pos++; /* [ */
  skip_spaces (parser);
  if (*parser->pos == ']')
    {
      parser->pos++;
      return array;
    }

  for (;;)
    {
      BtJson *item = parse_value (parser, depth + 1);

      if (item == NULL)
        goto error;

      if (array->len == cap)
        {
          cap = cap ? cap * 2 : 8;
          array->items = bt_realloc (array->items, cap * sizeof (BtJson *));
        }
      array->items[array->len++] = item;

      skip_spaces (parser);
      if (*parser->pos == ',')
        {
          parser->pos++;
          continue;
        }
      if (*parser->pos == ']')
        {
          parser->pos++;
          return array;
        }
      set_error (parser, "Expected ',' or ']'");
      goto error;
    }

error:
  bt_json_free (array);
  return NULL;
}

static BtJson *
parse_object (Parser *parser,
              int depth)
{
  BtJson *object = json_new (BT_JSON_OBJECT);
  size_t cap = 0;

  parser->pos++; /* { */
  skip_spaces (parser);
  if (*parser->pos == '}')
    {
      parser->pos++;
      return object;
    }

  for (;;)
    {
      char *key;
      BtJson *value;

      skip_spaces (parser);
      key = parse_string_literal (parser);
      if (key == NULL)
        goto error;

      skip_spaces (parser);
      if (*parser->pos != ':')
        {
          free (key);
          set_error (parser, "Expected ':'");
          goto error;
        }
      parser->pos++;

      value = parse_value (parser, depth + 1);
      if (value == NULL)
        {
          free (key);
          goto error;
        }

      if (object->len == cap)
        {
          cap = cap ? cap * 2 : 8;
          object->items = bt_realloc (object->items, cap * sizeof (BtJson *));
          object->keys = bt_realloc (object->keys, cap * sizeof (char *));
        }
      object->keys[object->len] = key;
      object->items[object->len] = value;
      object->len++;

      skip_spaces (parser);
      if (*parser->pos == ',')
        {
          parser->pos++;
          continue;
        }
      if (*parser->pos == '}')
        {
          parser->pos++;
          return object;
        }
      set_error (parser, "Expected ',' or '}'");
      goto error;
    }

error:
  bt_json_free (object);
  return NULL;
}

static BtJson *
parse_number (Parser *parser)
{
  char *end = NULL;
  double value = strtod (parser->pos, &end);
  BtJson *json;

  if (end == parser->pos)
    {
      set_error (parser, "Invalid value");
      return NULL;
    }
  parser->pos = end;
  json = json_new (BT_JSON_NUMBER);
  json->number = value;
  return json;
}

static BtJson *
parse_value (Parser *parser,
             int depth)
{
  BtJson *json;

  if (depth > MAX_DEPTH)
    {
      set_error (parser, "Too deep");
      return NULL;
    }

  skip_spaces (parser);
  switch (*parser->pos)
    {
    case '{':
      return parse_object (parser, depth);
    case '[':
      return parse_array (parser, depth);
    case '"':
      {
        char *str = parse_string_literal (parser);

        if (str == NULL)
          return NULL;
        json = json_new (BT_JSON_STRING);
        json->string = str;
        return json;
      }
    case 't':
      if (strncmp (parser->pos, "true", 4) == 0)
        {
          parser->pos += 4;
          json = json_new (BT_JSON_BOOLEAN);
          json->boolean = true;
          return json;
        }
      break;
    case 'f':
      if (strncmp (parser->pos, "false", 5) == 0)
        {
          parser->pos += 5;
          return json_new (BT_JSON_BOOLEAN);
        }
      break;
    case 'n':
      if (strncmp (parser->pos, "null", 4) == 0)
        {
          parser->pos += 4;
          return json_new (BT_JSON_NULL);
        }
      break;
    default:
      if (*parser->pos == '-' || (*parser->pos >= '0' && *parser->pos <= '9'))
        return parse_number (parser);
      break;
    }

  set_error (parser, "Invalid value");
  return NULL;
}

BtJson *
bt_json_parse (const char *text,
               char **error)
{
  Parser parser = { text, text, NULL };
  BtJson *json = parse_value (&parser, 0);

  if (json)
    {
      skip_spaces (&parser);
      if (*parser.pos != '\0')
        {
          set_error (&parser, "Trailing garbage");
          bt_json_free (json);
          json = NULL;
        }
    }

  if (error)
    *error = parser.error;
  else
    free (parser.error);
  return json;
}

void
bt_json_free (BtJson *json)
{
  if (json == NULL)
    return;

  for (size_t i = 0; i < json->len; i++)
    {
      bt_json_free (json->items[i]);
      if (json->keys)
        free (json->keys[i]);
    }
  free (json->items);
  free (json->keys);
  free (json->string);
  free (json);
}

const BtJson *
bt_json_object_get (const BtJson *object,
                    const char *key)
{
  if (object == NULL || object->type != BT_JSON_OBJECT)
    return NULL;

  for (size_t i = 0; i < object->len; i++)
    {
      if (strcmp (object->keys[i], key) == 0)
        return object->items[i];
    }
  return NULL;
}

const char *
bt_json_object_get_string (const BtJson *object,
                           const char *key)
{
  const BtJson *value = bt_json_object_get (object, key);

  return value && value->type == BT_JSON_STRING ? value->string : NULL;
}
