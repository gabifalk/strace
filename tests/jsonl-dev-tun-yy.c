/*
 * Check JSONL output of the fd_info of a /dev/net/tun descriptor with -yy:
 * the name of the interface attached to it is emitted as tun_iface.
 *
 * Copyright (c) 2026 The strace developers.
 * All rights reserved.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "tests.h"
#include "jsonl.h"
#include "scno.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <net/if.h>
#include <linux/if_tun.h>
#include <linux/sched.h>

static bool
fdinfo_has_iff(int fd)
{
	char fdinfo[sizeof("/proc/self/fdinfo/") + sizeof(int) * 3];
	snprintf(fdinfo, sizeof(fdinfo), "/proc/self/fdinfo/%d", fd);

	FILE *fp = fopen(fdinfo, "r");
	if (!fp)
		return false;

	char line[256];
	bool found = false;
	while (!found && fgets(line, sizeof(line), fp))
		found = !strncmp(line, "iff:\t", 5);
	fclose(fp);
	return found;
}

int
main(int argc, char *argv[])
{
	const bool merged = argc > 1 && !strcmp(argv[1], "merged");
	const char *const side = merged ? "entry" : NULL;
	static const char dev_tun[] = "/dev/net/tun";
	static const char *const names[] = { "stracetun0", "tun<>\\" };

	(void) syscall(__NR_unshare, CLONE_NEWUSER);
	if (syscall(__NR_unshare, CLONE_NEWNET) < 0)
		perror_msg_and_skip("unshare(CLONE_NEWNET)");

	for (unsigned int i = 0; i < ARRAY_SIZE(names); ++i) {
		int fd = open(dev_tun, O_RDWR);
		if (fd < 0)
			perror_msg_and_skip("open: %s", dev_tun);

		struct stat st;
		if (fstat(fd, &st) < 0)
			perror_msg_and_skip("fstat: %s", dev_tun);

		char *path = get_fd_path(fd);
		struct ifreq ifr = { .ifr_flags = IFF_TUN };
		strncpy(ifr.ifr_name, names[i], sizeof(ifr.ifr_name) - 1);

		if (ioctl(fd, TUNSETIFF, &ifr) < 0) {
			if (!i)
				perror_msg_and_skip("ioctl: TUNSETIFF");
			perror_msg_and_fail("ioctl: TUNSETIFF: %s", names[i]);
		}
		if (!fdinfo_has_iff(fd))
			error_msg_and_skip("no iff in fdinfo");

		long rc = syscall(__NR_close, fd);

		if (merged)
			jsonl_syscall_merged_open("close", __NR_close);
		else
			jsonl_syscall_open("close", __NR_close, true);
		jsonl_arg_open(0, "fd", side);
		printf("\"type\": \"fd\", \"raw\": \"%d\","
		       " \"fd_info\": {\"type\": \"dev_info\", \"path\": ", fd);
		jsonl_bytes(path);
		printf(", \"kind\": \"char\", \"dev\": {\"type\": \"dev_t\","
		       " \"raw\": \"%#llx\", \"major\": \"%u\","
		       " \"minor\": \"%u\"}, \"tun_iface\": ",
		       (unsigned long long) st.st_rdev,
		       major(st.st_rdev), minor(st.st_rdev));
		jsonl_bytes(names[i]);
		printf("}");
		jsonl_arg_close(side);
		if (!merged) {
			printf("]}\n");
			jsonl_syscall_open("close", __NR_close, false);
		}
		printf("], ");
		jsonl_return("decimal", rc);
		printf("}\n");
		free(path);
	}

	jsonl_exit_event(0);
	return 0;
}
