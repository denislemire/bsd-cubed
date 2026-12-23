/* SPDX-License-Identifier: BSD-2-Clause */
/* Read-only diagnostic. Process names select candidates for the report only.
 * Never use this heuristic for registration or authorization. */
#include <sys/types.h>
#include <sys/user.h>
#include <sys/procctl.h>
#include <libutil.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int
supervised(const struct kinfo_proc *shell)
{
	pid_t pid = shell->ki_reaper;
	for (unsigned depth = 0; depth < 32 && pid > 1; depth++) {
		struct procctl_reaper_status status = { 0 };
		struct kinfo_proc *k = kinfo_getproc(pid);
		if (!k)
			return (0);
		int same = shell->ki_uid == k->ki_uid && shell->ki_jid == k->ki_jid;
		int match = !strcmp(k->ki_comm, "bsd3-user-session");
		pid_t next = k->ki_reaper;
		free(k);
		if (!same)
			return (0);
		if (match)
			return (!procctl(P_PID, pid, PROC_REAP_STATUS, &status) &&
			    (status.rs_flags & REAPER_STATUS_OWNED));
		pid = next;
	}
	return (0);
}

int
main(void)
{
	int count, shells = 0, matches = 0;
	struct kinfo_proc *procs = kinfo_getallproc(&count);
	if (!procs) {
		perror("kinfo_getallproc");
		return (1);
	}
	for (int i = 0; i < count; i++) {
		if (strcmp(procs[i].ki_comm, "gnome-shell"))
			continue;
		shells++;
		matches += supervised(&procs[i]);
	}
	free(procs);
	printf("Visible GNOME Shell processes: %d, BSD3 reaper matches: %d\n",
	    shells, matches);
	return (!shells || matches != shells);
}
