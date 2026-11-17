/*
 * Check JSONL output of the flags argument of clone, a flags value with a
 * group for the clone flags and a group for the exit signal.
 *
 * Copyright (c) 2026 The strace developers.
 * All rights reserved.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "tests.h"
#include "scno.h"

#if defined __NR_clone \
 && (defined __x86_64__ || defined __i386__ || defined __aarch64__)

# include "jsonl.h"

# include <signal.h>
# include <stdio.h>
# include <string.h>
# include <unistd.h>
# include <linux/sched.h>

# define RETVAL 42

static bool merged;

static void
print_child_stack(const char *side)
{
	jsonl_arg_open(1, "child_stack", side);
	jsonl_addr(NULL);
	jsonl_arg_close(side);
}

static void
print_flags(const char *side, const unsigned int flags,
	    const struct strval32 *flag_strs, const size_t n,
	    const unsigned int sig, const char *const sig_str)
{
	jsonl_arg_open(0, "flags", side);
	jsonl_flags_groups_open(flags | sig);
	if (flags) {
		jsonl_flags_group_open(flags, true);
		for (size_t i = 0; i < n; ++i)
			jsonl_flags_const(flag_strs[i].val, flag_strs[i].str,
					  !i);
		jsonl_flags_group_close();
	}
	if (sig || !flags) {
		jsonl_flags_group_open(sig, !flags);
		jsonl_flags_signal(sig, sig_str, true);
		jsonl_flags_group_close();
	}
	jsonl_flags_groups_close();
	jsonl_arg_close(side);
}

static void
test_clone(const struct strval32 *flag_strs, const size_t n,
	   const unsigned int sig, const char *const sig_str)
{
	const char *const side = merged ? "entry" : NULL;
	unsigned int flags = 0;

	for (size_t i = 0; i < n; ++i)
		flags |= flag_strs[i].val;

	if (!syscall(__NR_clone, flags | sig, 0, 0, 0, 0))
		_exit(0);

	if (merged) {
		jsonl_syscall_merged_open("clone", __NR_clone);
		print_flags(side, flags, flag_strs, n, sig, sig_str);
		printf(", ");
		print_child_stack(side);
	} else {
		jsonl_syscall_open("clone", __NR_clone, true);
		print_child_stack(side);
		printf(", ");
		print_flags(side, flags, flag_strs, n, sig, sig_str);
		printf("]}\n");
		jsonl_syscall_open("clone", __NR_clone, false);
	}
	printf("], ");
	jsonl_return_injected("tid", RETVAL);
	printf("}\n");
}

int
main(int argc, char *argv[])
{
	merged = argc > 1 && !strcmp(argv[1], "merged");

	static const struct strval32 fs_files[] = {
		{ ARG_STR(CLONE_FS) },
		{ ARG_STR(CLONE_FILES) },
	};

	test_clone(fs_files, ARRAY_SIZE(fs_files), SIGCHLD, "SIGCHLD");
	test_clone(NULL, 0, SIGCHLD, "SIGCHLD");
	test_clone(fs_files, 1, 0, NULL);
	test_clone(NULL, 0, 0, NULL);

	jsonl_exit_event(0);
	return 0;
}

#else

SKIP_MAIN_UNDEFINED("__NR_clone && (__x86_64__ || __i386__ || __aarch64__)")

#endif
