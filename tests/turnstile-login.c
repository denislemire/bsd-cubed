/* SPDX-License-Identifier: BSD-2-Clause */
/* Only in a disposable root with a session-only turnstile-test policy. */
#include <security/pam_appl.h>
#include <security/openpam.h>
#include <err.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void
check(pam_handle_t *pamh, int status)
{
	if (status != PAM_SUCCESS)
		errx(1, "%s", pam_strerror(pamh, status));
}

int
main(int argc, char **argv)
{
	struct pam_conv conv = { openpam_ttyconv, NULL };
	pam_handle_t *pamh = NULL;
	int status;

	if (argc != 2 || geteuid() != 0)
		errx(64, "usage as root: turnstile-login username");
	status = pam_start("turnstile-test", argv[1], &conv, &pamh);
	check(pamh, status);
	check(pamh, pam_putenv(pamh, "XDG_RUNTIME_DIR=/test-runtime"));
	check(pamh, pam_putenv(pamh, "DBUS_SESSION_BUS_ADDRESS=unix:path=/test"));
	check(pamh, pam_open_session(pamh, 0));
	if (strcmp(pam_getenv(pamh, "XDG_RUNTIME_DIR"), "/test-runtime") ||
	    strcmp(pam_getenv(pamh, "DBUS_SESSION_BUS_ADDRESS"), "unix:path=/test"))
		errx(1, "login environment changed");
	puts("ready");
	fflush(stdout);
	(void)getchar();
	check(pamh, pam_close_session(pamh, 0));
	return (pam_end(pamh, PAM_SUCCESS) == PAM_SUCCESS ? 0 : 1);
}
