/* SPDX-License-Identifier: BSD-2-Clause */
#ifndef BSD3_NATIVE_DISPLAY_H
#define BSD3_NATIVE_DISPLAY_H
#include <sys/types.h>
#include <gio/gio.h>

/* Return to the initial VT after logout. Zero includes an intervening
 * console switch. Negative errno on failure. No descriptor is retained. */
int bsd3_return_to_greeter(unsigned initial, unsigned departing);

/* Root display worker, after PAM session open and before the session fork.
 * Caller keeps the returned connection through logout and g_free()s the
 * session ID. VT fd and PAM runtime path are borrowed. Failure returns NULL
 * with GError and leaves the output untouched. */
GDBusConnection *bsd3_open_native_display(uid_t, const char *, int, unsigned,
    const char *, char **, GError **);
#endif
