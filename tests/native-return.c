/* SPDX-License-Identifier: BSD-2-Clause */
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <sys/consio.h>
#include <assert.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <unistd.h>
#include "native-display.h"
#include "native-registry.h"
#include "bsd3/vt.h"

static int active = 10, index_number = 9, mode = VT_PROCESS;
static int registered = 1, switches, descriptors, uid, failure;

static int
open_target(const char *path, int flags)
{
	assert(!strcmp(path, "/dev/ttyv8"));
	assert(flags & O_NOCTTY);
	descriptors++;
	return (42);
}

static int
query(int fd, unsigned long request, ...)
{
	va_list ap;
	assert(fd == 42);
	va_start(ap, request);
	if (request == VT_GETMODE)
		va_arg(ap, struct vt_mode *)->mode = mode;
	else if (request == VT_GETINDEX)
		*va_arg(ap, int *) = index_number;
	else if (request == VT_GETACTIVE)
		*va_arg(ap, int *) = active;
	else
		assert(0);
	va_end(ap);
	return (0);
}

int
bsd3_native_greeter_at(unsigned vt)
{
	assert(vt == 9);
	return (registered);
}

int
bsd3_vt_activate(int fd, int vt)
{
	assert(fd == 42 && vt == 9);
	switches++;
	errno = failure;
	return (failure ? -1 : 0);
}

#define getuid() uid
#define geteuid() uid
#define open open_target
#define close(fd) do { assert((fd) == 42); descriptors--; } while (0)
#define fstat(fd, st) ((st)->st_mode = S_IFCHR, 0)
#define ioctl query
#include "../src/native-return.c"

int
main(void)
{
	g_unsetenv("DBUS_SYSTEM_BUS_ADDRESS");
	assert(bsd3_return_to_greeter(9, 10) == 0 && switches == 1);
	active = 2;
	assert(bsd3_return_to_greeter(9, 10) == 0 && switches == 1);
	active = 10;
	registered = 0;
	assert(bsd3_return_to_greeter(9, 10) == -EBUSY);
	mode = VT_AUTO;
	assert(bsd3_return_to_greeter(9, 10) == 0 && switches == 2);
	registered = -EBUSY;
	assert(bsd3_return_to_greeter(9, 10) == -EBUSY);
	registered = -EIO;
	assert(bsd3_return_to_greeter(9, 10) == -EIO);
	registered = 1;
	index_number = 8;
	assert(bsd3_return_to_greeter(9, 10) == -ENOTTY);
	index_number = 9;
	assert(bsd3_return_to_greeter(9, 9) == -EINVAL);
	uid = 1;
	assert(bsd3_return_to_greeter(9, 10) == -EPERM);
	uid = 0;
	failure = ETIMEDOUT;
	assert(bsd3_return_to_greeter(9, 10) == -ETIMEDOUT);
	assert(switches == 3 && descriptors == 0);
	puts("PASS retained greeter, fresh VT, recovery console and refusal paths");
	return (0);
}
