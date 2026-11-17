/*
 * Check JSONL output of capset: a capability set of two words is a flags
 * value with a group for each word, an empty set a flags value of no
 * flags.
 *
 * Copyright (c) 2026 The strace developers.
 * All rights reserved.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "tests.h"
#include "scno.h"

#if defined __NR_capset

# include "jsonl.h"

# include <errno.h>
# include <stdio.h>
# include <string.h>
# include <unistd.h>
# include <linux/capability.h>

static void
print_cap_set(const char *name, uint32_t lo, const char *lo_sym,
	      uint32_t hi, const char *hi_sym)
{
	printf("\"%s\": {", name);
	if (!lo && !hi) {
		jsonl_flags_open(0);
		jsonl_flags_close();
	} else {
		jsonl_flags_groups_open((uint64_t) hi << 32 | lo);
		jsonl_flags_group_open(lo, true);
		jsonl_flags_const(lo, lo_sym, true);
		jsonl_flags_group_close();
		jsonl_flags_group_open(hi, false);
		jsonl_flags_const(hi, hi_sym, true);
		jsonl_flags_group_close();
		jsonl_flags_groups_close();
	}
	printf("}");
}

int
main(int argc, char *argv[])
{
	const bool merged = argc > 1 && !strcmp(argv[1], "merged");
	const char *const side = merged ? "entry" : NULL;
	struct __user_cap_header_struct hdr = {
		.version = _LINUX_CAPABILITY_VERSION_3,
	};
	struct __user_cap_data_struct data[2] = {
		{ .effective = 1U << CAP_DAC_OVERRIDE,
		  .permitted = 1U << CAP_DAC_READ_SEARCH },
		{ .effective = 1U << (CAP_WAKE_ALARM - 32),
		  .permitted = 1U << (CAP_BLOCK_SUSPEND - 32) },
	};

	long rc = syscall(__NR_capset, &hdr, data);
	if (rc != -1 || errno != EPERM)
		perror_msg_and_skip("capset");

	if (merged)
		jsonl_syscall_merged_open("capset", __NR_capset);
	else
		jsonl_syscall_open("capset", __NR_capset, true);
	jsonl_arg_open(0, "hdrp", side);
	printf("\"type\": \"struct\", \"fields\": {\"version\": {");
	jsonl_const(_LINUX_CAPABILITY_VERSION_3, true,
		    "_LINUX_CAPABILITY_VERSION_3", NULL);
	printf("}, \"pid\": {\"type\": \"tgid\", \"raw\": \"0\"}}");
	jsonl_arg_close(side);
	printf(", ");
	jsonl_arg_open(1, "datap", side);
	printf("\"type\": \"struct\", \"fields\": {");
	print_cap_set("effective", data[0].effective, "1<<CAP_DAC_OVERRIDE",
		      data[1].effective, "1<<CAP_WAKE_ALARM");
	printf(", ");
	print_cap_set("permitted", data[0].permitted, "1<<CAP_DAC_READ_SEARCH",
		      data[1].permitted, "1<<CAP_BLOCK_SUSPEND");
	printf(", ");
	print_cap_set("inheritable", 0, NULL, 0, NULL);
	printf("}");
	jsonl_arg_close(side);
	if (!merged) {
		printf("]}\n");
		jsonl_syscall_open("capset", __NR_capset, false);
	}
	printf("], ");
	jsonl_return("decimal", rc);
	printf("}\n");

	jsonl_exit_event(0);
	return 0;
}

#else

SKIP_MAIN_UNDEFINED("__NR_capset")

#endif
