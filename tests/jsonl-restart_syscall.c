/*
 * Check JSONL output of restart_syscall: the syscall it resumes is a
 * syscall value in its "interrupted" pseudo-argument.
 *
 * Copyright (c) 2026 The strace developers.
 * All rights reserved.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "tests.h"
#include "scno.h"

#if defined __NR_restart_syscall && defined __NR_clock_nanosleep \
 && ((defined __x86_64__ && !defined __ILP32__) || defined __aarch64__)

# include "jsonl.h"

# include <signal.h>
# include <stdio.h>
# include <string.h>
# include <time.h>
# include <unistd.h>
# include <sys/time.h>

# ifndef ERESTART_RESTARTBLOCK
#  define ERESTART_RESTARTBLOCK 516
# endif

int
main(int argc, char *argv[])
{
	const bool merged = argc > 1 && !strcmp(argv[1], "merged");
	const char *const side = merged ? "entry" : NULL;
	const sigset_t set = {};
	const struct sigaction act = { .sa_handler = SIG_IGN };
	const struct itimerval itv = { .it_value.tv_usec = 11111 };
	const struct timespec req = { .tv_nsec = 222222222 };

	if (sigaction(SIGALRM, &act, NULL))
		perror_msg_and_fail("sigaction");
	if (sigprocmask(SIG_SETMASK, &set, NULL))
		perror_msg_and_fail("sigprocmask");
	if (setitimer(ITIMER_REAL, &itv, NULL))
		perror_msg_and_skip("setitimer");
	if (syscall(__NR_clock_nanosleep, CLOCK_REALTIME, 0, &req, NULL))
		perror_msg_and_fail("clock_nanosleep");

	if (merged)
		jsonl_syscall_merged_open("clock_nanosleep",
					  __NR_clock_nanosleep);
	else
		jsonl_syscall_open("clock_nanosleep", __NR_clock_nanosleep,
				   true);
	jsonl_arg_open(0, "clockid", side);
	jsonl_const(CLOCK_REALTIME, false, "CLOCK_REALTIME", NULL);
	jsonl_arg_close(side);
	printf(", ");
	jsonl_arg_open(1, "flags", side);
	jsonl_flags_open(0);
	jsonl_flags_close();
	jsonl_arg_close(side);
	printf(", ");
	jsonl_arg_open(2, "request", side);
	jsonl_timespec(req.tv_sec, req.tv_nsec);
	jsonl_arg_close(side);
	if (merged) {
		printf(", ");
	} else {
		printf("]}\n");
		jsonl_syscall_open("clock_nanosleep", __NR_clock_nanosleep,
				   false);
	}
	jsonl_arg_open(3, "remain", merged ? "exit" : NULL);
	jsonl_addr(NULL);
	jsonl_arg_close(merged ? "exit" : NULL);
	printf("], \"return\": {\"type\": \"interrupted\","
	       " \"errno\": {\"type\": \"errno\", \"raw\": \"%d\","
	       " \"sym\": \"ERESTART_RESTARTBLOCK\","
	       " \"strerror\": \"Interrupted by signal\"}}}\n",
	       ERESTART_RESTARTBLOCK);

	if (merged)
		jsonl_syscall_merged_open("restart_syscall",
					  __NR_restart_syscall);
	else
		jsonl_syscall_open("restart_syscall", __NR_restart_syscall,
				   true);
	jsonl_arg_open(0, "interrupted", side);
	printf("\"type\": \"syscall\", \"name\": \"clock_nanosleep\","
	       " \"scno\": \"%d\", \"personality\": %d",
	       __NR_clock_nanosleep, JSONL_PERSONALITY);
	jsonl_arg_close(side);
	if (!merged) {
		printf("]}\n");
		jsonl_syscall_open("restart_syscall", __NR_restart_syscall,
				   false);
	}
	printf("], ");
	jsonl_return("unsigned", 0);
	printf("}\n");

	jsonl_exit_event(0);
	return 0;
}

#else

SKIP_MAIN_UNDEFINED("__NR_restart_syscall && __NR_clock_nanosleep")

#endif
