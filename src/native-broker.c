/* SPDX-License-Identifier: BSD-2-Clause */
/* Root child of the rc launcher. No D-Bus, paths, environment or command
 * arguments supplied by clients. Keep machine-specific S0 explicitly opt-in. */
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/sysctl.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <errno.h>
#include <err.h>
#include <fcntl.h>
#include <poll.h>
#include <stdbool.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "native-power.h"
#include "native-wake.h"

#ifdef BSD3_NATIVE_TEST
#error Never link the real actuator to the test daemon
#endif

static bool
execute(const char *path, const char *flag)
{
	pid_t child = fork();
	if (child < 0)
		return (false);
	if (child == 0) {
		char *const env[] = { "PATH=/sbin:/bin:/usr/sbin:/usr/bin", NULL };
		closefrom(3);
		if (flag)
			execle(path, path, flag, "now", (char *)NULL, env);
		else
			execle(path, path, (char *)NULL, env);
		_exit(127);
	}
	int status;
	while (waitpid(child, &status, 0) < 0)
		if (errno != EINTR)
			return (false);
	return (WIFEXITED(status) && WEXITSTATUS(status) == 0);
}

#define HP_NEXT "debug.acpi.hp_idle_next"
static bool
button_ready(void)
{
	char kernel[256] = { 0 }, desc[256] = { 0 };
	int mib[CTL_MAXNAME] = { CTL_SYSCTL, CTL_SYSCTL_OIDDESCR };
	size_t n = CTL_MAXNAME - 2, len = sizeof(kernel);
	int next;
	if (sysctlbyname("kern.bootfile", kernel, &len, NULL, 0) ||
	    strncmp(kernel, "/boot/kernel.button/kernel", sizeof(kernel)) ||
	    sysctlnametomib(HP_NEXT, mib + 2, &n))
		return (false);
	len = sizeof(desc);
	if (sysctl(mib, n + 2, desc, &len, NULL, 0) ||
	    strncmp(desc, "Next HPBSD S0 idle: 0 normal, 1 bounded, 2 power button only",
	    sizeof(desc)))
		return (false);
	len = sizeof(next);
	return (!sysctlbyname(HP_NEXT, &next, &len, NULL, 0) &&
	    len == sizeof(next) && next == 0 && !access("/usr/sbin/zzz", X_OK));
}

static int
events(void)
{
	struct sockaddr_un addr = { .sun_family = AF_UNIX,
	    .sun_len = sizeof(addr), .sun_path = "/var/run/devd.seqpacket.pipe" };
	int fd = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0);
	/* devd disconnects a reader on the first full queue. Reserve room
	 * for the device burst while userspace is resuming. */
	int space = 256 * 1024;
	if (fd >= 0 && setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &space, sizeof(space)))
		warn("native sleep: using default devd receive buffer");
	if (fd >= 0 && connect(fd, (struct sockaddr *)&addr, sizeof(addr))) {
		close(fd);
		return (-1);
	}
	return (fd);
}

static int64_t
monotonic_ms(void)
{
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return ((int64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000);
}

/* zzz queues the transition. Only a subsequent ACPI Resume is a wake. */
static bool
button_sleep(void)
{
	int mode = 2;
	if (!button_ready()) {
		warnx("native sleep: S0 selector unavailable or busy");
		return (false);
	}
	int fd = events();
	if (fd < 0) {
		warn("native sleep: cannot subscribe to devd");
		return (false);
	}
	bool ok = false;
	if (sysctlbyname(HP_NEXT, NULL, NULL, &mode, sizeof(mode))) {
		warn("native sleep: setting selector");
		goto done;
	}
	if (!execute("/usr/sbin/zzz", NULL)) {
		warnx("native sleep: zzz failed");
		mode = 0;
		if (sysctlbyname(HP_NEXT, NULL, NULL, &mode, sizeof(mode)))
			warn("native sleep: resetting selector");
		goto done;
	}
	struct pollfd p = { .fd = fd, .events = POLLIN };
	struct native_wake_wait wait = native_wake_start(monotonic_ms(), 60000);
	for (;;) {
		char data[1024];
		int remaining = native_wake_remaining(&wait, monotonic_ms());
		if (!remaining) {
			warnx("native sleep: devd timeout");
			break;
		}
		int ready = poll(&p, 1, remaining < 1000 ? remaining : 1000);
		if (ready == 0 || (ready < 0 && errno == EINTR))
			continue;
		if (ready < 0) {
			warn("native sleep: devd poll failed");
			break;
		}
		ssize_t n = recv(fd, data, sizeof(data) - 1, MSG_DONTWAIT);
		if (n < 0 && (errno == EINTR || errno == EAGAIN))
			continue;
		if (n <= 0) {
			warnx("native sleep: devd stream lost before Resume");
			break;
		}
		data[n] = 0;
		const char prefix[] = "!system=ACPI subsystem=Resume ";
		if (!strncmp(data, prefix, sizeof(prefix) - 1)) {
			ok = button_ready();
			warnx("native sleep: ACPI Resume, selector ready=%d", ok);
			break;
		}
	}
done:
	close(fd);
	return (ok);
}

static bool
run_action(unsigned char action)
{
	switch (action) {
	case BSD3_OFF:
		return (execute("/sbin/shutdown", "-p"));
	case BSD3_REBOOT:
		return (execute("/sbin/shutdown", "-r"));
	case BSD3_SLEEP:
		return (button_sleep());
	default:
		return (false);
	}
}

void
bsd3_power_broker(int socket_fd, int allow_button)
{
	unsigned char mask = access("/sbin/shutdown", X_OK) ? 0 :
	    BSD3_OFF | BSD3_REBOOT;
	if (allow_button && button_ready()) {
		int fd = events();
		if (fd >= 0) {
			close(fd);
			mask |= BSD3_SLEEP;
		}
	}
	bsd3_power_serve(socket_fd, mask, run_action);
}
