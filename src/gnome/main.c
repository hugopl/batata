/* main.c - Batata GNOME frontend entry point.
 *
 * SPDX-License-Identifier: MIT
 */
#include <string.h>

#include "bt-application.h"

int
main (int argc,
      char **argv)
{
  g_autoptr (BtApplication) application = NULL;
  gboolean dropdown = FALSE;

  /* The application ID must be known before the command line is parsed. */
  for (int i = 1; i < argc; i++)
    {
      if (strcmp (argv[i], "--dropdown") == 0)
        dropdown = TRUE;
    }

  application = bt_application_new (dropdown);
  return g_application_run (G_APPLICATION (application), argc, argv);
}
