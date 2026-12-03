/* bt-test.h - Tiny test harness for the portable core, no dependencies.
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef void (*BtTestFunc) (void);

static int bt_test_failures;
static int bt_test_current_failed;

#define BT_ASSERT(expr)                                                              \
  do {                                                                               \
    if (!(expr))                                                                     \
      {                                                                              \
        fprintf (stderr, "  %s:%d: assertion failed: %s\n", __FILE__, __LINE__, #expr); \
        bt_test_current_failed = 1;                                                  \
        return;                                                                      \
      }                                                                              \
  } while (0)

#define BT_ASSERT_STR(actual_expr, expected)                                            \
  do {                                                                                  \
    char *bt_actual_ = (actual_expr);                                                   \
    const char *bt_expected_ = (expected);                                              \
    if (strcmp (bt_actual_ ? bt_actual_ : "(null)", bt_expected_) != 0)                 \
      {                                                                                 \
        fprintf (stderr, "  %s:%d: %s\n    expected: %s\n    actual:   %s\n",            \
                 __FILE__, __LINE__, #actual_expr, bt_expected_, bt_actual_);           \
        free (bt_actual_);                                                              \
        bt_test_current_failed = 1;                                                     \
        return;                                                                         \
      }                                                                                 \
    free (bt_actual_);                                                                  \
  } while (0)

static inline void
bt_test_run (const char *name,
             BtTestFunc func)
{
  bt_test_current_failed = 0;
  func ();
  if (bt_test_current_failed)
    bt_test_failures++;
  fprintf (stderr, "%s %s\n", bt_test_current_failed ? "FAIL" : "ok  ", name);
}

#define BT_TEST(func) bt_test_run (#func, func)

static inline int
bt_test_finish (void)
{
  if (bt_test_failures)
    fprintf (stderr, "%d test(s) failed.\n", bt_test_failures);
  return bt_test_failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
