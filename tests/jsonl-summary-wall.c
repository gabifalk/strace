/*
 * Check JSONL output of the -c summary with wall clock columns: the
 * wall_total, wall_min, wall_max, and wall_avg fields of the rows.
 *
 * Copyright (c) 2026 The strace developers.
 * All rights reserved.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "tests.h"
#include "scno.h"

#if defined __NR_chdir

# include "jsonl.h"

# include <stdio.h>
# include <unistd.h>

static void
print_row(const char *syscall, unsigned int calls, unsigned int errors)
{
	if (syscall)
		printf("{\"event\": \"summary\", ");
	else
		printf("{\"event\": \"summary_total\", ");
	printf("\"personality\": %u, ", JSONL_PERSONALITY);
	printf("\"columns\": [\"syscall\", \"calls\", \"wall_total\","
	       " \"wall_avg\"], ");
	if (syscall)
		printf("\"syscall\": \"%s\", ", syscall);
	printf("\"calls\": \"%u\", \"errors\": \"%u\", "
	       "\"time_percent\": \"%s\", \"total_time\": \"N\", "
	       "\"avg_time\": \"N\", \"min_time\": \"N\", \"max_time\": \"N\", "
	       "\"wall_total\": \"N\", \"wall_min\": \"N\", "
	       "\"wall_max\": \"N\", \"wall_avg\": \"N\"}\n",
	       calls, errors, syscall ? "N" : "100.00");
}

int
main(void)
{
	syscall(__NR_chdir, ".");
	syscall(__NR_chdir, "");

	print_row("chdir", 2, 1);
	print_row(NULL, 2, 1);

	return 0;
}

#else

SKIP_MAIN_UNDEFINED("__NR_chdir")

#endif
