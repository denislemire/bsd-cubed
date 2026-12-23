/* SPDX-License-Identifier: BSD-2-Clause */
/* Private lab only. Model changing wall-clock offsets without setting time. */
#include <sys/types.h>
#include <sys/user.h>
#include <dlfcn.h>
#include <libutil.h>
#include <stdlib.h>

struct kinfo_proc *
kinfo_getproc(pid_t pid)
{
	static unsigned offset;
	struct kinfo_proc *(*next)(pid_t) = dlsym(RTLD_NEXT, "kinfo_getproc");
	if (!next)
		abort();
	struct kinfo_proc *k = next(pid);
	if (k)
		k->ki_start.tv_sec += ++offset;
	return (k);
}
