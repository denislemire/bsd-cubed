/* SPDX-License-Identifier: BSD-2-Clause */
#pragma once
#include <bsd3/sd-login.h>
#include <polkit/polkit.h>

/* Allocates the exact session ID or returns NULL for an unknown, stale or
 * unregistered subject. Callers must never substitute a user's other login. */
char *bsd3_polkit_session(PolkitSubject *);
