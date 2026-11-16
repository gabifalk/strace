/*
 * Copyright (c) 2015-2016 Dmitry V. Levin <ldv@strace.io>
 * Copyright (c) 2015-2026 The strace developers.
 * All rights reserved.
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "defs.h"

typedef kernel_ulong_t kernel_time_t;

#include DEF_MPERS_TYPE(kernel_time_t)

#include MPERS_DEFS

static void
print_time_result(struct tcb *const tcp, const unsigned long long val)
{
	const char *const str = sprinttime((kernel_time_t) tcp->u_rval);

	tprint_sysret_result_begin("time_t", val);
	if (str)
		tprints_sysret_result_note(str);
	tprint_sysret_result_end();
}

SYS_FUNC(time)
{
	if (exiting(tcp)) {
		kernel_time_t t;

		/* tloc */
		tprints_arg_name("tloc");
		if (!umove_or_printaddr(tcp, tcp->u_arg[0], &t)) {
			tprint_indirect_begin();
			tprint_time_t(sign_extend_unsigned_to_ll(t),
				      sprinttime(t));
			tprint_indirect_end();
		}

		if (!syserror(tcp)) {
			tcp->rval_result_printer = print_time_result;
			return RVAL_RESULT;
		}
	}

	return 0;
}
