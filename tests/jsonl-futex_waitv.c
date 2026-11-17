/*
 * Check JSONL output of futex_waitv with more waiters than FUTEX_WAITV_MAX:
 * the waiters array holds FUTEX_WAITV_MAX elements and is truncated.
 *
 * Copyright (c) 2026 The strace developers.
 * All rights reserved.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "tests.h"
#include "scno.h"

#if defined __NR_futex_waitv

# include "jsonl.h"

# include <errno.h>
# include <stdio.h>
# include <string.h>
# include <time.h>
# include <unistd.h>
# include <linux/futex.h>

static void
print_waiter(const struct futex_waitv *w, bool first)
{
	printf("%s{", first ? "" : ", ");
	jsonl_struct_open();
	jsonl_field_open("val", true);
	jsonl_hex(w->val);
	jsonl_field_close();
	jsonl_field_open("uaddr", false);
	jsonl_addr((void *) (uintptr_t) w->uaddr);
	jsonl_field_close();
	jsonl_field_open("flags", false);
	jsonl_flags_open(w->flags);
	jsonl_flags_const(FUTEX2_SIZE_U32, "FUTEX2_SIZE_U32", true);
	jsonl_flags_const(FUTEX2_PRIVATE, "FUTEX2_PRIVATE", false);
	jsonl_flags_close();
	jsonl_field_close();
	jsonl_struct_close();
	printf("}");
}

int
main(int argc, char *argv[])
{
	const bool merged = argc > 1 && !strcmp(argv[1], "merged");
	const char *const side = merged ? "entry" : NULL;
	const unsigned int nr = FUTEX_WAITV_MAX + 1;
	TAIL_ALLOC_OBJECT_CONST_ARR(uint32_t, futexes, nr);
	TAIL_ALLOC_OBJECT_CONST_ARR(struct futex_waitv, waiters, nr);

	for (unsigned int i = 0; i < nr; ++i) {
		futexes[i] = i;
		waiters[i].val = i;
		waiters[i].uaddr = (uintptr_t) &futexes[i];
		waiters[i].flags = FUTEX2_SIZE_U32 | FUTEX2_PRIVATE;
		waiters[i].__reserved = 0;
	}

	long rc = syscall(__NR_futex_waitv, waiters, nr, 0, NULL,
			  CLOCK_MONOTONIC);

	if (merged)
		jsonl_syscall_merged_open("futex_waitv", __NR_futex_waitv);
	else
		jsonl_syscall_open("futex_waitv", __NR_futex_waitv, true);
	jsonl_arg_open(0, "waiters", side);
	jsonl_array_open();
	for (unsigned int i = 0; i < FUTEX_WAITV_MAX; ++i)
		print_waiter(&waiters[i], i == 0);
	printf("]");
	jsonl_truncated();
	jsonl_arg_close(side);
	printf(", ");
	jsonl_arg_open(1, "nr_futexes", side);
	jsonl_unsigned(nr);
	jsonl_arg_close(side);
	printf(", ");
	jsonl_arg_open(2, "flags", side);
	jsonl_hex(0);
	jsonl_arg_close(side);
	printf(", ");
	jsonl_arg_open(3, "timeout", side);
	jsonl_addr(NULL);
	jsonl_arg_close(side);
	printf(", ");
	jsonl_arg_open(4, "clockid", side);
	jsonl_const(CLOCK_MONOTONIC, true, "CLOCK_MONOTONIC", NULL);
	jsonl_arg_close(side);
	if (!merged) {
		printf("]}\n");
		jsonl_syscall_open("futex_waitv", __NR_futex_waitv, false);
	}
	printf("], ");
	jsonl_return("decimal", rc);
	printf("}\n");

	jsonl_exit_event(0);
	return 0;
}

#else

SKIP_MAIN_UNDEFINED("__NR_futex_waitv")

#endif
