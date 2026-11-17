/*
 * Check JSONL output of a syscall delayed by injection: the "delayed"
 * marker of the event.
 *
 * Copyright (c) 2026 The strace developers.
 * All rights reserved.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "tests.h"
#include "scno.h"

#if defined __NR_sched_yield

# include "jsonl.h"

# include <stdio.h>
# include <string.h>
# include <unistd.h>

int
main(int argc, char *argv[])
{
	const bool merged = argc > 1 && !strcmp(argv[1], "merged");

	long rc = syscall(__NR_sched_yield);

	if (merged) {
		jsonl_syscall_merged_open("sched_yield", __NR_sched_yield);
	} else {
		jsonl_syscall_open("sched_yield", __NR_sched_yield, true);
		printf("]}\n");
		jsonl_syscall_open("sched_yield", __NR_sched_yield, false);
	}
	printf("], ");
	jsonl_return("unsigned", rc);
	printf(", \"delayed\": true}\n");

	jsonl_exit_event(0);
	return 0;
}

#else

SKIP_MAIN_UNDEFINED("__NR_sched_yield")

#endif
