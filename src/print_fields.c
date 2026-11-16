/*
 * Copyright (c) 2016-2017 Dmitry V. Levin <ldv@strace.io>
 * Copyright (c) 2017-2026 The strace developers.
 * All rights reserved.
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "defs.h"
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include "color.h"
#include "hyperlink.h"
#include "print_fields.h"
#include "print_utils.h"
#include "static_assert.h"
#include "wait.h"
#include "xstring.h"

/*
 * Group printers by purpose and keep begin/next/end families together.
 * When adding or moving a non-static printer, update its declaration
 * in print_fields.h to match this order.
 */

static void
tprints_object_field_bytes(const char *field, const char *raw, size_t len)
{
	const unsigned char *bytes = (const unsigned char *) raw;

	tprints_object_field_begin(field);
	tprint_list_begin();
	for (size_t i = 0; i < len; ++i) {
		tprint_list_element_begin();
		tprintf_string("%u", bytes[i]);
		tprint_list_element_end();
	}
	tprint_list_end();
	tprint_object_field_end();
}

struct structured_output_data *structured_output = NULL;

static const char *
json_container_type_name(enum json_container_type type)
{
	switch (type) {
	case JSON_CONTAINER_OBJECT:
		return "object";
	case JSON_CONTAINER_ARRAY:
		return "array";
	default:
		return "unknown";
	}
}

static void
json_stack_push(enum json_container_type type)
{
	if (!structured_output)
		return;

	if (structured_output->state.depth >= JSON_STACK_MAX)
		error_func_msg_and_die("structured output stack overflow"
				       " (limit=%u)", JSON_STACK_MAX);

	unsigned int depth = structured_output->state.depth;
	structured_output->state.stack[depth] =
		(struct json_stack_frame) { .type = type };
	structured_output->state.depth++;
}

static void
json_stack_pop(void)
{
	if (!structured_output)
		return;

	if (structured_output->state.depth == 0)
		error_func_msg_and_die("structured output stack underflow");

	structured_output->state.depth--;
}

/* The innermost open container, or NULL when there is none. */
static struct json_stack_frame *
json_top(void)
{
	if (!structured_output || structured_output->state.depth == 0)
		return NULL;

	return &structured_output->state.stack
		[structured_output->state.depth - 1];
}

static enum json_container_type
json_stack_top_type(void)
{
	const struct json_stack_frame *top = json_top();

	return top ? top->type : JSON_CONTAINER_OBJECT;
}

static void
json_stack_set_needs_sep(enum json_container_type type)
{
	struct json_stack_frame *top = json_top();

	if (!top)
		error_func_msg_and_die("tried to enable %s separator"
				       " on an empty stack",
				       json_container_type_name(type));

	if (top->type != type)
		error_func_msg_and_die("tried to enable %s separator"
				       " but the context is %s",
				       json_container_type_name(type),
				       json_container_type_name(top->type));

	top->needs_sep = true;
}

static bool
json_stack_needs_sep(enum json_container_type type)
{
	const struct json_stack_frame *top = json_top();

	if (!top)
		error_func_msg_and_die("tried to query %s separator"
				       " on an empty stack",
				       json_container_type_name(type));

	if (top->type != type)
		error_func_msg_and_die("tried to print %s separator"
				       " but the context is %s",
				       json_container_type_name(type),
				       json_container_type_name(top->type));

	return top->needs_sep;
}

/*
 * Mark the top container as truncated; an array element that has not been
 * opened yet marks the array instead, and is then dropped.
 */
static void
json_stack_mark_truncated(void)
{
	struct json_stack_frame *top = json_top();

	if (!top)
		error_func_msg_and_die("tried to mark truncation"
				       " on an empty stack");

	if (top->pending_open)
		--top;
	top->truncated = true;
}

static void
json_stack_reset(void)
{
	if (!structured_output)
		return;

	structured_output->state.depth = 0;
	/* What was open in the abandoned containers is gone with them. */
	structured_output->ioctl_cmds_open = false;
	structured_output->sockaddr_fields = false;
	structured_output->extra_data_field = false;
	structured_output->sysret_result_field_open = false;
	structured_output->uring_restriction_op_fields = false;
}

void
json_print_quoted_string_begin(void)
{
	if (!structured_output)
		return;

	tprints_string("\"");
}

void
json_print_quoted_string_end(void)
{
	if (!structured_output)
		return;

	tprints_string("\"");
}

void
tprints_object_type(const char *type)
{
	if (structured_output)
		tprints_object_field_string("type", type);
}

/*
 * ioctl command identifiers.  In structured output an ioctl op carries an
 * optional "cmds" array of ioctl_cmd value objects; the array is opened
 * lazily on the first command so it is absent when no command resolves.
 * Traditional output is unchanged: the command name(s), joined with " or ".
 */
static void
tprint_ioctl_cmds_lazy_open(void)
{
	if (structured_output->ioctl_cmds_open)
		return;
	tprints_object_field_begin("cmds");
	tprint_list_begin();
	structured_output->ioctl_cmds_open = true;
}

ATTRIBUTE_FORMAT((printf, 2, 3))
void
tprintf_object_field_string(const char *field, const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	if (structured_output) {
		tprints_object_field_begin(field);
		tprintv_string_value(fmt, args);
		tprint_object_field_end();
	} else {
		tvprintf(fmt, args);
	}
	va_end(args);
}

static void
json_stack_flush_array_sep(void)
{
	struct json_stack_frame *top = json_top();

	if (!top || top->type != JSON_CONTAINER_ARRAY || !top->needs_sep)
		return;

	tprints_string(JSON_SEP);
	top->needs_sep = false;
}

void
tprint_object_begin(void)
{
	if (structured_output) {
		const struct json_stack_frame *top = json_top();
		const bool element =
			top && top->type == JSON_CONTAINER_ARRAY;

		if (!element) {
			json_stack_flush_array_sep();
			tprints_string(JSON_OBJ_BEGIN);
		}
		json_stack_push(JSON_CONTAINER_OBJECT);
		json_top()->pending_open = element;
	}
}

/*
 * An object that is an element of an array is opened, along with the
 * separator before it, only when something is printed into it, so that an
 * element nothing is printed into is omitted from the array.
 */
static void
json_stack_open_pending(void)
{
	struct json_stack_frame *top = json_top();

	if (!top || !top->pending_open)
		return;

	/* The separator belongs to the enclosing array. */
	--structured_output->state.depth;
	json_stack_flush_array_sep();
	++structured_output->state.depth;
	tprints_string(JSON_OBJ_BEGIN);
	top->pending_open = false;
}

void
tprint_object_end(void)
{
	if (structured_output) {
		const struct json_stack_frame *const top = json_top();

		if (!top || top->type != JSON_CONTAINER_OBJECT)
			error_func_msg_and_die("structured output object"
					       " end outside of an object");
		if (top->pending_open) {
			if (!top->decode_error && !top->fetch_failed) {
				json_stack_pop();
				return;
			}
			json_stack_open_pending();
		}
		if (top->truncated)
			tprints_object_field_bool("truncated", true);
		json_stack_pop();
		tprints_string(JSON_OBJ_END);
	}
}

void
tprint_type_const(void)
{
	if (structured_output)
		tprints_object_field_string("type", "const");
}

void
tprints_object_field_begin(const char *field)
{
	if (!structured_output)
		return;

	if (structured_output->state.depth == 0
	    || json_stack_top_type() != JSON_CONTAINER_OBJECT)
		error_func_msg_and_die("structured output field \"%s\" outside"
				       " of an object", field);

	json_stack_open_pending();
	if (json_stack_needs_sep(JSON_CONTAINER_OBJECT))
		tprints_string(JSON_SEP);

	tprintf_string("\"%s\"", field);
	tprints_string(JSON_FIELD_SEP);
}

void
tprint_object_field_end(void)
{
	if (structured_output)
		json_stack_set_needs_sep(JSON_CONTAINER_OBJECT);
}

void
tprints_object_field_string(const char *field, const char *s)
{
	tprints_object_field_begin(field);
	tprints_string_value(s);
	tprint_object_field_end();
}

void
tprints_object_field_bool(const char *field, bool val)
{
	if (!structured_output)
		return;

	tprints_object_field_begin(field);
	tprints_string(val ? JSON_TRUE : JSON_FALSE);
	tprint_object_field_end();
}

void
tprints_string_value(const char *str)
{
	if (structured_output)
		json_print_quoted_string_begin();
	tprints_string(str);
	if (structured_output)
		json_print_quoted_string_end();
}

ATTRIBUTE_FORMAT((printf, 1, 0))
void
tprintv_string_value(const char *fmt, va_list args)
{
	json_print_quoted_string_begin();
	tvprintf(fmt, args);
	json_print_quoted_string_end();
}

ATTRIBUTE_FORMAT((printf, 1, 2))
void
tprintf_string_value(const char *fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	tprintv_string_value(fmt, args);
	va_end(args);
}

/* Aggregate framing. */

void
tprint_struct_begin(void)
{
	if (structured_output) {
		tprints_object_field_begin("type");
		tprintf_string_value("%s", "struct");
		tprint_object_field_end();
		tprints_object_field_begin("fields");
		tprint_object_begin();
		json_top()->struct_fields = true;
	} else {
		tprint_color_seq(COLOR_PUNCT);
		tprints_string("{");
		tprint_color_seq(COLOR_ARGVAL);
	}
}

static void
json_close_struct_field(void)
{
	const struct json_stack_frame *top = json_top();

	if (top && !top->struct_fields)
		tprint_object_end();
}

void
tprint_struct_next(void)
{
	if (structured_output) {
		json_close_struct_field();
		json_stack_set_needs_sep(JSON_CONTAINER_OBJECT);
	} else {
		tprint_color_seq(COLOR_PUNCT);
		tprints_string(", ");
		tprint_color_seq(COLOR_ARGVAL);
	}
}

static void
json_end_struct_fields(void)
{
	struct json_stack_frame *top = json_top();
	struct json_stack_frame f = { 0 };

	if (top) {
		f = *top;
		/* "truncated" goes beside "fields", not into them. */
		top->truncated = false;
	}
	tprint_object_end();
	if (f.truncated)
		tprints_object_field_bool("truncated", true);
	if (f.split)
		tprints_object_field_bool("split", true);
	if (f.fetch_failed)
		tprintf_object_field_string("fetch_failed_addr", "%#llx",
					    f.fetch_failed_addr);
	if (f.decode_error)
		tprints_object_field_string("decode_error", f.decode_error);
}

bool
tprint_struct_fields_end(void)
{
	if (!structured_output)
		return false;

	struct json_stack *state = &structured_output->state;

	if (state->depth > 1 && !state->stack[state->depth - 1].struct_fields
	    && state->stack[state->depth - 2].struct_fields)
		json_close_struct_field();
	if (!state->depth || !state->stack[state->depth - 1].struct_fields)
		return false;

	json_end_struct_fields();
	state->stack[state->depth - 1].fields_ended = true;
	return true;
}

void
tprint_struct_end(void)
{
	if (structured_output) {
		struct json_stack_frame *top = json_top();

		if (top && top->fields_ended) {
			top->fields_ended = false;
		} else {
			json_close_struct_field();
			json_end_struct_fields();
		}
	} else {
		tprint_color_seq(COLOR_PUNCT);
		tprints_string("}");
		tprint_color_seq(COLOR_ARGVAL);
	}
}

void
tprint_struct_addr(unsigned long long addr)
{
	if (structured_output)
		tprintf_object_field_string("addr", "%#llx", addr);
	else
		tprintf_comment("%#llx", addr);
}

void
tprint_struct_decode_error(const char *msg)
{
	if (structured_output) {
		json_close_struct_field();
		struct json_stack_frame *top = json_top();

		if (top)
			top->decode_error = msg;
	} else {
		tprints_comment(msg);
	}
}

void
tprint_struct_rest_unavailable(void)
{
	if (structured_output && tprint_struct_fields_end())
		tprints_object_field_bool("rest_unreadable", true);
	else
		tprint_unavailable();
}

void
tprint_extra_data_begin(unsigned int offset, unsigned int size)
{
	if (structured_output) {
		structured_output->extra_data_field =
			tprint_struct_fields_end();
		if (structured_output->extra_data_field) {
			tprints_object_field_begin("extra_data");
			tprint_object_begin();
		}
		tprints_object_type("bytes");
		tprintf_object_field_string("offset", "%u", offset);
		tprintf_object_field_string("size", "%u", size);
	} else {
		tprintf_string("/* bytes %u..%u */ ", offset,
			       offset + size - 1);
	}
}

void
tprint_extra_data_end(bool truncated)
{
	if (structured_output) {
		if (truncated)
			tprints_object_field_bool("truncated", true);
		if (structured_output->extra_data_field) {
			tprint_object_end();
			tprint_object_field_end();
			structured_output->extra_data_field = false;
		}
	} else if (truncated) {
		tprint_more_data_follows();
	}
}

void
tprint_extra_data_field_begin(unsigned int offset, unsigned int size)
{
	if (structured_output)
		tprint_extra_data_begin(offset, size);
	else
		tprints_field_name("extra_data");
}

void
tprint_extra_data_field_end(unsigned int offset, unsigned int size)
{
	if (structured_output)
		tprint_extra_data_end(false);
	else
		tprintf_comment("bytes %u..%u", offset, offset + size - 1);
}

void
tprint_union_begin(void)
{
	tprint_struct_begin();
}

void
tprint_union_next(void)
{
	tprint_struct_next();
}

void
tprint_union_field_value_end(void)
{
	if (!structured_output)
		return;

	const struct json_stack *state = &structured_output->state;

	if (state->depth > 1
	    && !state->stack[state->depth - 2].struct_fields)
		tprint_object_end();
}

void
tprint_union_end(void)
{
	tprint_struct_end();
}

void
tprint_anon_union_begin(void)
{
	if (!structured_output)
		tprint_union_begin();
}

void
tprint_anon_union_end(void)
{
	if (!structured_output)
		tprint_union_end();
}

void
tprint_array_begin(void)
{
	if (structured_output) {
		tprints_object_field_string("type", "array");
		tprints_object_field_begin("elems");
		tprint_list_begin();
	} else {
		tprint_color_seq(COLOR_PUNCT);
		tprints_string("[");
		tprint_color_seq(COLOR_ARGVAL);
	}
}

void
tprint_array_next(void)
{
	if (structured_output) {
		json_stack_set_needs_sep(JSON_CONTAINER_ARRAY);
	} else {
		tprint_color_seq(COLOR_PUNCT);
		tprints_string(", ");
		tprint_color_seq(COLOR_ARGVAL);
	}
}

void
tprint_array_element_next(void)
{
	tprint_object_end();
	tprint_array_next();
	tprint_object_begin();
}

void
tprint_array_end(void)
{
	if (structured_output) {
		bool truncated = false;
		bool fetch_failed = false;
		unsigned long long fetch_failed_addr = 0;

		const struct json_stack_frame *top = json_top();

		if (top) {
			truncated = top->truncated;
			fetch_failed = top->fetch_failed;
			fetch_failed_addr = top->fetch_failed_addr;
		}
		tprint_list_end();
		tprint_object_field_end();
		if (truncated)
			tprints_object_field_bool("truncated", true);
		if (fetch_failed) {
			tprints_object_field_begin("fetch_failed_addr");
			tprintf_string_value("%#llx", fetch_failed_addr);
			tprint_object_field_end();
		}
	} else {
		tprint_color_seq(COLOR_PUNCT);
		tprints_string("]");
		tprint_color_seq(COLOR_ARGVAL);
	}
}

void
tprint_array_element_fetch_failed(unsigned long long addr)
{
	if (structured_output) {
		if (structured_output->state.depth == 0
		    || json_stack_top_type() != JSON_CONTAINER_ARRAY)
			error_func_msg_and_die("structured output array element"
					       " fetch failure outside of"
					       " an array");

		struct json_stack_frame *top = json_top();

		top->fetch_failed = true;
		top->fetch_failed_addr = addr;
		return;
	}

	tprint_more_data_follows();
	printaddr_comment(addr);
}

void
tprint_array_index_begin(void)
{
	if (structured_output) {
		tprints_object_field_begin("index");
		tprint_object_begin();
	} else {
		tprint_color_seq(COLOR_PUNCT);
		tprints_string("[");
		tprint_color_seq(COLOR_ARGVAL);
	}
}

void
tprint_array_index_equal(void)
{
	if (structured_output) {
		tprint_object_end();
		tprint_object_field_end();
		tprints_object_field_begin("value");
		tprint_object_begin();
	} else {
		tprint_color_seq(COLOR_PUNCT);
		tprints_string("]=");
		tprint_color_seq(COLOR_ARGVAL);
	}
}

void
tprint_array_index_end(void)
{
	if (structured_output) {
		tprint_object_end();
		tprint_object_field_end();
	}
}

void
tprints_array_index_const_u(unsigned long long idx, const char *sym)
{
	if (structured_output) {
		tprint_type_const();
		tprintf_object_field_string("raw", "%llu", idx);
		if (sym)
			tprints_object_field_string("sym", sym);
	} else if (sym) {
		tprints_string(sym);
	} else {
		PRINT_VAL_U(idx);
	}
}

void
tprint_list_begin(void)
{
	if (!structured_output)
		return;

	tprints_string(JSON_ARR_BEGIN);
	json_stack_push(JSON_CONTAINER_ARRAY);
}

void
tprint_list_element_begin(void)
{
	if (!structured_output)
		return;

	if (json_stack_needs_sep(JSON_CONTAINER_ARRAY))
		json_stack_flush_array_sep();
}

void
tprint_list_element_end(void)
{
	if (!structured_output)
		return;

	json_stack_set_needs_sep(JSON_CONTAINER_ARRAY);
}

void
tprint_list_end(void)
{
	if (!structured_output)
		return;

	if (structured_output->state.depth == 0
	    || json_stack_top_type() != JSON_CONTAINER_ARRAY)
		error_func_msg_and_die("structured output array"
				       " end outside of an array");
	tprints_string(JSON_ARR_END);
	json_stack_pop();
}

void
tprint_pair_begin(void)
{
	if (structured_output) {
		tprints_object_field_string("type", "pair");
		tprints_object_field_begin("elems");
		tprint_list_begin();
	} else {
		tprint_array_begin();
	}
}

void
tprint_sockaddr_begin(void)
{
	if (structured_output)
		tprints_object_type("sockaddr");
	else
		tprint_struct_begin();
}

void
tprint_sockaddr_family_begin(void)
{
	if (structured_output) {
		tprints_object_field_begin("family");
		tprint_object_begin();
	} else {
		tprints_field_name("sa_family");
	}
}

void
tprint_sockaddr_family_end(void)
{
	if (structured_output) {
		tprint_object_end();
		tprint_object_field_end();
	}
}

void
tprint_sockaddr_next(void)
{
	if (structured_output) {
		tprints_object_field_begin("fields");
		tprint_object_begin();
		json_top()->struct_fields = true;
		structured_output->sockaddr_fields = true;
	} else {
		tprint_struct_next();
	}
}

void
tprint_sockaddr_end(void)
{
	if (structured_output) {
		if (structured_output->sockaddr_fields) {
			json_close_struct_field();
			json_end_struct_fields();
			structured_output->sockaddr_fields = false;
		}
	} else {
		tprint_struct_end();
	}
}

void
tprint_query_list_begin(void)
{
	if (structured_output) {
		structured_output->query_list_truncated = false;
		tprints_object_type("query_list");
		tprints_object_field_begin("elems");
		tprint_list_begin();
	}
}

void
tprint_query_list_addr(unsigned long long addr)
{
	if (structured_output) {
		if (addr) {
			tprint_list_element_begin();
			tprint_object_begin();
			printaddr64(addr);
			tprint_object_end();
			tprint_list_element_end();
		}
	} else {
		printaddr64(addr);
	}
}

void
tprint_query_list_truncated(unsigned long long addr)
{
	if (structured_output) {
		structured_output->query_list_truncated = true;
		structured_output->query_list_truncated_addr = addr;
	} else {
		printaddr64(addr);
		tprints_comment("...");
	}
}

void
tprint_query_list_entry_begin(void)
{
	if (structured_output) {
		tprint_list_element_begin();
		tprint_object_begin();
	}
}

void
tprint_query_list_entry_next(const char *next_name)
{
	if (structured_output) {
		tprint_struct_end();
		tprint_object_end();
		tprint_list_element_end();
	} else {
		tprint_struct_next();
		tprints_field_name(next_name);
	}
}

void
tprint_query_list_end(unsigned int count)
{
	if (structured_output) {
		tprint_list_end();
		tprint_object_field_end();
		if (structured_output->query_list_truncated) {
			tprints_object_field_bool("truncated", true);
			tprintf_object_field_string("truncated_addr", "%#llx",
				structured_output->query_list_truncated_addr);
		}
	} else {
		for (; count > 0; --count)
			tprint_struct_end();
	}
}

/* Syscall and function calls. */

void
tprints_syscall_name(const char *name)
{
	if (!name) {
		tprintf_string("%s", "system call");
		return;
	}

	if (hyperlink_mode != HYPERLINK_ALWAYS) {
		tprintf_string("%s", name);
		return;
	}

	char *url = make_hyperlink_url_for_syscall(name);
	if (!url) {
		tprintf_string("%s", name);
		return;
	}

	tprint_hyperlink_begin(url);
	tprintf_string("%s", name);
	tprint_hyperlink_end();
	free(url);
}

static void
emit_syscall_event_start(const char *name, kernel_ulong_t scno,
			 unsigned int personality, int entry,
			 int pid, int entering_pid, const char *comm)
{
	tprintf_event_start("syscall");
	tprints_event_pid(pid, comm);
	if (entering_pid && entering_pid != pid) {
		tprints_object_field_begin("entering_pid");
		tprint_object_begin();
		tprints_object_type("tid");
		tprintf_object_field_string("raw", "%d", entering_pid);
		tprint_object_end();
		tprint_object_field_end();
	}
	tprints_object_field_begin("syscall");
	tprint_object_begin();
	tprints_object_field_string("type", "syscall");
	tprints_object_field_begin("name");
	tprintf_string_value("%s", name);
	tprint_object_field_end();
	if (scno != (kernel_ulong_t) -1) {
		tprints_object_field_begin("scno");
		tprintf_string_value("%llu",
				     (unsigned long long) scno);
		tprint_object_field_end();
	}
	tprints_object_field_begin("personality");
	tprintf_string("%u", personality);
	tprint_object_field_end();
	tprint_object_end();
	tprint_object_field_end();
	if (!structured_output->merged) {
		tprints_object_field_begin("entering");
		tprints_string(entry ? JSON_TRUE : JSON_FALSE);
		tprint_object_field_end();
		tprints_object_field_begin("args");
		tprint_list_begin();
	}
	if (entry)
		structured_output->arg_index = 0;
	structured_output->arg_open = false;
}

void
tprints_arg_begin(const char *name, unsigned long long scno,
		  unsigned int personality, bool entering,
		  int pid, int entering_pid, const char *comm)
{
	if (structured_output) {
		emit_syscall_event_start(name, scno, personality, entering,
					 pid, entering_pid, comm);
	} else {
		tprint_color_seq(COLOR_SYSCALL);
		tprints_syscall_name(name);
		tprint_color_seq(COLOR_PUNCT);
		tprints_string("(");
		tprint_color_seq(COLOR_ARGVAL);
	}
}

void
structured_capture_begin(struct arg_capture *cap, unsigned int arg_index_start)
{
	if (!structured_output)
		return;

	json_stack_reset();
	structured_output->capture = cap;
	structured_output->arg_index = arg_index_start;
	structured_output->arg_open = false;
}

void
structured_capture_end(void)
{
	if (!structured_output)
		return;

	structured_output->capture = NULL;
}

/*
 * Redirect the current argument's output to a per-argument memory stream in
 * the capture context, choosing the entry or exit buffer according to the
 * syscall phase, so the two renderings can later be paired.
 */
static void
capture_arg_open(unsigned int index, const char *name)
{
	struct arg_capture *cap = structured_output->capture;

	if (!cap || index >= MAX_ARGS)
		return;

	free(cap->name[index]);
	cap->name[index] = xstrdup(name);

	char **bufp = cap->exiting ? &cap->exit_buf[index]
				   : &cap->entry_buf[index];
	size_t *lenp = cap->exiting ? &cap->exit_len[index]
				    : &cap->entry_len[index];

	free(*bufp);
	*bufp = NULL;
	*lenp = 0;

	FILE *fp = open_memstream(bufp, lenp);
	if (fp) {
		cap->saved_outf = *cap->outfp;
		cap->memstream = fp;
		*cap->outfp = fp;
	}
}

static void
capture_arg_close(void)
{
	struct arg_capture *cap = structured_output->capture;

	if (cap && cap->memstream) {
		fclose(cap->memstream);
		cap->memstream = NULL;
		*cap->outfp = cap->saved_outf;
		cap->saved_outf = NULL;
	}
}

static void
close_arg(void)
{
	if (!structured_output)
		return;

	if (!structured_output->arg_open)
		return;
	structured_output->arg_open = false;

	while (structured_output->state.depth
	       > structured_output->arg_open_depth) {
		bool do_split = json_top()->split;
		tprint_object_end();
		if (do_split)
			tprints_object_field_bool("split", true);
	}

	tprint_object_end();

	if (structured_output->capture) {
		capture_arg_close();
	} else {
		tprint_object_field_end();
		tprint_object_end();
		tprint_list_element_end();
	}
}

void
tprint_arg_next(void)
{
	if (structured_output) {
		close_arg();
		return;
	}

	tprint_color_seq(COLOR_PUNCT);
	tprints_string(", ");
	tprint_color_seq(COLOR_ARGVAL);
}

void
tprint_arg_skip(void)
{
	if (structured_output)
		structured_output->arg_index++;
}

void
tprint_arg_end(void)
{
	if (structured_output) {
		close_arg();
		if (structured_output->capture)
			return;
		tprint_list_end();
		tprint_object_field_end();
	} else {
		tprint_color_seq(COLOR_PUNCT);
		tprints_string(")");
		tprint_color_seq(COLOR_RESET);
	}
}

void
tprints_arg_name_unconditionally(const char *name)
{
	unsigned int index =
		structured_output ? structured_output->arg_index++ : 0;
	tprints_arg_name_unconditionally_at(index, name);
}

void
tprints_arg_name_unconditionally_at(unsigned int index, const char *name)
{
	if (structured_output) {
		close_arg();

		if (structured_output->capture) {
			capture_arg_open(index, name);
			tprint_object_begin();
		} else {
			tprint_list_element_begin();
			tprint_object_begin();
			tprints_object_field_begin("index");
			tprintf_string("%u", index);
			tprint_object_field_end();
			tprints_object_field_begin("arg");
			tprintf_string_value("%s", name);
			tprint_object_field_end();
			tprints_object_field_begin("value");
			tprint_object_begin();
		}
		if (index < 32 && (structured_output->injected_args >> index) & 1)
			tprints_object_field_bool("injected", true);
		structured_output->arg_open = true;
		structured_output->arg_open_depth =
			structured_output->state.depth;
	} else {
		tprint_color_seq(COLOR_ARGNAME);
		tprintf_string("%s", name);
		tprint_color_seq(COLOR_PUNCT);
		tprints_string("=");
		tprint_color_seq(COLOR_ARGVAL);
	}
}

void
tprints_arg_next_name_unconditionally_at(unsigned int index, const char *name)
{
	tprint_arg_next();
	tprints_arg_name_unconditionally_at(index, name);
}

void
tprints_arg_name(const char *name)
{
	if (Nflag || structured_output)
		tprints_arg_name_unconditionally(name);
}

void
tprints_arg_name_at(unsigned int index, const char *name)
{
	if (Nflag || structured_output)
		tprints_arg_name_unconditionally_at(index, name);
}

void
tprints_arg_next_name(const char *name)
{
	tprint_arg_next();
	tprints_arg_name(name);
}

void
tprints_arg_next_name_at(unsigned int index, const char *name)
{
	tprint_arg_next();
	tprints_arg_name_at(index, name);
}

void
tprints_fn_begin(const char *name)
{
	if (structured_output)
		return;

	tprint_color_seq(COLOR_CALL);
	tprintf_string("%s", name);
	tprint_color_seq(COLOR_PUNCT);
	tprints_string("(");
	tprint_color_seq(COLOR_ARGVAL);
}

void
tprint_fn_next(void)
{
	if (structured_output)
		return;

	tprint_color_seq(COLOR_PUNCT);
	tprints_string(", ");
	tprint_color_seq(COLOR_ARGVAL);
}

void
tprint_fn_end(void)
{
	if (structured_output)
		return;

	tprint_color_seq(COLOR_PUNCT);
	tprints_string(")");
	tprint_color_seq(COLOR_RESET);
}

/* Values printed on entering and on exiting syscalls. */

void
tprints_arg_next_name_deferred(const char *name)
{
	if (structured_output) {
		tprint_arg_next();
		tprint_arg_skip();
	} else {
		tprints_arg_next_name(name);
	}
}

void
tprints_arg_exiting_name(unsigned int index, const char *name)
{
	if (structured_output)
		tprints_arg_next_name_at(index, name);
}

void
tprint_arg_exiting_changed_begin(unsigned int index, const char *name)
{
	if (structured_output) {
		tprints_arg_next_name_at(index, name);
		tprint_arg_changed();
	} else {
		tprint_value_changed();
	}
}

void
tprints_arg_exiting_changed_name(unsigned int index, const char *name)
{
	if (structured_output) {
		tprints_arg_next_name_at(index, name);
		tprint_arg_changed();
	}
}

void
tprint_arg_changed(void)
{
	if (!structured_output)
		return;

	tprints_object_field_begin("changed");
	tprints_string(JSON_TRUE);
	tprint_object_field_end();
}

void
tprint_arg_inout(void)
{
	if (!structured_output)
		return;

	tprints_object_field_begin("inout");
	tprints_string(JSON_TRUE);
	tprint_object_field_end();
}

void
tprints_arg_inout_entering_d(unsigned int index, const char *name, int val)
{
	if (structured_output) {
		tprints_arg_next_name_at(index, name);
		tprint_indirect_begin();
		PRINT_VAL_D(val);
		tprint_indirect_end();
		tprint_arg_inout();
	}
}

void
tprint_arg_inout_exiting_d(int entering_val, int exiting_val)
{
	if (structured_output) {
		tprint_indirect_begin();
		PRINT_VAL_D(exiting_val);
		tprint_indirect_end();
		if (entering_val != exiting_val)
			tprint_arg_changed();
	} else {
		tprint_indirect_begin();
		if (entering_val != exiting_val) {
			PRINT_VAL_D(entering_val);
			tprint_value_changed();
		}
		PRINT_VAL_D(exiting_val);
		tprint_indirect_end();
	}
}

void
tprints_arg_inout_entering_u(unsigned int index, const char *name,
			     unsigned long long val)
{
	if (structured_output) {
		tprints_arg_next_name_at(index, name);
		tprint_indirect_begin();
		PRINT_VAL_U(val);
		tprint_indirect_end();
		tprint_arg_inout();
	}
}

void
tprint_arg_inout_exiting_u(unsigned long long entering_val,
			   unsigned long long exiting_val)
{
	if (structured_output) {
		tprint_indirect_begin();
		PRINT_VAL_U(exiting_val);
		tprint_indirect_end();
		if (entering_val != exiting_val)
			tprint_arg_changed();
	} else {
		tprint_indirect_begin();
		PRINT_VAL_U(entering_val);
		if (entering_val != exiting_val) {
			tprint_value_changed();
			PRINT_VAL_U(exiting_val);
		}
		tprint_indirect_end();
	}
}

void
tprint_indirect_inout_entering_u(unsigned long long val)
{
	if (structured_output) {
		PRINT_VAL_U(val);
		tprint_indirect_end();
		tprint_arg_inout();
	} else {
		tprint_indirect_begin();
		PRINT_VAL_U(val);
	}
}

void
tprint_indirect_inout_exiting_u(unsigned int index, const char *name,
				bool fetched, unsigned long long entering_val,
				unsigned long long exiting_val)
{
	if (structured_output) {
		if (fetched) {
			tprints_arg_next_name_at(index, name);
			PRINT_VAL_U(exiting_val);
			tprint_indirect_end();
			if (entering_val != exiting_val)
				tprint_arg_changed();
		}
	} else {
		if (fetched) {
			tprint_value_changed();
			PRINT_VAL_U(exiting_val);
		}
		tprint_indirect_end();
	}
}

void
tprints_arg_split_entering_d(unsigned int index, const char *name,
			     const char *field, int val)
{
	if (structured_output) {
		tprints_arg_next_name_at(index, name);
		tprint_struct_begin();
		tprint_struct_mark_split();
		tprints_field_name(field);
		PRINT_VAL_D(val);
		tprint_struct_end();
	}
}

void
tprints_arg_split_failed_d(const char *name, const char *field, int val)
{
	if (structured_output) {
		tprint_arg_skip();
	} else {
		tprints_arg_next_name(name);
		tprint_struct_begin();
		tprints_field_name(field);
		PRINT_VAL_D(val);
		tprint_struct_end();
	}
}

void
tprints_arg_mmsgvec_namelen_entering(unsigned int index, const char *name,
				     const int *namelen, unsigned int count)
{
	if (!structured_output || !count)
		return;

	tprints_arg_next_name_at(index, name);
	tprint_array_begin();
	for (unsigned int i = 0; i < count; ++i) {
		if (i)
			tprint_array_next();
		tprint_object_begin();
		tprint_struct_begin();
		tprint_struct_mark_split();
		tprints_field_name("msg_hdr");
		tprint_struct_begin();
		tprint_struct_mark_split();
		tprints_field_name("msg_namelen");
		PRINT_VAL_D(namelen[i]);
		tprint_struct_end();
		tprint_struct_end();
		tprint_object_end();
	}
	tprint_array_end();
}

void
tprint_struct_entering_end(void)
{
	if (structured_output)
		tprint_struct_end();
}

void
tprint_struct_entering_end_next(void)
{
	if (structured_output)
		tprint_struct_end();
	else
		tprint_struct_next();
}

void
tprints_struct_deferred_entering_begin(const char *field)
{
	if (!structured_output) {
		tprint_struct_begin();
		tprints_field_name(field);
	}
}

void
tprints_struct_deferred_exiting_begin(unsigned int index, const char *name,
				      const char *field)
{
	if (structured_output) {
		tprints_arg_next_name_at(index, name);
		tprint_struct_begin();
		tprints_field_name(field);
	}
}

void
tprint_struct_exiting_begin(unsigned int index, const char *name)
{
	if (structured_output) {
		tprints_arg_next_name_at(index, name);
		tprint_struct_begin();
		tprint_struct_mark_split();
	}
}

void
tprint_struct_exiting_next(void)
{
	if (!structured_output)
		tprint_struct_next();
}

void
tprint_struct_exiting_changed_begin(unsigned int index, const char *name)
{
	if (structured_output) {
		tprints_arg_next_name_at(index, name);
		tprint_arg_changed();
		tprint_struct_begin();
	}
}

void
tprint_struct_exiting_changed_next(void)
{
	if (!structured_output) {
		tprint_struct_end();
		tprint_value_changed();
		tprint_struct_begin();
	}
}

void
tprint_struct_exiting_abandon(void)
{
	if (!structured_output)
		tprint_struct_end();
}

void
tprint_struct_exiting_abandon_more_data(void)
{
	if (!structured_output) {
		tprint_more_data_follows();
		tprint_struct_end();
	}
}

void
tprint_struct_resumed_begin(void)
{
	if (structured_output) {
		tprint_struct_begin();
		tprint_struct_mark_split();
	}
}

void
tprint_struct_mark_split(void)
{
	if (!structured_output)
		return;

	/* Mark the innermost open struct, skipping any field value object
	 * that is still open on top of it, so that the caller may mark the
	 * struct split either right after opening it or after a field. */
	for (unsigned int depth = structured_output->state.depth;
	     depth > 0; --depth) {
		if (structured_output->state.stack[depth - 1].struct_fields) {
			structured_output->state.stack[depth - 1].split = true;
			return;
		}
	}
}

void
tprint_struct_split_entering_begin(void)
{
	if (structured_output) {
		tprint_struct_begin();
		tprint_struct_mark_split();
	}
}

void
tprint_split_struct_entering_u(const char *name, unsigned long long val)
{
	if (structured_output) {
		tprint_struct_begin();
		tprint_struct_mark_split();
		tprints_field_name(name);
		PRINT_VAL_U(val);
		tprint_struct_end();
	}
}

void
tprints_field_resumed_name(const char *name)
{
	if (structured_output)
		tprints_field_name(name);
}

void
tprints_field_entering_name(const char *name, bool has_value)
{
	if (!structured_output || has_value)
		tprints_field_name(name);
}

void
tprints_field_exiting_name(const char *name)
{
	if (structured_output)
		tprints_field_name(name);
	else
		tprint_value_changed();
}

bool
tprints_field_exiting_value(const char *name, bool on_entering, bool changed)
{
	bool printed = true;

	if (structured_output) {
		tprints_field_name(name);
		if (on_entering && changed)
			tprint_arg_changed();
	} else {
		if (on_entering && changed)
			tprint_value_changed();
		printed = !on_entering || changed;
	}

	return printed;
}

void
tprints_field_exiting_d(const char *name, long long entering_val,
			long long exiting_val)
{
	if (structured_output) {
		tprints_field_name(name);
		PRINT_VAL_D(exiting_val);
	} else if (entering_val != exiting_val) {
		tprint_value_changed();
		PRINT_VAL_D(exiting_val);
	}
}

void
tprints_field_exiting_u(const char *name, unsigned long long entering_val,
			unsigned long long exiting_val)
{
	if (structured_output) {
		tprints_field_name(name);
		PRINT_VAL_U(exiting_val);
	} else if (entering_val != exiting_val) {
		tprint_value_changed();
		PRINT_VAL_U(exiting_val);
	}
}

void
tprints_field_repeated_u(const char *name, unsigned long long val)
{
	if (!structured_output) {
		tprint_struct_next();
		tprints_field_name(name);
		PRINT_VAL_U(val);
	}
}

void
tprints_field_inout_u(const char *name, unsigned long long entering_val,
		      unsigned long long exiting_val)
{
	tprints_field_name(name);
	if (structured_output) {
		if (entering_val != exiting_val)
			tprint_arg_changed();
		PRINT_VAL_U(exiting_val);
	} else {
		PRINT_VAL_U(entering_val);
		if (entering_val != exiting_val) {
			tprint_value_changed();
			PRINT_VAL_U(exiting_val);
		}
	}
}

void
tprints_field_xval_entering(const char *name, uint64_t val,
			    const struct xlat *xlat, const char *dflt)
{
	if (structured_output) {
		tprints_field_name(name);
		printxval64(xlat, val, dflt);
	}
}

void
tprint_xval_exiting(const struct xlat *xlat, const char *dflt,
		    uint64_t entering_val, uint64_t exiting_val,
		    int exiting_state)
{
	if (structured_output) {
		if (exiting_state > 0)
			printxval64(xlat, exiting_val, dflt);
		else if (exiting_state < 0)
			tprint_unavailable();
		else
			printxval64(xlat, entering_val, dflt);
		if (exiting_state)
			tprint_arg_changed();
	} else {
		printxval64(xlat, entering_val, dflt);
		if (exiting_state) {
			tprint_value_changed();
			if (exiting_state > 0)
				printxval64(xlat, exiting_val, dflt);
			else
				tprint_unavailable();
		}
	}
}

void
tprint_val_exiting_d(int entering_val, int exiting_val)
{
	if (structured_output) {
		PRINT_VAL_D(exiting_val);
		if (entering_val != exiting_val)
			tprint_arg_changed();
	} else {
		if (entering_val != exiting_val) {
			PRINT_VAL_D(entering_val);
			tprint_value_changed();
		}
		PRINT_VAL_D(exiting_val);
	}
}

void
tprint_val_exiting_u(unsigned long long entering_val,
		     unsigned long long exiting_val)
{
	if (structured_output) {
		PRINT_VAL_U(exiting_val);
		if (entering_val != exiting_val)
			tprint_arg_changed();
	} else {
		if (entering_val != exiting_val) {
			PRINT_VAL_U(entering_val);
			tprint_value_changed();
		}
		PRINT_VAL_U(exiting_val);
	}
}

void
tprint_addr_exiting(unsigned long long entering_addr,
		    unsigned long long exiting_addr)
{
	if (structured_output) {
		printaddr64(exiting_addr);
	} else {
		printaddr64(entering_addr);
		if (entering_addr != exiting_addr) {
			tprint_value_changed();
			printaddr64(exiting_addr);
		}
	}
}

void
tprint_ifc_len(int len, unsigned int ifreq_count)
{
	if (structured_output) {
		tprints_object_type("ifc_len");
		tprintf_object_field_string("raw", "%d", len);
		if (ifreq_count)
			tprintf_object_field_string("ifreq_count", "%u",
						    ifreq_count);
	} else {
		PRINT_VAL_D(len);
		if (ifreq_count) {
			tprint_comment_begin();
			PRINT_VAL_U(ifreq_count);
			tprints_string(" * sizeof(struct ifreq)");
			tprint_comment_end();
		}
	}
}

void
tprint_value_changed_inout(void)
{
	if (structured_output)
		tprint_arg_inout();
	else
		tprint_value_changed();
}

/* Text delimiters and markers. */

void
tprint_bitset_begin(void)
{
	tprint_color_seq(COLOR_PUNCT);
	tprints_string("[");
	tprint_color_seq(COLOR_ARGVAL);
}

void
tprint_bitset_next(void)
{
	tprint_color_seq(COLOR_PUNCT);
	tprints_string(" ");
	tprint_color_seq(COLOR_ARGVAL);
}

void
tprint_bitset_end(void)
{
	tprint_color_seq(COLOR_PUNCT);
	tprints_string("]");
	tprint_color_seq(COLOR_ARGVAL);
}

static unsigned long long
bitset_word(const void *buf, unsigned int idx)
{
	if (current_wordsize == sizeof(uint64_t)) {
		uint64_t word;

		memcpy(&word, (const char *) buf + idx * sizeof(word),
		       sizeof(word));
		return word;
	} else {
		uint32_t word;

		memcpy(&word, (const char *) buf + idx * sizeof(word),
		       sizeof(word));
		return word;
	}
}

bool
tprint_bitset_mask_begin(const void *buf, unsigned int size)
{
	bool decoded = true;

	if (structured_output) {
		unsigned int nwords = size / current_wordsize;
		char raw[sizeof("0x") + 2 * size];
		char *p = raw;

		while (nwords > 0 && !bitset_word(buf, nwords - 1))
			--nwords;

		tprints_object_type("bitset");
		if (nwords) {
			p = xappendstr(raw, p, "%#llx",
				       bitset_word(buf, nwords - 1));
			for (unsigned int i = nwords - 1; i > 0; --i)
				p = xappendstr(raw, p, "%0*llx",
					       (int) (2 * current_wordsize),
					       bitset_word(buf, i - 1));
			tprints_object_field_string("raw", raw);
		} else {
			tprints_object_field_string("raw", "0");
		}
		tprints_object_field_begin("elems");
		tprint_list_begin();
	} else if (xlat_verbose(xlat_verbosity) == XLAT_STYLE_RAW) {
		decoded = false;
	} else {
		tprint_bitset_begin();
	}

	return decoded;
}

void
tprint_bitset_raw_begin(unsigned int raw, bool inverted)
{
	if (structured_output) {
		tprints_object_type("bitset");
		tprintf_object_field_string("raw", "%#x", raw);
		if (inverted)
			tprints_object_field_bool("inverted", true);
		tprints_object_field_begin("elems");
		tprint_list_begin();
	} else {
		if (inverted)
			tprints_string("~");
		tprint_bitset_begin();
	}
}

void
tprint_bitset_mask_next(void)
{
	if (structured_output)
		tprint_array_next();
	else
		tprint_bitset_next();
}

void
tprint_bitset_mask_end(void)
{
	if (structured_output)
		tprint_array_end();
	else
		tprint_bitset_end();
}

bool
tprint_bitset_words_begin(const void *buf, unsigned int size)
{
	bool printed = false;

	if (structured_output) {
		const unsigned int nwords = size / current_wordsize;

		tprints_object_field_begin("words");
		tprint_object_begin();
		tprint_array_begin();
		for (unsigned int i = 0; i < nwords; ++i) {
			tprint_list_element_begin();
			tprint_object_begin();
			tprints_object_type("hex");
			tprintf_object_field_string("raw", "%#llx",
						    bitset_word(buf, i));
			tprint_object_end();
			tprint_list_element_end();
		}
		tprint_array_end();
		tprint_object_end();
		tprint_object_field_end();
	} else {
		if (xlat_verbose(xlat_verbosity) == XLAT_STYLE_VERBOSE)
			tprint_comment_begin();
		printed = xlat_verbose(xlat_verbosity) != XLAT_STYLE_ABBREV;
	}

	return printed;
}

void
tprint_bitset_words_end(void)
{
	if (!structured_output
	    && xlat_verbose(xlat_verbosity) == XLAT_STYLE_VERBOSE)
		tprint_comment_end();
}

void
tprint_cpu_set_begin(void)
{
	if (structured_output) {
		tprints_object_type("cpu_set_t");
		tprints_object_field_begin("elems");
		tprint_list_begin();
	} else {
		tprint_bitset_begin();
	}
}

void
tprint_cpu_set_next(void)
{
	if (!structured_output)
		tprint_bitset_next();
}

void
tprint_cpu_set_cpu(int cpu)
{
	if (structured_output) {
		tprint_list_element_begin();
		char buf[sizeof(cpu) * 3];

		xsprintf(buf, "%d", cpu);
		tprints_string_value(buf);
		tprint_list_element_end();
	} else {
		PRINT_VAL_D(cpu);
	}
}

void
tprint_cpu_set_end(void)
{
	if (structured_output) {
		tprint_array_end();
	} else {
		tprint_bitset_end();
	}
}

void
tprint_fd_set_begin(void)
{
	if (structured_output) {
		tprints_object_type("fd_set");
		tprints_object_field_begin("elems");
		tprint_list_begin();
	} else {
		tprint_bitset_begin();
	}
}

void
tprint_fd_set_next(void)
{
	if (structured_output)
		tprint_array_next();
	else
		tprint_bitset_next();
}

void
tprint_fd_set_end(void)
{
	if (structured_output) {
		tprint_list_end();
		tprint_object_field_end();
	} else {
		tprint_bitset_end();
	}
}

void
tprint_sigmask_begin(const uint32_t *mask, unsigned int nwords, bool inverted)
{
	if (structured_output) {
		char raw[sizeof("0x") + 2 * sizeof(uint32_t) * 8];
		char *p = raw;

		while (nwords > 0 && !mask[nwords - 1])
			--nwords;
		if (nwords > 8)
			nwords = 8;

		tprints_object_type("bitset");
		if (nwords) {
			p = xappendstr(raw, p, "%#x", mask[nwords - 1]);
			for (unsigned int i = nwords - 1; i > 0; --i)
				p = xappendstr(raw, p, "%08x", mask[i - 1]);
			tprints_object_field_string("raw", raw);
		} else {
			tprints_object_field_string("raw", "0");
		}
		if (inverted)
			tprints_object_field_bool("inverted", true);
		tprints_object_field_begin("elems");
		tprint_list_begin();
	} else {
		if (inverted)
			tprints_string("~");
		tprints_string("[");
	}
}

void
tprint_sigmask_next(void)
{
	if (!structured_output)
		tprints_string(" ");
}

void
tprint_sigmask_end(void)
{
	if (structured_output) {
		tprint_list_end();
		tprint_object_field_end();
	} else {
		tprints_string("]");
	}
}

void
tprint_sigmask_member(unsigned int sig, const char *name)
{
	if (structured_output) {
		tprint_list_element_begin();
		tprint_object_begin();
		tprint_signal(sig, name);
		tprint_object_end();
		tprint_list_element_end();
	} else {
		if (xlat_verbose(xlat_verbosity) != XLAT_STYLE_ABBREV)
			tprintf_string("%u", sig);
		if (xlat_verbose(xlat_verbosity) == XLAT_STYLE_VERBOSE)
			tprints_string(" /* ");
		if (xlat_verbose(xlat_verbosity) != XLAT_STYLE_RAW) {
			if (name)
				tprints_string(name + 3);
			else if (xlat_verbose(xlat_verbosity)
				 != XLAT_STYLE_ABBREV)
				tprintf_string("%u", sig);
		}
		if (xlat_verbose(xlat_verbosity) == XLAT_STYLE_VERBOSE)
			tprints_string(" */");
	}
}

void
tprint_comment_begin(void)
{
	if (structured_output)
		return;

	tprint_color_seq(COLOR_COMMENT);
	tprints_string(" /* ");
}

void
tprint_comment_end(void)
{
	if (structured_output)
		return;

	tprint_color_seq(COLOR_COMMENT);
	tprints_string(" */");
	tprint_color_seq(COLOR_ARGVAL);
}

void
tprint_dirent_count_begin(unsigned long long addr)
{
	if (structured_output) {
		tprints_object_type("addr_count");
		tprintf_object_field_string("raw", "%#llx", addr);
	} else {
		printaddr64(addr);
	}
}

void
tprint_dirent_count_end(unsigned int count, bool truncated)
{
	if (structured_output) {
		tprintf_object_field_string("count", "%u", count);
		tprints_object_field_string("unit", "entries");
		if (truncated)
			tprints_object_field_bool("truncated", true);
	} else {
		tprintf_comment("%u%s entries", count, truncated ? "+" : "");
	}
}

void
tprint_indirect_begin(void)
{
	if (structured_output)
		return;

	tprint_color_seq(COLOR_PUNCT);
	tprints_string("[");
	tprint_color_seq(COLOR_ARGVAL);
}

void
tprint_indirect_end(void)
{
	if (structured_output) {
		tprints_object_field_begin("indirect");
		tprints_string(JSON_TRUE);
		tprint_object_field_end();
	} else {
		tprint_color_seq(COLOR_PUNCT);
		tprints_string("]");
		tprint_color_seq(COLOR_ARGVAL);
	}
}

void
tprint_attribute_begin(void)
{
	tprint_color_seq(COLOR_PUNCT);
	tprints_string("[");
	tprint_color_seq(COLOR_ARGVAL);
}

void
tprint_attribute_end(void)
{
	tprint_color_seq(COLOR_PUNCT);
	tprints_string("]");
	tprint_color_seq(COLOR_ARGVAL);
}

void
tprint_associated_info_begin(void)
{
	if (structured_output)
		return;

	tprint_color_seq(COLOR_PUNCT);
	tprints_string("<");
	tprint_color_seq(COLOR_ARGVAL);
}

void
tprint_associated_info_end(void)
{
	if (structured_output)
		return;

	tprint_color_seq(COLOR_PUNCT);
	tprints_string(">");
	tprint_color_seq(COLOR_ARGVAL);
}

void
tprints_fd_info_string(const char *type, const char *str)
{
	if (structured_output) {
		tprints_object_field_begin("fd_info");
		tprint_object_begin();
		tprintf_object_field_string("type", "%s_info", type);
		tprints_object_field_bytes(strcmp(type, "socket") ? "path"
								  : "details",
					   str, strlen(str));
		tprint_object_end();
		tprint_object_field_end();
	} else {
		tprint_associated_info_begin();
		tprints_string(str);
		tprint_associated_info_end();
	}
}

void
tprint_fd_info_dev(const char *path, const char *kind, unsigned int major,
		   unsigned int minor, int tty_index, const char *tun_backend)
{
	if (structured_output) {
		tprints_object_field_begin("fd_info");
		tprint_object_begin();
		tprints_object_type("dev_info");
		tprints_object_field_bytes("path", path, strlen(path));
		tprints_object_field_string("kind", kind);
		tprints_object_field_begin("dev");
		tprint_object_begin();
		tprints_object_type("dev_t");
		tprintf_object_field_string("raw", "%#llx",
					    (unsigned long long)
					    makedev(major, minor));
		tprintf_object_field_string("major", "%u", major);
		tprintf_object_field_string("minor", "%u", minor);
		tprint_object_end();
		tprint_object_field_end();
		if (tty_index >= 0) {
			tprintf_object_field_string("tty_index", "%d",
						    tty_index);
		} else if (tun_backend[0]) {
			tprints_object_field_bytes("tun_iface", tun_backend,
						   strlen(tun_backend));
		}
		tprint_object_end();
		tprint_object_field_end();
	} else {
		tprint_associated_info_begin();
		print_quoted_string_ex(path, strlen(path),
				       QUOTE_OMIT_LEADING_TRAILING_QUOTES,
				       "<>");
		tprint_associated_info_begin();
		tprintf_string("%s %u:%u", kind, major, minor);
		if (tty_index >= 0) {
			tprintf_string(" @/dev/pts/%d", tty_index);
		} else if (tun_backend[0]) {
			tprints_string(" @");
			print_quoted_string_ex(
				tun_backend, strlen(tun_backend),
				QUOTE_OMIT_LEADING_TRAILING_QUOTES, "<>");
		}
		tprint_associated_info_end();
		tprint_associated_info_end();
	}
}

void
tprint_fd_info_pidfd(int pid)
{
	if (structured_output) {
		tprints_object_field_begin("fd_info");
		tprint_object_begin();
		tprints_object_type("pidfd_info");
		tprints_object_field_begin("pid");
		tprint_object_begin();
		printpid(NULL, pid, PT_TID);
		tprint_object_end();
		tprint_object_field_end();
		tprint_object_end();
		tprint_object_field_end();
	} else {
		tprint_associated_info_begin();
		tprints_string("pid:");
		/*
		 * The pid translation is not needed because
		 * the pid is in strace's namespace.
		 */
		printpid(NULL, pid, PT_TID);
		tprint_associated_info_end();
	}
}

void
tprint_fd_info_signalfd_begin(void)
{
	if (structured_output) {
		tprints_object_field_begin("fd_info");
		tprint_object_begin();
		tprints_object_type("signalfd_info");
		tprints_object_field_begin("sigmask");
		tprint_object_begin();
	} else {
		tprint_associated_info_begin();
		tprints_string("signalfd:");
	}
}

void
tprint_fd_info_signalfd_end(void)
{
	if (structured_output) {
		tprint_object_end();
		tprint_object_field_end();
		tprint_object_end();
		tprint_object_field_end();
	} else {
		tprint_associated_info_end();
	}
}

void
tprint_fd_info_eventfd(const char *count, int id, int semaphore)
{
	if (structured_output) {
		tprints_object_field_begin("fd_info");
		tprint_object_begin();
		tprints_object_type("eventfd_info");
		tprintf_object_field_string("count",
					    count[0] != '0' ? "0x%s" : "%s",
					    count);
		if (id != -1) {
			tprintf_object_field_string("id", "%u", id);
			if (semaphore != -1) {
				tprintf_object_field_string("semaphore", "%u",
							    semaphore);
			}
		}
		tprint_object_end();
		tprint_object_field_end();
	} else {
		tprint_associated_info_begin();
		tprint_struct_begin();
		tprints_field_name("eventfd-count");
		if (count[0] != '0')
			tprints_string("0x");
		tprints_string(count);

		if (id != -1) {
			tprint_struct_next();
			tprints_field_name("eventfd-id");
			PRINT_VAL_U(id);

			if (semaphore != -1) {
				tprint_struct_next();
				tprints_field_name("eventfd-semaphore");
				PRINT_VAL_U(semaphore);
			}
		}

		tprint_struct_end();
		tprint_associated_info_end();
	}
}

void
tprints_assoc_type_string(const char *type, const char *str, size_t len,
			  bool deleted)
{
	if (structured_output && !strcmp(type, "fd_info")) {
		tprints_object_field_begin(type);
		tprint_object_begin();
		tprints_object_type("path_info");
		tprints_object_field_bytes("path", str, len);
		if (deleted)
			tprints_object_field_bool("deleted", true);
		tprint_object_end();
		tprint_object_field_end();
	} else {
		tprint_associated_info_begin();
		print_quoted_string_ex(str, len,
				       QUOTE_OMIT_LEADING_TRAILING_QUOTES,
				       "<>");
		tprint_associated_info_end();

		if (deleted)
			tprints_string("(deleted)");
	}
}

void
tprints_pid_info(const char *comm, int strace_pid)
{
	if (structured_output) {
		if (comm[0] || strace_pid) {
			tprints_object_field_begin("pid_info");
			tprint_object_begin();
			if (comm[0]) {
				tprints_object_field_bytes("comm", comm,
							   strlen(comm));
			}
			if (strace_pid) {
				tprintf_object_field_string("strace_pid", "%d",
							    strace_pid);
			}
			tprint_object_end();
			tprint_object_field_end();
		}
	} else {
		if (comm[0])
			tprints_assoc_type_string("pid_info", comm,
						  strlen(comm), false);
		if (strace_pid)
			tprintf_comment("%d in strace's PID NS", strace_pid);
	}
}

void
tprint_more_data_follows(void)
{
	if (structured_output) {
		json_stack_mark_truncated();
		return;
	}

	tprint_color_seq(COLOR_PUNCT);
	tprints_string("...");
	tprint_color_seq(COLOR_ARGVAL);
}

void
tprint_value_changed(void)
{
	if (structured_output)
		return;

	tprint_color_seq(COLOR_PUNCT);
	tprints_string(" => ");
	tprint_color_seq(COLOR_ARGVAL);
}

void
tprint_alternative_value(void)
{
	if (structured_output) {
		tprint_array_next();
	} else {
		tprint_color_seq(COLOR_PUNCT);
		tprints_string(" or ");
		tprint_color_seq(COLOR_ARGVAL);
	}
}

void
tprint_unavailable(void)
{
	if (structured_output) {
		tprints_object_type("unavailable");
	} else {
		tprint_color_seq(COLOR_ERROR);
		tprints_string("???");
		tprint_color_seq(COLOR_ARGVAL);
	}
}

void
tprint_unavailable_error(const char *msg)
{
	tprint_unavailable();
	if (structured_output)
		tprints_object_field_string("decode_error", msg);
	else
		tprints_comment(msg);
}

void
tprint_shift_begin(void)
{
}

void
tprint_shift(void)
{
	tprints_string("<<");
}

void
tprint_shift_end(void)
{
}

void
tprints_shift_value(unsigned long long raw, unsigned long long val,
		    const char *shift)
{
	if (structured_output) {
		tprints_object_type("shift");
		tprintf_object_field_string("raw", "%#llx", raw);
		tprintf_object_field_string("value", "%llu", val);
		tprints_object_field_string("shift", shift);
	} else {
		tprint_shift_begin();
		PRINT_VAL_U(val);
		tprint_shift();
		tprints_string(shift);
		tprint_shift_end();
	}
}

void
tprints_shift_value_xlat_u(unsigned long long raw, unsigned long long val,
			   unsigned int amount, const char *shift)
{
	if (structured_output) {
		tprints_shift_value(raw, val, shift);
	} else {
		tprint_shift_begin();
		PRINT_VAL_U(val);
		tprint_shift();
		print_xlat_ex(amount, shift, XLAT_STYLE_FMT_U);
		tprint_shift_end();
	}
}

void
tprint_shift_value_begin(unsigned long long raw)
{
	if (structured_output) {
		tprints_object_type("shift");
		tprintf_object_field_string("raw", "%#llx", raw);
		tprints_object_field_begin("value");
		tprint_object_begin();
	} else {
		tprint_shift_begin();
	}
}

void
tprint_shift_value_end_u(unsigned int amount)
{
	if (structured_output) {
		tprint_object_end();
		tprint_object_field_end();
		tprintf_object_field_string("shift", "%u", amount);
	} else {
		tprint_shift();
		PRINT_VAL_U(amount);
		tprint_shift_end();
	}
}

void
tprint_shift_value_end_u_dflt(unsigned int amount, const char *dflt)
{
	if (structured_output) {
		if (dflt)
			tprints_object_field_string("sym_pattern", dflt);
		tprint_shift_value_end_u(amount);
	} else {
		tprint_shift_value_end_u(amount);
		tprints_comment(dflt);
	}
}

void
tprints_shift_value_end(const char *shift)
{
	if (structured_output) {
		tprint_object_end();
		tprint_object_field_end();
		tprints_object_field_string("shift", shift);
	} else {
		tprint_shift();
		tprints_string(shift);
		tprint_shift_end();
	}
}

void
tprint_shift_value_end_xlat(unsigned int amount, const char *shift)
{
	if (structured_output) {
		tprints_shift_value_end(shift);
	} else {
		tprint_shift();
		print_xlat_ex(amount, shift, XLAT_STYLE_DEFAULT);
		tprint_shift_end();
	}
}

void
tprint_flags_begin(void)
{
}

void
tprint_flags_or(void)
{
	if (structured_output)
		return;

	tprint_color_seq(COLOR_PUNCT);
	tprints_string("|");
	tprint_color_seq(COLOR_ARGVAL);
}

void
tprint_flags_element_mark(void)
{
	struct json_stack_frame *top = json_top();

	if (top)
		top->flags_element = true;
}

bool
tprint_flags_element_open(void)
{
	const struct json_stack_frame *top = json_top();

	return top && top->type == JSON_CONTAINER_OBJECT && top->flags_element;
}

void
tprint_flags_groups_begin(unsigned long long raw)
{
	if (structured_output) {
		tprints_object_type("flags");
		tprintf_object_field_string("raw", "%#llx", raw);
		tprints_object_field_begin("groups");
		tprint_list_begin();
	} else {
		tprint_flags_begin();
	}
}

void
tprint_flags_groups_next(void)
{
	if (!structured_output)
		tprint_flags_or();
}

void
tprint_flags_groups_end(void)
{
	if (structured_output) {
		tprint_list_end();
		tprint_object_field_end();
	} else {
		tprint_flags_end();
	}
}

static void
tprints_flags_typed_group_begin(unsigned long long raw, const char *group_type)
{
	if (structured_output) {
		tprint_list_element_begin();
		tprint_object_begin();
		tprintf_object_field_string("raw", "%#llx", raw);
		tprints_object_field_string("group_type", group_type);
		tprints_object_field_begin("elems");
		tprint_list_begin();
		tprint_list_element_begin();
		tprint_object_begin();
		tprint_flags_element_mark();
	}
}

void
tprint_flags_group_begin(unsigned long long raw)
{
	tprints_flags_typed_group_begin(raw, "flags");
}

void
tprint_flags_shift_group_begin(unsigned long long raw)
{
	tprints_flags_typed_group_begin(raw, "shift");
}

void
tprint_flags_mode_group_begin(unsigned long long raw)
{
	tprints_flags_typed_group_begin(raw, "mode");
}

void
tprint_flags_group_end(void)
{
	if (structured_output) {
		tprint_object_end();
		tprint_list_element_end();
		tprint_list_end();
		tprint_object_field_end();
		tprint_object_end();
		tprint_list_element_end();
	}
}

void
tprint_flags_end(void)
{
}

void
tprint_flags_value_begin(unsigned long long raw)
{
	if (structured_output) {
		tprints_object_type("flags");
		tprintf_object_field_string("raw", "%#llx", raw);
		tprints_object_field_begin("groups");
		tprint_list_begin();
		tprint_list_element_begin();
		tprint_object_begin();
		tprintf_object_field_string("raw", "%#llx", raw);
		tprints_object_field_string("group_type", "flags");
		tprints_object_field_begin("elems");
		tprint_list_begin();
		tprint_list_element_begin();
		tprint_object_begin();
		tprint_flags_element_mark();
	} else {
		tprint_flags_begin();
	}
}

void
tprint_flags_value_or(void)
{
	if (structured_output) {
		tprint_object_end();
		tprint_list_element_end();
		tprint_list_element_begin();
		tprint_object_begin();
		tprint_flags_element_mark();
	} else {
		tprint_flags_or();
	}
}

void
tprint_flags_value_or_flags(const struct xlat *xlat, uint64_t flags)
{
	if (!structured_output || flags) {
		tprint_flags_value_or();
		printflags64_in(xlat, flags, NULL);
	}
}

void
tprint_flags_value_end(void)
{
	if (structured_output) {
		tprint_object_end();
		tprint_list_element_end();
		tprint_list_end();
		tprint_object_field_end();
		tprint_object_end();
		tprint_list_element_end();
		tprint_list_end();
		tprint_object_field_end();
	} else {
		tprint_flags_end();
	}
}

bool
tprint_xlat_flags_value_begin(unsigned long long raw, enum xlat_style style)
{
	if (structured_output) {
		tprint_flags_value_begin(raw);
	} else {
		if (xlat_verbose(style) == XLAT_STYLE_DEFAULT)
			style = xlat_verbosity;

		if (xlat_verbose(style) != XLAT_STYLE_ABBREV)
			PRINT_VAL_X(raw);

		if (xlat_verbose(style) == XLAT_STYLE_RAW)
			return false;

		if (xlat_verbose(style) == XLAT_STYLE_VERBOSE)
			tprint_comment_begin();

		tprint_flags_begin();
	}
	return true;
}

void
tprint_xlat_flags_value_end(enum xlat_style style)
{
	if (structured_output) {
		tprint_flags_value_end();
	} else {
		tprint_flags_end();

		if (xlat_verbose(style) == XLAT_STYLE_DEFAULT)
			style = xlat_verbosity;

		if (xlat_verbose(style) == XLAT_STYLE_VERBOSE)
			tprint_comment_end();
	}
}

void
tprints_flags_value_const(unsigned long long val, const char *sym)
{
	if (structured_output) {
		tprints_object_type("const");
		tprintf_object_field_string("raw", "%#llx", val);
		tprints_object_field_string("sym", sym);
	} else {
		tprints_string(sym);
	}
}

/*
 * Print a value that has `flags' described by `xlat' set on top of it:
 * tprint_flags_with_value_begin prints the flags, the caller prints
 * the value proper, and tprint_flags_with_value_end finishes the job.
 * `raw' is the value with the flags.
 */
void
tprint_flags_with_value_begin(uint64_t raw, uint64_t flags,
			      const struct xlat *xlat, const char *dflt)
{
	if (!structured_output || flags) {
		tprint_flags_groups_begin(raw);
		if (flags) {
			tprint_flags_group_begin(flags);
			printflags64_in(xlat, flags, dflt);
			tprint_flags_group_end();
			tprint_flags_groups_next();
		}
		tprint_flags_group_begin(raw & ~flags);
	}
}

void
tprint_flags_with_value_end(uint64_t flags)
{
	if (!structured_output || flags) {
		tprint_flags_group_end();
		tprint_flags_groups_end();
	}
}

void
tprint_plus(void)
{
	tprints_string("+");
}

void
tprint_space(void)
{
	if (structured_output)
		return;

	tprints_string(" ");
}

void
tprint_newline(void)
{
	tprint_color_seq(COLOR_RESET);
	tprints_string("\n");
}

void
tprints_field_name(const char *name)
{
	if (structured_output) {
		tprints_object_field_begin(name);
	} else {
		tprint_color_seq(COLOR_ARGNAME);
		tprintf_string("%s", name);
		tprint_color_seq(COLOR_PUNCT);
		tprints_string("=");
		tprint_color_seq(COLOR_ARGVAL);
	}
	tprint_object_begin();
}

void
tprints_unnamed_field_name(const char *name)
{
	if (structured_output)
		tprints_field_name(name);
}

void
tprints_field_decoded_name(const char *name)
{
	if (structured_output) {
		char *decoded_name = xasprintf("%s_decoded", name);

		tprints_field_name(decoded_name);
		free(decoded_name);
	} else {
		tprints_field_name(name);
	}
}

/* Symbolic constants. */

void
tprints_xlat_const(uint64_t val, enum xlat_style style, const char *str)
{
	if (!str || !*str)
		return;

	if (structured_output) {
		tprint_type_const();
		tprints_object_field_string("raw", sprint_xlat_val(val, style));
		tprints_object_field_string("sym", str);
	} else {
		tprint_color_seq(COLOR_CONST);
		tprints_string(str);
		tprint_color_seq(COLOR_ARGVAL);
	}
}

void
tprints_xlat_sym(const char *str)
{
	if (!str || !*str)
		return;

	if (structured_output)
		tprints_object_field_string("sym", str);
	else
		tprints_comment(str);
}

/*
 * sym_pattern carries the decoder's fallback verbatim, including any
 * placeholder such as "???".  Without a fallback, only raw is emitted.
 */
void
tprints_xlat_dflt(const char *dflt)
{
	if (!dflt || !*dflt)
		return;

	if (structured_output)
		tprints_object_field_string("sym_pattern", dflt);
	else
		tprints_comment(dflt);
}

void
tprints_xlat_dflt_only(unsigned long long val, const char *dflt)
{
	if (structured_output) {
		tprints_object_type("const");
		tprintf_object_field_string("raw", "%#llx", val);
		tprints_object_field_string("sym_pattern", dflt);
	} else {
		tprints_string(dflt);
	}
}

void
tprint_xval_dflt(unsigned long long val, const char *dflt)
{
	if (structured_output) {
		tprint_type_const();
		tprintf_object_field_string("raw", "%#llx", val);
		tprints_object_field_string("sym_pattern", dflt);
	} else {
		PRINT_VAL_X(val);
		tprints_comment(dflt);
	}
}

void
tprint_xlat_flags_begin(uint64_t flags, const char *dflt,
			enum xlat_style style)
{
	if (structured_output) {
		if (!tprint_flags_element_open()) {
			tprints_object_type("flags");
			tprints_object_field_string("raw",
				sprint_xlat_val(flags, style));
			tprints_object_field_begin("groups");
			tprint_list_begin();
			tprint_list_element_begin();
			tprint_object_begin();
			tprints_object_field_string("raw",
				sprint_xlat_val(flags, style));
			tprints_object_field_string("group_type", "flags");
			tprints_object_field_begin("elems");
			tprint_list_begin();
		}
	} else {
		if (xlat_verbose(style) == XLAT_STYLE_RAW) {
			if (flags || dflt)
				print_xlat_val(flags, style);
		} else if (xlat_verbose(style) == XLAT_STYLE_VERBOSE
			   && flags) {
			print_xlat_val(flags, style);
		}
	}
}

/*
 * Print the name `sym' of the constant `val' matched in `flags',
 * the `n'th one of them counting from zero.
 */
void
tprints_xlat_flags_sym(const char *sym, uint64_t val, uint64_t flags,
		       unsigned int n, enum xlat_style style)
{
	const bool need_comment = xlat_verbose(style) == XLAT_STYLE_VERBOSE;

	if (structured_output) {
		if (tprint_flags_element_open()) {
			if (n)
				tprint_flags_value_or();
			tprints_object_type("const");
			tprints_object_field_string("raw",
				sprint_xlat_val(val, style));
			tprints_object_field_string("sym", sym);
		} else {
			tprint_list_element_begin();
			tprint_object_begin();
			tprints_object_type("const");
			tprints_object_field_string("raw",
				sprint_xlat_val(val, style));
			tprints_object_field_string("sym", sym);
			tprint_object_end();
			tprint_list_element_end();
		}
	} else if (xlat_verbose(style) != XLAT_STYLE_RAW) {
		if (need_comment && !flags)
			PRINT_VAL_U(0);
		if (n)
			tprint_flags_or();
		else if (need_comment)
			tprint_comment_begin();
		if (need_comment)
			tprints_string(sym);
		else
			tprints_xlat_const(val, style, sym);
	}
}

/*
 * Finish printing `orig_flags' after `n' constants have been matched
 * and `flags' are left unmatched; return the number of items printed.
 */
int
tprint_xlat_flags_end(uint64_t orig_flags, uint64_t flags, unsigned int n,
		      const char *dflt, enum xlat_style style)
{
	if (structured_output) {
		const bool flattened = tprint_flags_element_open();

		if (flags) {
			if (flattened) {
				if (n)
					tprint_flags_value_or();
			} else {
				tprint_list_element_begin();
				tprint_object_begin();
			}
			tprints_object_type("remainder");
			tprints_object_field_string("raw",
						    sprint_xlat_val(flags,
								    style));
			if (dflt && !n)
				tprints_object_field_string("sym_pattern", dflt);
			if (!flattened) {
				tprint_object_end();
				tprint_list_element_end();
			}
			n++;
		}
		if (!flattened) {
			tprint_list_end();
			tprint_object_field_end();
			tprint_object_end();
			tprint_list_element_end();
			tprint_list_end();
			tprint_object_field_end();
		}
	} else if (xlat_verbose(style) == XLAT_STYLE_RAW) {
		n = orig_flags || dflt;
	} else if (n) {
		if (flags) {
			tprint_flags_or();
			print_xlat_val(flags, style);
			n++;
		}

		if (xlat_verbose(style) == XLAT_STYLE_VERBOSE)
			tprint_comment_end();
	} else {
		if (flags) {
			if (xlat_verbose(style) != XLAT_STYLE_VERBOSE)
				print_xlat_val(flags, style);
			tprints_comment(dflt);
		} else {
			if (dflt)
				PRINT_VAL_U(0);
		}
	}

	return n;
}

void
tprint_const_u_commented(unsigned long long val, const char *sym,
			 const char *dflt)
{
	if (structured_output) {
		tprints_object_type("const");
		tprintf_object_field_string("raw", "%llu", val);
		if (sym)
			tprints_object_field_string("sym", sym);
		else if (dflt)
			tprints_object_field_string("sym_pattern", dflt);
	} else {
		PRINT_VAL_U(val);
		if (sym || dflt)
			tprints_comment(sym ? sym : dflt);
	}
}

/* Typed values. */

/*
 * Print a resource limit `lim' followed by its symbolic form `str', if any;
 * `infinity' tells that `str' names an infinite limit.
 */
void
tprint_rlim(unsigned long long lim, const char *str, bool infinity)
{
	const enum xlat_style style = xlat_verbose(xlat_verbosity);

	if (structured_output) {
		if (infinity) {
			tprint_type_const();
			tprintf_object_field_string("raw", "%llu", lim);
			tprints_object_field_string("sym", str);
		} else {
			PRINT_VAL_U(lim);
		}
	} else {
		if (!str || style != XLAT_STYLE_ABBREV)
			PRINT_VAL_U(lim);
		if (str && style == XLAT_STYLE_VERBOSE)
			tprints_comment(str);
		else if (str && style == XLAT_STYLE_ABBREV)
			tprints_string(str);
	}
}

/*
 * raw is the signed value as stored; value is the decoded form of its
 * negation, printed by the caller between begin and end.
 */
void
tprint_negated_begin(long long raw)
{
	if (structured_output) {
		tprints_object_type("negated");
		tprintf_object_field_string("raw", "%lld", raw);
		tprints_object_field_begin("value");
		tprint_object_begin();
	} else {
		tprints_string("-");
	}
}

void
tprint_negated_end(void)
{
	if (structured_output) {
		tprint_object_end();
		tprint_object_field_end();
	}
}

void
tprint_char(unsigned char c)
{
	if (structured_output) {
		/* Encode the byte as unsigned decimal, not a character. */
		tprints_object_type("char");
		tprintf_object_field_string("raw", "%u", c);
	} else {
		print_char(c, SCF_QUOTES | SCF_ESC_WS);
	}
}

void
tprint_null(void)
{
	if (structured_output) {
		tprints_object_type("addr");
		/* Use JSON null, not the string "NULL". */
		tprints_object_field_null("raw");
	} else {
		tprints_string("NULL");
	}
}

void
tprint_addr(unsigned long long addr)
{
	struct json_stack_frame *top = json_top();

	if (top) {
		if (top->struct_fields) {
			top->fetch_failed = true;
			top->fetch_failed_addr = addr;
			return;
		}
	}

	PRINT_VAL_ADDR(addr);
}

void
tprint_sun_path_abstract(void)
{
	if (structured_output)
		tprints_object_field_bool("abstract", true);
	else
		tprints_string("@");
}

/*
 * Print up to `size' bytes of `str': quoted according to `style' and
 * `escape_chars' in traditional output, as an array of byte values in
 * structured output, where QUOTE_0_TERMINATED and QUOTE_OMIT_TRAILING_0
 * are the only `style' flags that have an effect.
 * With QUOTE_0_TERMINATED, str[size] may also be read to check for
 * a terminating NUL.
 *
 * The shared quote buffer grows as needed and is retained between calls.
 * If the size check or allocation fails, print `???' and return -1
 * without discarding the buffer.  Otherwise, return 0 if the string ends
 * with a NUL byte that is not printed, 1 otherwise.  This function does
 * not append a truncation marker.
 */
int
tprints_quoted_string(const char *str, unsigned int size, unsigned int style,
		      const char *escape_chars)
{
	int rc = 1;

	if (structured_output) {
		unsigned int len = size;

		if (style & QUOTE_0_TERMINATED) {
			len = strnlen(str, size);
			/* Like string_quote, look one byte ahead. */
			rc = str[len] != '\0';
		} else if ((style & QUOTE_OMIT_TRAILING_0) && size
			   && str[size - 1] == '\0') {
			--len;
			rc = 0;
		}

		tprints_object_field_bytes("value", str, len);
	} else {
		static char *outstr;
		static unsigned int outstr_size;
		unsigned int alloc_size = 4 * size;

		if (alloc_size / 4 != size) {
			error_func_msg("requested %u bytes exceeds %u bytes"
				       " limit", size, -1U / 4);
			tprint_unavailable();
			return -1;
		}
		alloc_size += 1 +
			(style & QUOTE_OMIT_LEADING_TRAILING_QUOTES ? 0 : 2) +
			(style & QUOTE_EMIT_COMMENT ? 7 : 0);

		if (alloc_size > outstr_size) {
			char *buf = realloc(outstr, alloc_size);

			if (!buf) {
				error_func_msg("memory exhausted when tried to"
					       " allocate %u bytes",
					       alloc_size);
				tprint_unavailable();
				return -1;
			}
			outstr = buf;
			outstr_size = alloc_size;
		}

		rc = string_quote(str, outstr, size, style, escape_chars);
		tprints_string(outstr);
	}

	return rc;
}

void
tprint_fract(unsigned int numerator, unsigned int denominator)
{
	if (structured_output) {
		tprints_object_type("fract");
		tprintf_object_field_string("numerator", "%u", numerator);
		tprintf_object_field_string("denominator", "%u",
					    denominator);
	} else {
		tprintf_string("%u/%u", numerator, denominator);
	}
}

void
tprint_port_range(unsigned int ports)
{
	const unsigned short lo = ports & 0xffff;
	const unsigned short hi = ports >> 16;
	const bool well_formed = ports && (!lo || !hi || lo <= hi);

	if (structured_output) {
		tprints_object_type("port_range");
		tprintf_object_field_string("raw", "%#x", ports);
		if (well_formed) {
			tprintf_object_field_string("lo", "%hu", lo);
			tprintf_object_field_string("hi", "%hu", hi);
		}
	} else {
		PRINT_VAL_X(ports);
		if (xlat_verbose(xlat_verbosity) != XLAT_STYLE_RAW
		    && well_formed)
			tprintf_comment("%.0hu..%.0hu", lo, hi);
	}
}

void
tprint_fourcc(unsigned int fourcc, const char *name)
{
	if (structured_output) {
		tprints_object_type("fourcc");
		tprintf_object_field_string("raw", "%#x", fourcc);
		if (name)
			tprints_object_field_string("sym", name);
	} else if (xlat_verbose(xlat_verbosity) == XLAT_STYLE_RAW) {
		PRINT_VAL_X(fourcc);
	} else {
		unsigned char a[] = {
			(unsigned char) fourcc,
			(unsigned char) (fourcc >> 8),
			(unsigned char) (fourcc >> 16),
			(unsigned char) (fourcc >> 24),
		};

		tprints_fn_begin("v4l2_fourcc");
		/* Generic char array printing routine.  */
		for (unsigned int i = 0; i < ARRAY_SIZE(a); ++i) {
			unsigned char c = a[i];

			if (i)
				tprint_fn_next();

			print_char(c, SCF_QUOTES);
		}
		tprint_fn_end();

		if (name)
			tprints_comment(name);
	}
}

void
tprint_var_count(unsigned long long addr, unsigned int count,
		 bool unterminated)
{
	if (structured_output) {
		tprints_object_type("addr_count");
		tprintf_object_field_string("raw", "%#llx", addr);
		tprintf_object_field_string("count", "%u", count);
		tprints_object_field_string("unit", "vars");
		if (unterminated)
			tprints_object_field_bool("unterminated", true);
	} else {
		printaddr64(addr);
		tprintf_comment("%u var%s%s", count, count == 1 ? "" : "s",
				unterminated ? ", unterminated" : "");
	}
}

void
tprint_reserved_bytes_inline(const char *name, unsigned long long val,
			     unsigned int first, unsigned int last)
{
	if (structured_output) {
		tprint_struct_next();
		tprints_field_name(name);
		tprints_object_type("reserved_bytes");
		tprintf_object_field_string("raw", "%#llx", val);
		tprintf_object_field_string("first_byte", "%u", first);
		tprintf_object_field_string("last_byte", "%u", last);
		tprints_object_field_bool("reserved_inline", true);
	} else {
		tprintf_comment("bytes %u..%u: %#llx", first, last, val);
	}
}

void
tprint_reserved_bits(unsigned long long val, unsigned int from,
		     unsigned int to)
{
	if (structured_output) {
		tprints_object_type("reserved_bits");
		tprintf_object_field_string("raw", "%#llx", val);
		tprintf_object_field_string("first_bit", "%u", MIN(from, to));
		tprintf_object_field_string("last_bit", "%u", MAX(from, to));
	} else {
		PRINT_VAL_X(val);
		tprintf_comment("Bits %u..%u", from, to);
	}
}

void
tprint_unused_bits(unsigned long long val, unsigned int first,
		   unsigned int last)
{
	if (structured_output) {
		tprints_object_type("reserved_bits");
		tprintf_object_field_string("raw", "%#llx", val);
		tprintf_object_field_string("first_bit", "%u", first);
		tprintf_object_field_string("last_bit", "%u", last);
	} else {
		PRINT_VAL_X(val);
		tprintf_comment("bits %u..%u", first, last);
	}
}

void
tprint_perf_precise_ip(unsigned int val, const char *desc, const char *skid)
{
	if (structured_output) {
		tprints_object_type("perf_precise_ip");
		tprintf_object_field_string("raw", "%u", val);
		tprints_object_field_string("skid", skid);
	} else {
		PRINT_VAL_U(val);
		tprints_comment(desc);
	}
}

void
tprint_fd_num(int fd)
{
	if (structured_output) {
		tprints_object_type("fd");
		tprintf_object_field_string("raw", "%d", fd);
	} else {
		PRINT_VAL_D(fd);
	}
}

void
tprint_numeric_mode(unsigned long long mode)
{
	if (structured_output) {
		tprints_object_type("mode");
		tprintf_object_field_string("raw", "%#03llo", mode);
	} else {
		PRINT_VAL_03O(mode);
	}
}

void
tprint_symbolic_mode(unsigned int mode, const char *ifmt)
{
	static const struct {
		unsigned int bit;
		const char *name;
	} special_bits[] = {
		{ S_ISUID, "S_ISUID" },
		{ S_ISGID, "S_ISGID" },
		{ S_ISVTX, "S_ISVTX" },
	};

	if (structured_output) {
		tprints_object_type("mode");
		tprintf_object_field_string("raw", "%#03o", mode);
		if (ifmt) {
			if (ifmt[0]) {
				tprints_object_field_begin("filetype");
				tprint_object_begin();
				tprints_object_type("const");
				tprintf_object_field_string("raw", "%#o",
							    mode & S_IFMT);
				tprints_object_field_string("sym", ifmt);
				tprint_object_end();
				tprint_object_field_end();
			}
			tprints_object_field_begin("special");
			tprint_list_begin();
			for (size_t i = 0; i < ARRAY_SIZE(special_bits); ++i) {
				if (!(mode & special_bits[i].bit))
					continue;
				tprint_list_element_begin();
				tprints_string_value(special_bits[i].name);
				tprint_list_element_end();
			}
			tprint_list_end();
			tprint_object_field_end();
			tprintf_object_field_string("perm", "%#03o",
				mode & ~(S_IFMT|S_ISUID|S_ISGID|S_ISVTX));
		}
	} else {
		if (!ifmt || xlat_verbose(xlat_verbosity) != XLAT_STYLE_ABBREV)
			PRINT_VAL_03O(mode);

		if (!ifmt || xlat_verbose(xlat_verbosity) == XLAT_STYLE_RAW)
			return;

		(xlat_verbose(xlat_verbosity) == XLAT_STYLE_ABBREV
			? tprintf_string : tprintf_comment)("%s%s%s%s%s%#03o",
				ifmt, ifmt[0] ? "|" : "",
				(mode & S_ISUID) ? "S_ISUID|" : "",
				(mode & S_ISGID) ? "S_ISGID|" : "",
				(mode & S_ISVTX) ? "S_ISVTX|" : "",
				mode & ~(S_IFMT|S_ISUID|S_ISGID|S_ISVTX));
	}
}

void
tprint_dev_t(unsigned long long dev, unsigned int dev_major,
	     unsigned int dev_minor)
{
	if (structured_output) {
		tprints_object_type("dev_t");
		tprintf_object_field_string("raw", "%#llx", dev);
		tprintf_object_field_string("major", "%u", dev_major);
		tprintf_object_field_string("minor", "%u", dev_minor);
	} else {
		if (xlat_verbose(xlat_verbosity) != XLAT_STYLE_ABBREV)
			PRINT_VAL_X(dev);

		if (xlat_verbose(xlat_verbosity) != XLAT_STYLE_RAW) {
			if (xlat_verbose(xlat_verbosity)
			    == XLAT_STYLE_VERBOSE)
				tprint_comment_begin();

			tprints_fn_begin("makedev");
			PRINT_VAL_X(dev_major);

			tprint_fn_next();
			PRINT_VAL_X(dev_minor);
			tprint_fn_end();

			if (xlat_verbose(xlat_verbosity)
			    == XLAT_STYLE_VERBOSE)
				tprint_comment_end();
		}
	}
}

/*
 * Print the I/O priority value `ioprio' whose decoded form is `str';
 * the raw value is printed as a signed decimal number if `signed_raw',
 * as a hexadecimal number otherwise.  In structured output mode,
 * the priority class `class' is decoded using `class_xlat'.
 */
void
tprint_ioprio(unsigned int ioprio, bool signed_raw, const char *str,
	      const struct xlat *class_xlat, unsigned int class,
	      unsigned int level, enum xlat_style style)
{
	if (structured_output) {
		tprints_object_type("ioprio");
		if (signed_raw) {
			tprintf_object_field_string("raw", "%d",
						    (int) ioprio);
		} else {
			tprintf_object_field_string("raw", "%#x", ioprio);
		}
		tprints_object_field_begin("class");
		tprint_object_begin();
		printxval_ex(class_xlat, class, "IOPRIO_CLASS_???",
			     XLAT_STYLE_DEFAULT);
		tprint_object_end();
		tprint_object_field_end();
		tprintf_object_field_string("level", "%u", level);
	} else {
		if (xlat_verbose(style) == XLAT_STYLE_DEFAULT)
			style = xlat_verbosity;

		if (xlat_verbose(style) != XLAT_STYLE_ABBREV) {
			if (signed_raw)
				PRINT_VAL_D((int) ioprio);
			else
				PRINT_VAL_X(ioprio);
		}

		if (xlat_verbose(style) != XLAT_STYLE_RAW) {
			if (xlat_verbose(style)
			    == XLAT_STYLE_VERBOSE)
				tprints_comment(str);
			else
				tprints_string(str);
		}
	}
}

void
tprints_namespace(const char *link)
{
	if (structured_output) {
		const char *const colon = strchr(link, ':');
		const char *const bracket = colon ? strchr(colon, ']') : NULL;

		tprints_object_type("namespace");
		if (colon && colon[1] == '[' && bracket && !bracket[1]) {
			tprintf_object_field_string("kind", "%.*s",
						    (int) (colon - link), link);
			tprintf_object_field_string("inode", "%.*s",
						    (int) (bracket - colon - 2),
						    colon + 2);
		} else {
			tprints_object_field_string("value", link);
		}
	} else {
		tprints_string(link);
	}
}

void
tprints_uuid(const char *str)
{
	if (structured_output) {
		tprints_object_type("uuid");
		tprints_object_field_string("value", str);
	} else {
		tprints_string(str);
	}
}

void
tprint_err(long long err, bool negated, const char *name)
{
	if (structured_output) {
		tprints_object_type(name ? "errno"
					 : negated ? "decimal" : "unsigned");
		tprintf_object_field_string("raw", negated ? "%lld" : "%llu",
					    err);
		if (name)
			tprints_object_field_string("sym", name);
	} else {
		if (!name || xlat_verbose(xlat_verbosity) != XLAT_STYLE_ABBREV)
			tprintf_string(negated ? "%lld" : "%llu", err);
		if (!name || xlat_verbose(xlat_verbosity) == XLAT_STYLE_RAW)
			return;
		(xlat_verbose(xlat_verbosity) == XLAT_STYLE_ABBREV
			? tprintf_string : tprintf_comment)("%s%s",
							    negated ? "-" : "",
							    name);
	}
}

void
tprint_signal(int nr, const char *name)
{
	if (structured_output) {
		tprints_object_type("signal");
		tprintf_object_field_string("raw", "%d", nr);
		if (name)
			tprints_object_field_string("sym", name);
	} else {
		if (!name
		    || xlat_verbose(xlat_verbosity) != XLAT_STYLE_ABBREV)
			PRINT_VAL_D(nr);

		if (name && xlat_verbose(xlat_verbosity) != XLAT_STYLE_RAW) {
			if (xlat_verbose(xlat_verbosity)
			    == XLAT_STYLE_VERBOSE)
				tprints_comment(name);
			else
				tprints_string(name);
		}
	}
}

void
tprint_wait_status(int status, const struct xlat *events)
{
	/*
	 * Here is a tricky presentation problem.  This solution
	 * is still not entirely satisfactory but since there
	 * are no wait status constructors it will have to do.
	 */
	tprint_indirect_begin();
	if (structured_output) {
		tprints_object_type("wait_status");
		tprintf_object_field_string("raw", "%#x", status);
		if (WIFSTOPPED(status)) {
			int sig = WSTOPSIG(status);
			tprints_object_field_string("status", "stopped");
			tprints_object_field_begin("signal");
			tprint_object_begin();
			tprint_signal(sig & 0x7f, signame(sig & 0x7f));
			tprint_object_end();
			tprint_object_field_end();
			if (sig & 0x80)
				tprints_object_field_bool("sig_0x80", true);
			status &= ~W_STOPCODE(sig);
		} else if (WIFSIGNALED(status)) {
			tprints_object_field_string("status", "signaled");
			tprints_object_field_begin("signal");
			tprint_object_begin();
			tprint_signal(WTERMSIG(status),
				      signame(WTERMSIG(status)));
			tprint_object_end();
			tprint_object_field_end();
			if (WCOREDUMP(status))
				tprints_object_field_bool("coredumped", true);
			status &= ~(W_EXITCODE(0, WTERMSIG(status))
				    | WCOREFLAG);
		} else if (WIFEXITED(status)) {
			tprints_object_field_string("status", "exited");
			tprintf_object_field_string("exit_code", "%d",
						    WEXITSTATUS(status));
			status &= ~W_EXITCODE(WEXITSTATUS(status), 0);
		}
#ifdef WIFCONTINUED
		else if (WIFCONTINUED(status)) {
			tprints_object_field_string("status", "continued");
			status &= ~W_CONTINUED;
		}
#endif
		else {
			tprints_object_field_string("status", "unknown");
			status = 0;
		}

		unsigned int event = (unsigned int) status >> 16;
		if (event) {
			tprints_object_field_begin("ptrace_event");
			tprint_object_begin();
			printxval(events, event, "PTRACE_EVENT_???");
			tprint_object_end();
			tprint_object_field_end();
			status &= 0xffff;
		}
		if (status)
			tprintf_object_field_string("remainder", "%#x",
						    status);
	} else {
		tprint_flags_begin();
		if (WIFSTOPPED(status)) {
			int sig = WSTOPSIG(status);
			tprintf_string("{WIFSTOPPED(s) && WSTOPSIG(s) == %s%s}",
				       sprintsigname(sig & 0x7f),
				       sig & 0x80 ? " | 0x80" : "");
			status &= ~W_STOPCODE(sig);
		} else if (WIFSIGNALED(status)) {
			tprintf_string("{WIFSIGNALED(s)"
				       " && WTERMSIG(s) == %s%s}",
				       sprintsigname(WTERMSIG(status)),
				       WCOREDUMP(status)
				       ? " && WCOREDUMP(s)" : "");
			status &= ~(W_EXITCODE(0, WTERMSIG(status))
				    | WCOREFLAG);
		} else if (WIFEXITED(status)) {
			tprintf_string("{WIFEXITED(s) && WEXITSTATUS(s) == %d}",
				       WEXITSTATUS(status));
			status &= ~W_EXITCODE(WEXITSTATUS(status), 0);
		}
#ifdef WIFCONTINUED
		else if (WIFCONTINUED(status)) {
			tprints_string("{WIFCONTINUED(s)}");
			status &= ~W_CONTINUED;
		}
#endif
		else {
			PRINT_VAL_X(status);
			status = 0;
		}

		if (status) {
			unsigned int event = (unsigned int) status >> 16;
			if (event) {
				tprint_flags_or();
				tprint_shift_begin();
				printxval(events, event, "PTRACE_EVENT_???");
				tprint_shift();
				PRINT_VAL_U(16);
				tprint_shift_end();
				status &= 0xffff;
			}
			if (status) {
				tprint_flags_or();
				PRINT_VAL_X(status);
			}
		}
		tprint_flags_end();
	}
	tprint_indirect_end();
}

/*
 * Print a syscall number `nr' followed by its `name', if known,
 * prefixed with `nr_prefix', if any; `pers' is the personality
 * of the number, or -1U when it is not known.
 */
void
tprint_syscall_nr(unsigned long long nr, const char *name,
		  const char *nr_prefix, unsigned int pers)
{
	const enum xlat_style style = xlat_verbose(xlat_verbosity);

	if (structured_output) {
		tprints_object_type("syscall");
		if (name)
			tprints_object_field_string("name", name);
		tprintf_object_field_string("scno", "%llu", nr);
		if (pers != -1U) {
			tprints_object_field_begin("personality");
			tprintf_string("%u", pers);
			tprint_object_field_end();
		}
	} else {
		if (style != XLAT_STYLE_ABBREV || !nr_prefix)
			PRINT_VAL_U(nr);
		if (style != XLAT_STYLE_RAW && name) {
			if (!nr_prefix || style == XLAT_STYLE_VERBOSE)
				tprint_comment_begin();
			if (nr_prefix)
				tprints_string(nr_prefix);
			tprints_string(name);
			if (!nr_prefix || style == XLAT_STYLE_VERBOSE)
				tprint_comment_end();
		}
	}
}

void
tprint_secontext(const char *ctx, unsigned int ctx_len,
		 const char *expected, unsigned int expected_len,
		 unsigned int style)
{
	if (structured_output) {
		tprints_object_field_begin("secontext");
		tprint_object_begin();
		tprints_object_field_bytes("context", ctx, ctx_len);
		if (expected)
			tprints_object_field_bytes("expected", expected,
						   expected_len);
		tprint_object_end();
		tprint_object_field_end();
	} else {
		tprint_space();
		tprint_attribute_begin();
		print_quoted_string_ex(ctx, ctx_len, style, "[]!");
		if (expected) {
			tprints_string("!!");
			print_quoted_string_ex(expected, expected_len, style,
					       "[]!");
		}
		tprint_attribute_end();
	}
}

void
tprint_secontext_pid(const char *ctx, unsigned int ctx_len,
		     unsigned int style)
{
	if (structured_output) {
		free(structured_output->pid_secontext);
		structured_output->pid_secontext = xmalloc(ctx_len + 1);
		memcpy(structured_output->pid_secontext, ctx, ctx_len);
		structured_output->pid_secontext_len = ctx_len;
	} else {
		tprint_attribute_begin();
		print_quoted_string_ex(ctx, ctx_len, style, "[]!");
		tprint_attribute_end();
		tprint_space();
	}
}

static void
tprint_time_fields(const char *type, long long sec, const char *frac_name,
		   const char *frac)
{
	tprints_object_type(type);
	tprints_object_field_begin("fields");
	tprint_object_begin();
	tprintf_object_field_string("tv_sec", "%lld", sec);
	tprints_object_field_string(frac_name, frac);
	tprint_object_end();
	tprint_object_field_end();
}

void
tprint_timespec(long long sec, unsigned long long nsec)
{
	if (structured_output) {
		char frac[sizeof(nsec) * 3];

		xsprintf(frac, "%llu", nsec);
		tprint_time_fields("timespec_t", sec, "tv_nsec", frac);
	} else {
		tprint_struct_begin();
		tprints_field_name("tv_sec");
		PRINT_VAL_D(sec);
		tprint_struct_next();
		tprints_field_name("tv_nsec");
		PRINT_VAL_U(nsec);
		tprint_struct_end();
	}
}

void
tprint_timespec_signed(long long sec, long long nsec)
{
	if (structured_output) {
		char frac[sizeof(nsec) * 3];

		xsprintf(frac, "%lld", nsec);
		tprint_time_fields("timespec_t", sec, "tv_nsec", frac);
	} else {
		tprint_struct_begin();
		tprints_field_name("tv_sec");
		PRINT_VAL_D(sec);
		tprint_struct_next();
		tprints_field_name("tv_nsec");
		PRINT_VAL_D(nsec);
		tprint_struct_end();
	}
}

void
tprint_timespec_sym(long long sec, unsigned long long nsec, const char *sym)
{
	if (structured_output) {
		tprint_timespec(sec, nsec);
		tprints_object_field_string("sym", sym);
	} else {
		if (xlat_verbose(xlat_verbosity) != XLAT_STYLE_ABBREV)
			tprint_timespec(sec, nsec);
		if (xlat_verbose(xlat_verbosity) == XLAT_STYLE_VERBOSE)
			tprints_comment(sym);
		else if (xlat_verbose(xlat_verbosity) == XLAT_STYLE_ABBREV)
			tprints_string(sym);
	}
}

void
tprint_timeval(long long sec, unsigned long long usec)
{
	if (structured_output) {
		char frac[sizeof(usec) * 3];

		xsprintf(frac, "%llu", usec);
		tprint_time_fields("timeval_t", sec, "tv_usec", frac);
	} else {
		tprint_struct_begin();
		tprints_field_name("tv_sec");
		PRINT_VAL_D(sec);
		tprint_struct_next();
		tprints_field_name("tv_usec");
		PRINT_VAL_U(usec);
		tprint_struct_end();
	}
}

void
tprints_timestamp_comment(const char *str)
{
	if (!structured_output)
		tprints_comment(str);
}

void
tprint_time_t(long long sec, const char *str)
{
	if (structured_output) {
		tprints_object_type("time_t");
		tprintf_object_field_string("raw", "%lld", sec);
	} else {
		PRINT_VAL_D(sec);
		tprints_comment(str);
	}
}

void
tprint_ticks(unsigned long long val, long freq, unsigned int precision)
{
	if (structured_output) {
		tprints_object_type("ticks");
		tprintf_object_field_string("raw", "%llu", val);
		tprintf_object_field_string("hz", "%ld", freq);
		tprintf_object_field_string("precision", "%u", precision);
	} else {
		PRINT_VAL_U(val);
		if (xlat_verbose(xlat_verbosity) != XLAT_STYLE_RAW
		    && freq > 0 && val > 0)
			print_ticks_comment(val, freq, precision, false);
	}
}

void
tprint_ticks_d(long long val, long freq, unsigned int precision)
{
	if (structured_output) {
		tprints_object_type("ticks");
		tprintf_object_field_string("raw", "%lld", val);
		tprintf_object_field_string("hz", "%ld", freq);
		tprintf_object_field_string("precision", "%u", precision);
	} else {
		PRINT_VAL_D(val);
		if (xlat_verbose(xlat_verbosity) != XLAT_STYLE_RAW
		    && freq > 1 && val != 0) {
			const unsigned long long magnitude =
				val < 0 ? -(unsigned long long) val
					: (unsigned long long) val;

			print_ticks_comment(magnitude, freq, precision,
					    val < 0);
		}
	}
}

void
tprint_clockid_fd(int clockid, unsigned int fd)
{
	if (structured_output) {
		tprints_object_type("clockid");
		tprintf_object_field_string("raw", "%d", clockid);
		tprints_object_field_string("kind", "fd");
		tprintf_object_field_string("fd", "%u", fd);
	} else {
		PRINT_VAL_D(clockid);
		if (xlat_verbose(xlat_verbosity) != XLAT_STYLE_RAW) {
			tprint_comment_begin();
			tprints_fn_begin("FD_TO_CLOCKID");
			PRINT_VAL_U(fd);
			tprint_fn_end();
			tprint_comment_end();
		}
	}
}

/*
 * Start printing a CPU clock id; return false if its clock part
 * is not to be printed.
 */
bool
tprint_clockid_cpu_begin(int clockid, int pid, bool per_thread)
{
	bool print_clock = true;

	if (structured_output) {
		tprints_object_type("clockid");
		tprintf_object_field_string("raw", "%d", clockid);
		tprints_object_field_string("kind", "cpu");
		tprints_object_field_begin("pid");
		tprint_object_begin();
		tprints_object_type(per_thread ? "tid" : "tgid");
		tprintf_object_field_string("raw", "%d", pid);
		tprint_object_end();
		tprint_object_field_end();
		tprints_object_field_bool("per_thread", per_thread);
		tprints_object_field_begin("cpu_clock");
		tprint_object_begin();
	} else {
		PRINT_VAL_D(clockid);
		if (xlat_verbose(xlat_verbosity) == XLAT_STYLE_RAW) {
			print_clock = false;
		} else {
			tprint_comment_begin();
			tprints_fn_begin(per_thread ? "MAKE_THREAD_CPUCLOCK"
						    : "MAKE_PROCESS_CPUCLOCK");
			PRINT_VAL_D(pid);
			tprint_fn_next();
		}
	}

	return print_clock;
}

void
tprint_clockid_cpu_end(void)
{
	if (structured_output) {
		tprint_object_end();
		tprint_object_field_end();
	} else {
		tprint_fn_end();
		tprint_comment_end();
	}
}

void
tprint_clockid_aux(int clockid, unsigned int index)
{
	if (structured_output) {
		tprints_object_type("clockid");
		tprintf_object_field_string("raw", "%#x", clockid);
		tprints_object_field_string("kind", "aux");
		tprintf_object_field_string("index", "%u", index);
	} else {
		const enum xlat_style style = xlat_verbose(xlat_verbosity);

		if (style != XLAT_STYLE_ABBREV)
			PRINT_VAL_X(clockid);
		if (style != XLAT_STYLE_RAW) {
			if (style == XLAT_STYLE_VERBOSE)
				tprint_comment_begin();
			print_xlat_ex(clockid - index, "CLOCK_AUX",
				      XLAT_STYLE_ABBREV);
			tprint_plus();
			PRINT_VAL_U(index);
			if (style == XLAT_STYLE_VERBOSE)
				tprint_comment_end();
		}
	}
}

void
tprint_kernel_version(unsigned long version)
{
	const unsigned long ver_major = version >> 16;
	const unsigned long ver_minor = (version >> 8) & 0xFF;
	const unsigned long ver_patch = version & 0xFF;

	if (structured_output) {
		tprints_object_type("kernel_version");
		tprintf_object_field_string("raw", "%lu", version);
		tprintf_object_field_string("major", "%lu", ver_major);
		tprintf_object_field_string("minor", "%lu", ver_minor);
		tprintf_object_field_string("patch", "%lu", ver_patch);
	} else {
		if (xlat_verbose(xlat_verbosity) != XLAT_STYLE_ABBREV)
			PRINT_VAL_X(version);

		if (xlat_verbose(xlat_verbosity) != XLAT_STYLE_RAW) {
			if (xlat_verbose(xlat_verbosity) == XLAT_STYLE_VERBOSE)
				tprint_comment_begin();

			tprints_fn_begin("KERNEL_VERSION");
			PRINT_VAL_U(ver_major);

			tprint_fn_next();
			PRINT_VAL_U(ver_minor);

			tprint_fn_next();
			PRINT_VAL_U(ver_patch);
			tprint_fn_end();

			if (xlat_verbose(xlat_verbosity) == XLAT_STYLE_VERBOSE)
				tprint_comment_end();
		}
	}
}

void
tprint_ifindex(unsigned int ifindex, const char *name)
{
	if (structured_output) {
		tprints_object_type("ifindex");
		tprintf_object_field_string("raw", "%u", ifindex);
		if (name)
			tprints_object_field_string("ifname", name);
	} else {
		char *str = name ? xasprintf("if_nametoindex(\"%s\")", name)
				 : NULL;

		print_xlat_ex(ifindex, str, XLAT_STYLE_FMT_U);
		free(str);
	}
}

void
tprint_ip_addr(const char *var_name, bool v6, const void *addr,
	       unsigned int len, const char *str)
{
	if (structured_output) {
		if (var_name)
			tprints_field_name(var_name);

		tprints_object_type("ip_addr");
		tprints_object_field_begin("family");
		tprint_object_begin();
		tprints_object_type("const");
		tprintf_object_field_string("raw", "%#x",
					    v6 ? AF_INET6 : AF_INET);
		tprints_object_field_string("sym",
					    v6 ? "AF_INET6" : "AF_INET");
		tprint_object_end();
		tprint_object_field_end();
		tprints_object_field_string("addr", str);
	} else if (!v6) {
		if (var_name)
			tprints_field_name(var_name);

		if (xlat_verbose(xlat_verbosity) != XLAT_STYLE_ABBREV)
			print_quoted_string(addr, len, QUOTE_FORCE_HEX);

		if (xlat_verbose(xlat_verbosity) == XLAT_STYLE_RAW)
			return;

		if (xlat_verbose(xlat_verbosity) == XLAT_STYLE_VERBOSE)
			tprint_comment_begin();

		tprints_fn_begin("inet_addr");
		print_quoted_string(str, strlen(str) + 1, QUOTE_0_TERMINATED);
		tprint_fn_end();

		if (xlat_verbose(xlat_verbosity) == XLAT_STYLE_VERBOSE)
			tprint_comment_end();
	} else {
		if (xlat_verbose(xlat_verbosity) != XLAT_STYLE_ABBREV) {
			if (var_name)
				tprints_field_name(var_name);
			print_quoted_string(addr, len, QUOTE_FORCE_HEX);
		}

		if (xlat_verbose(xlat_verbosity) == XLAT_STYLE_RAW)
			return;

		if (xlat_verbose(xlat_verbosity) == XLAT_STYLE_VERBOSE)
			tprint_comment_begin();

		tprints_fn_begin("inet_pton");
		print_xlat_ex(AF_INET6, "AF_INET6", XLAT_STYLE_ABBREV);

		tprint_fn_next();
		print_quoted_string(str, strlen(str) + 1, QUOTE_0_TERMINATED);

		if (var_name &&
		    (xlat_verbose(xlat_verbosity) == XLAT_STYLE_ABBREV)) {
			tprint_fn_next();
			tprintf_string("&%s", var_name);
		}
		tprint_fn_end();

		if (xlat_verbose(xlat_verbosity) == XLAT_STYLE_VERBOSE)
			tprint_comment_end();
	}
}

void
tprint_mac_addr(const void *addr, unsigned int size, const char *str)
{
	if (structured_output) {
		if (str) {
			tprints_object_type("mac");
			tprints_object_field_string("value", str);
		} else {
			tprints_object_type("bytes");
			print_quoted_string(addr, size, QUOTE_FORCE_HEX);
		}
	} else {
		if (!str || xlat_verbose(xlat_verbosity) != XLAT_STYLE_ABBREV)
			print_quoted_string(addr, size, QUOTE_FORCE_HEX);
		if (!str || xlat_verbose(xlat_verbosity) == XLAT_STYLE_RAW)
			return;
		(xlat_verbose(xlat_verbosity) == XLAT_STYLE_VERBOSE
			? tprints_comment : tprints_string)(str);
	}
}

static const char *
hton_fn_name(unsigned int size)
{
	return size == 2 ? "htons" : size == 4 ? "htonl" : "htobe64";
}

void
tprint_fn_hton_begin(unsigned int size)
{
	if (structured_output)
		return;

	tprints_fn_begin(hton_fn_name(size));
}

void
tprint_fn_hton_end(unsigned int size)
{
	if (structured_output) {
		tprints_object_field_string("byteorder", "big");
		tprints_object_field_begin("size");
		tprintf_string("%u", size);
		tprint_object_field_end();
	} else {
		tprint_fn_end();
	}
}

void
tprint_ax25_addr(const void *call, unsigned int size, enum xlat_style style,
		 const char *str)
{
	if (structured_output) {
		tprints_object_type("ax25_address");
		print_quoted_string(call, size, QUOTE_FORCE_HEX);
	} else {
		if (style != XLAT_STYLE_ABBREV) {
			tprint_struct_begin();
			tprints_field_name("ax25_call");
			print_quoted_string(call, size, QUOTE_FORCE_HEX);
			tprint_struct_end();
		}

		if (style == XLAT_STYLE_VERBOSE)
			tprints_comment(str);
		else if (style == XLAT_STYLE_ABBREV)
			tprints_string(str);
	}
}

/*
 * Print an unsigned value `val' that the tracee stores at `raw' in network
 * byte order in `size' bytes.
 */
void
tprint_net_uint(const void *raw, unsigned int size, unsigned long long val)
{
	if (structured_output) {
		PRINT_VAL_U(val);
		tprint_fn_hton_end(size);
	} else {
		if (xlat_verbose(xlat_verbosity) != XLAT_STYLE_ABBREV)
			print_quoted_string(raw, size, QUOTE_FORCE_HEX);

		if (xlat_verbose(xlat_verbosity) == XLAT_STYLE_RAW)
			return;

		if (xlat_verbose(xlat_verbosity) == XLAT_STYLE_VERBOSE)
			tprint_comment_begin();

		tprint_fn_hton_begin(size);
		PRINT_VAL_U(val);
		tprint_fn_hton_end(size);

		if (xlat_verbose(xlat_verbosity) == XLAT_STYLE_VERBOSE)
			tprint_comment_end();
	}
}

void
tprint_net_port(const void *raw, unsigned int port)
{
	tprint_net_uint(raw, 2, port);
}

void
tprints_object_field_null(const char *field)
{
	if (!structured_output)
		return;

	tprints_object_field_begin(field);
	tprints_string(JSON_NULL);
	tprint_object_field_end();
}

void
tprint_net_xval(const void *raw, unsigned int size, const struct xlat *xlat,
		unsigned long long val, const char *dflt)
{
	if (structured_output) {
		printxval_ex(xlat, val, dflt, XLAT_STYLE_ABBREV);
		tprint_fn_hton_end(size);
	} else {
		if (xlat_verbose(xlat_verbosity) != XLAT_STYLE_ABBREV)
			print_quoted_string(raw, size, QUOTE_FORCE_HEX);

		if (xlat_verbose(xlat_verbosity) == XLAT_STYLE_RAW)
			return;

		if (xlat_verbose(xlat_verbosity) == XLAT_STYLE_VERBOSE)
			tprint_comment_begin();

		tprint_fn_hton_begin(size);
		printxval_ex(xlat, val, dflt, XLAT_STYLE_ABBREV);
		tprint_fn_hton_end(size);

		if (xlat_verbose(xlat_verbosity) == XLAT_STYLE_VERBOSE)
			tprint_comment_end();
	}
}

void
tprint_hton_xlat(unsigned long long stored, unsigned long long val,
		 const char *sym, unsigned int size)
{
	if (structured_output) {
		print_xlat_ex(val, sym, XLAT_STYLE_DEFAULT);
		tprint_fn_hton_end(size);
	} else {
		char *str = xasprintf("%s(%s)", hton_fn_name(size), sym);

		print_xlat_ex(stored, str, XLAT_STYLE_DEFAULT);
		free(str);
	}
}

/*
 * Print the keyboard key `key' of KDGKBENT and KDSKBENT, named `sym' if it
 * has a name; otherwise, it is described by its key type `type', decoded
 * using `type_xlat', and its key value `value', a character if `is_char'.
 */
void
tprint_kd_key(unsigned int key, const char *sym, const struct xlat *type_xlat,
	      unsigned int type, unsigned int value, bool is_char)
{
	if (structured_output) {
		tprints_object_type("kd_key");
		tprintf_object_field_string("raw", "%#x", key);
		if (sym) {
			tprints_object_field_string("sym", sym);
		} else {
			tprints_object_field_begin("key_type");
			tprint_object_begin();
			printxvals_ex(type, NULL, XLAT_STYLE_DEFAULT,
				      type_xlat, NULL);
			tprint_object_end();
			tprint_object_field_end();
			tprints_object_field_begin("key_value");
			tprint_object_begin();
			if (is_char)
				tprint_char(value);
			else
				PRINT_VAL_X(value);
			tprint_object_end();
			tprint_object_field_end();
		}
	} else {
		PRINT_VAL_X(key);

		if (xlat_verbose(xlat_verbosity) != XLAT_STYLE_RAW) {
			if (sym) {
				tprints_comment(sym);
			} else {
				tprint_comment_begin();
				tprints_fn_begin("K");
				printxvals_ex(type, NULL, XLAT_STYLE_ABBREV,
					      type_xlat, NULL);
				tprint_fn_next();
				if (is_char)
					print_char(value,
						   SCF_QUOTES | SCF_ESC_WS);
				else
					PRINT_VAL_X(value);
				tprint_fn_end();
				tprint_comment_end();
			}
		}
	}
}

/*
 * Print the KDMKTONE argument: the tone of the frequency `freq' (in Hz)
 * that lasts `ticks' milliseconds, set by the PIT counter value `count';
 * `freq' is 0 when the tone is turned off.
 */
void
tprint_kd_tone(unsigned int ticks, unsigned int count, unsigned int freq)
{
	if (structured_output) {
		tprints_object_type("kd_tone");
		tprintf_object_field_string("raw", "%#x", ticks << 16 | count);
		tprintf_object_field_string("ticks", "%u", ticks);
		tprintf_object_field_string("count", "%u", count);
		tprintf_object_field_string("freq_hz", "%u", freq);
	} else {
		tprint_flags_begin();
		if (ticks) {
			tprint_shift_begin();
			PRINT_VAL_U(ticks);
			tprint_shift();
			PRINT_VAL_U(16);
			tprint_shift_end();
			tprint_flags_or();
		}
		PRINT_VAL_U(count);
		tprint_flags_end();

		if (xlat_verbose(xlat_verbosity) != XLAT_STYLE_RAW) {
			if (freq)
				tprintf_comment("%u Hz, %u ms", freq, ticks);
			else
				tprints_comment("off");
		}
	}
}

/*
 * Print the I/O port number `port' of KDADDIO and KDDELIO; when `gp' is set,
 * the port is the graphics port `gp_index' counting from GPFIRST.
 */
void
tprint_kd_io_port(unsigned long long port, bool gp,
		  unsigned long long gp_index)
{
	if (structured_output) {
		tprints_object_type("kd_io_port");
		tprintf_object_field_string("raw", "%#llx", port);
		if (gp)
			tprintf_object_field_string("gp_index", "%llu",
						    gp_index);
	} else {
		PRINT_VAL_X(port);

		if (gp && xlat_verbose(xlat_verbosity) != XLAT_STYLE_RAW)
			tprintf_comment("GPFIRST + %llu", gp_index);
	}
}

/*
 * Print the PIT counter value `count' that sets the frequency `freq'
 * (in Hz) of the PC speaker, 0 meaning that the speaker is turned off.
 */
void
tprint_pit_count(unsigned long long count, unsigned int freq)
{
	if (structured_output) {
		tprints_object_type("pit_count");
		tprintf_object_field_string("raw", "%llu", count);
		tprintf_object_field_string("freq_hz", "%u", freq);
	} else {
		PRINT_VAL_U(count);
		if (xlat_verbose(xlat_verbosity) != XLAT_STYLE_RAW) {
			if (freq)
				tprintf_comment("%u Hz", freq);
			else
				tprints_comment("off");
		}
	}
}

/*
 * Start printing a quotactl command; return false if its parts
 * are not to be printed.
 */
bool
tprint_qcmd_begin(unsigned int qcmd)
{
	const enum xlat_style style = xlat_verbose(xlat_verbosity);

	if (structured_output) {
		tprints_object_type("qcmd_op");
		tprintf_object_field_string("raw", "%#x", qcmd);
		tprints_object_field_begin("cmd");
		tprint_object_begin();
	} else {
		if (style != XLAT_STYLE_ABBREV)
			PRINT_VAL_U(qcmd);
		if (style != XLAT_STYLE_RAW) {
			if (style == XLAT_STYLE_VERBOSE)
				tprint_comment_begin();
			tprints_fn_begin("QCMD");
		}
	}

	return structured_output || style != XLAT_STYLE_RAW;
}

void
tprint_qcmd_next(void)
{
	if (structured_output) {
		tprint_object_end();
		tprint_object_field_end();
		tprints_object_field_begin("quota_type");
		tprint_object_begin();
	} else {
		tprint_fn_next();
	}
}

void
tprint_qcmd_end(void)
{
	if (structured_output) {
		tprint_object_end();
		tprint_object_field_end();
	} else {
		tprint_fn_end();

		if (xlat_verbose(xlat_verbosity) == XLAT_STYLE_VERBOSE)
			tprint_comment_end();
	}
}

void
tprint_ioctl_cmd_xval(const struct xlat *xlat, unsigned long long val,
		      const char *dflt)
{
	if (structured_output) {
		printxval_ex(xlat, val, dflt, XLAT_STYLE_ABBREV);
	} else {
		const bool abbrev =
			xlat_verbose(xlat_verbosity) != XLAT_STYLE_VERBOSE;

		printxval_ex(xlat, val, abbrev ? dflt : "",
			     abbrev ? XLAT_STYLE_DEFAULT : XLAT_STYLE_ABBREV);
	}
}

void
tprint_ioctl_op_begin(unsigned int code)
{
	if (structured_output) {
		tprints_object_type("ioctl_op");
		tprintf_object_field_string("raw", "%#x", code);
		tprint_ioctl_cmds_reset();
	} else {
		if (xlat_verbosity != XLAT_STYLE_ABBREV)
			PRINT_VAL_X(code);
		if (xlat_verbosity == XLAT_STYLE_VERBOSE)
			tprint_comment_begin();
	}
}

/*
 * Finish printing an ioctl command number that consists of `dir', `type',
 * `nr', and `size' parts; `unknown' tells that no name has been printed
 * for it.
 */
void
tprint_ioctl_op_end(bool unknown, unsigned int dir, unsigned int type,
		    unsigned int nr, unsigned int size,
		    const struct xlat *dir_xlat)
{
	if (structured_output) {
		tprint_ioctl_cmds_finish();

		tprints_object_field_begin("dir");
		tprint_object_begin();
		printflags_ex(dir, "_IOC_???", XLAT_STYLE_ABBREV, dir_xlat,
			      NULL);
		tprint_object_end();
		tprint_object_field_end();

		tprintf_object_field_string("ioc_type", "%#x", type);
		tprintf_object_field_string("ioc_nr", "%#x", nr);
		tprintf_object_field_string("ioc_size", "%#x", size);
	} else {
		if (unknown) {
			const bool abbrev = xlat_verbose(xlat_verbosity)
					    != XLAT_STYLE_VERBOSE;

			tprints_fn_begin("_IOC");

			tprint_flags_begin();
			printflags_ex(dir, abbrev ? "_IOC_???" : "",
				      abbrev ? XLAT_STYLE_DEFAULT
					     : XLAT_STYLE_ABBREV,
				      dir_xlat, NULL);
			tprint_flags_end();

			tprint_fn_next();
			PRINT_VAL_X(type);

			tprint_fn_next();
			PRINT_VAL_X(nr);

			tprint_fn_next();
			PRINT_VAL_X(size);

			tprint_fn_end();
		}
		if (xlat_verbosity == XLAT_STYLE_VERBOSE)
			tprint_comment_end();
	}
}

void
tprint_ioctl_cmds_reset(void)
{
	if (structured_output)
		structured_output->ioctl_cmds_open = false;
}

void
tprint_ioctl_cmds_finish(void)
{
	if (structured_output && structured_output->ioctl_cmds_open) {
		tprint_list_end();
		tprint_object_field_end();
		structured_output->ioctl_cmds_open = false;
	}
}

void
tprints_ioctl_cmd(const char *name)
{
	if (structured_output) {
		tprint_ioctl_cmds_lazy_open();
		tprint_list_element_begin();
		tprint_object_begin();
		tprints_object_type("ioctl_cmd");
		tprints_object_field_string("name", name);
		tprint_object_end();
		tprint_list_element_end();
	} else {
		tprints_string(name);
	}
}

void
tprints_ioctl_cmd_begin(const char *name)
{
	if (structured_output) {
		tprint_ioctl_cmds_lazy_open();
		tprint_list_element_begin();
		tprint_object_begin();
		tprints_object_type("ioctl_cmd");
		tprints_object_field_string("name", name);
		tprints_object_field_begin("args");
		tprint_list_begin();
		tprint_list_element_begin();
		tprint_object_begin();
	} else {
		tprints_fn_begin(name);
	}
}

void
tprint_ioctl_cmd_next(void)
{
	if (structured_output) {
		tprint_object_end();
		tprint_list_element_end();
		tprint_list_element_begin();
		tprint_object_begin();
	} else {
		tprint_fn_next();
	}
}

void
tprint_ioctl_cmd_end(void)
{
	if (structured_output) {
		tprint_object_end();
		tprint_list_element_end();
		tprint_list_end();
		tprint_object_field_end();
		tprint_object_end();
		tprint_list_element_end();
	} else {
		tprint_fn_end();
	}
}

void
tprint_bpf_insn_begin(bool jump)
{
	if (structured_output) {
		tprints_object_type("bpf_insn");
		tprints_object_field_string("kind", jump ? "jump" : "stmt");
		tprints_object_field_begin("code");
		tprint_object_begin();
	} else {
		tprints_fn_begin(jump ? "BPF_JUMP" : "BPF_STMT");
	}
}

void
tprint_bpf_insn_k(void)
{
	if (structured_output) {
		tprint_object_end();
		tprint_object_field_end();
		tprints_object_field_begin("k");
		tprint_object_begin();
	} else {
		tprint_fn_next();
	}
}

void
tprint_bpf_insn_end(bool jump, unsigned int jt, unsigned int jf)
{
	if (structured_output) {
		tprint_object_end();
		tprint_object_field_end();
		if (jump) {
			tprintf_object_field_string("jt", "%u", jt);
			tprintf_object_field_string("jf", "%u", jf);
		}
	} else {
		if (jump) {
			tprint_fn_next();
			PRINT_VAL_X(jt);
			tprint_fn_next();
			PRINT_VAL_X(jf);
		}
		tprint_fn_end();
	}
}

void
tprint_skf_off_begin(unsigned int raw, unsigned int base,
		     const char *base_name)
{
	if (structured_output) {
		tprints_object_type("skf_off");
		tprintf_object_field_string("raw", "%#x", raw);
		tprints_object_field_begin("base");
		tprint_object_begin();
		tprint_type_const();
		tprintf_object_field_string("raw", "%#x", base);
		tprints_object_field_string("sym", base_name);
		tprint_object_end();
		tprint_object_field_end();
		tprints_object_field_begin("offset");
		tprint_object_begin();
	} else {
		print_xlat_ex(base, base_name, XLAT_STYLE_DEFAULT);
		tprint_plus();
	}
}

void
tprint_skf_off_end(void)
{
	if (structured_output) {
		tprint_object_end();
		tprint_object_field_end();
	}
}

void
tprint_uring_restriction_op_begin(const struct xlat *xlat, unsigned int opcode,
				  const char *dflt)
{
	if (structured_output) {
		const char *sym = xlookup(xlat, opcode);

		tprints_object_type("uring_restriction_op");
		tprintf_object_field_string("raw", "%#x", opcode);
		if (sym)
			tprints_object_field_string("sym", sym);
		else
			tprints_object_field_string("sym_pattern", dflt);
	} else {
		printxval(xlat, opcode, dflt);
	}
}

void
tprint_uring_restriction_op_next(void)
{
	if (structured_output) {
		tprints_object_field_begin("fields");
		tprint_object_begin();
		structured_output->uring_restriction_op_fields = true;
	} else {
		tprint_struct_next();
	}
}

void
tprint_uring_restriction_op_unknown(unsigned int op)
{
	if (structured_output)
		tprintf_object_field_string("op", "%#x", op);
	else
		tprintf_comment("op: %#x", op);
}

void
tprint_uring_restriction_op_end(void)
{
	if (structured_output
	    && structured_output->uring_restriction_op_fields) {
		tprint_union_field_value_end();
		tprint_object_end();
		tprint_object_field_end();
		structured_output->uring_restriction_op_fields = false;
	}
}

/* Syscall return values. */

void
tprint_sysret_begin(void)
{
	if (structured_output) {
		if (structured_output->exit_args_lost) {
			tprints_object_field_bool("exit_args_lost", true);
			structured_output->exit_args_lost = false;
		}
		tprints_object_field_begin("return");
		tprint_object_begin();
		return;
	}

	tprint_color_seq(COLOR_PUNCT);
	tprints_string("=");
	tprint_color_seq(COLOR_RESET);
}

void
tprints_sysret_next(const char *name)
{
	if (structured_output)
		return;

	tprint_color_seq(COLOR_RESET);
	tprint_space();
	if (color_is_enabled && name) {
		if (!strcmp(name, "error") ||
		    !strcmp(name, "errno") ||
		    !strcmp(name, "strerror")) {
			tprint_color_seq(COLOR_ERROR);
			return;
		}
	}
	tprint_color_seq(COLOR_RETVAL);
}

void
tprints_sysret_string(const char *name, const char *str)
{
	tprints_sysret_next(name);
	if (structured_output)
		tprints_object_field_string(name, str);
	else
		tprintf_string("(%s)", str);
}

void
tprint_sysret_xlat_val(unsigned long long val, bool hex,
		       const struct xlat *xlat)
{
	if (structured_output) {
		printxvals_ex(val, NULL,
			      hex ? XLAT_STYLE_FMT_X : XLAT_STYLE_FMT_U,
			      xlat, NULL);
	} else {
		if (hex)
			PRINT_VAL_X(val);
		else
			PRINT_VAL_U(val);
	}
}

void
tprint_sysret_flags_val(unsigned long long val, const struct xlat *xlat)
{
	if (structured_output)
		printflags_ex(val, NULL, XLAT_STYLE_DEFAULT, xlat, NULL);
	else
		PRINT_VAL_X(val);
}

void
tprint_sysret_printer_val(unsigned long long val, bool hex,
			  void (*printer)(unsigned long long val,
					  enum xlat_style style))
{
	if (structured_output) {
		printer(val, XLAT_STYLE_DEFAULT);
	} else {
		if (hex)
			PRINT_VAL_X(val);
		else
			PRINT_VAL_U(val);
		if (xlat_verbose(xlat_verbosity) != XLAT_STYLE_RAW) {
			tprints_sysret_next("retstr");
			tprints_string("(");
			/* The return string is printed in one color. */
			const bool color = color_is_enabled;
			color_is_enabled = false;
			printer(val, XLAT_STYLE_ABBREV);
			color_is_enabled = color;
			tprints_string(")");
		}
	}
}

void
tprints_sysret_xlat_sym(const char *sym)
{
	if (!structured_output && sym)
		tprints_sysret_string("retstr", sym);
}

static bool sysret_result_open;
static bool sysret_result_color;

void
tprint_sysret_result_begin(const char *type, unsigned long long val)
{
	if (structured_output) {
		structured_output->sysret_result_field_open = false;
		tprints_object_type(type);
		tprintf_object_field_string("raw", "%llu", val);
	} else {
		sysret_result_open = false;
		PRINT_VAL_U(val);
	}
}

static void
tprint_sysret_result_field_close(void)
{
	if (structured_output->sysret_result_field_open) {
		tprint_object_end();
		tprint_object_field_end();
		structured_output->sysret_result_field_open = false;
	}
}

void
tprint_sysret_value_begin(unsigned long long val, bool hex)
{
	if (structured_output) {
		structured_output->sysret_result_field_open = false;
	} else {
		sysret_result_open = false;
		if (hex)
			PRINT_VAL_X(val);
		else
			PRINT_VAL_U(val);
	}
}

void
tprint_sysret_result_start(void)
{
	if (structured_output)
		structured_output->sysret_result_field_open = false;
	else
		sysret_result_open = false;
}

static void
tprint_sysret_result_sep(void)
{
	if (sysret_result_open) {
		tprints_string(", ");
	} else {
		tprints_sysret_next("retstr");
		tprints_string("(");
		sysret_result_open = true;
		/* The return string is printed in one color. */
		sysret_result_color = color_is_enabled;
		color_is_enabled = false;
	}
}

void
tprints_sysret_result_field(const char *name, bool labeled)
{
	if (structured_output) {
		tprint_sysret_result_field_close();
		tprints_object_field_begin(name);
		tprint_object_begin();
		structured_output->sysret_result_field_open = true;
	} else {
		tprint_sysret_result_sep();
		if (labeled) {
			tprints_string(name);
			tprints_string(" ");
		}
	}
}

void
tprints_sysret_result_field_eq(const char *name)
{
	if (structured_output) {
		tprints_sysret_result_field(name, false);
	} else {
		tprint_sysret_result_sep();
		tprints_string(name);
		tprints_string("=");
	}
}

void
tprints_sysret_result_note(const char *note)
{
	if (!structured_output) {
		tprint_sysret_result_sep();
		tprints_string(note);
	}
}

void
tprints_sysret_result_sym(const char *sym)
{
	if (structured_output) {
		tprint_sysret_result_field_close();
		tprints_object_field_string("sym", sym);
	} else {
		tprints_sysret_result_note(sym);
	}
}

void
tprint_sysret_result_end(void)
{
	if (structured_output) {
		tprint_sysret_result_field_close();
	} else if (sysret_result_open) {
		tprints_string(")");
		color_is_enabled = sysret_result_color;
	}
}

void
tprint_sysret_result_list_begin(void)
{
	if (structured_output)
		tprint_array_begin();
}

void
tprint_sysret_result_list_next(void)
{
	if (structured_output)
		tprint_array_next();
	else
		tprints_string(", ");
}

void
tprint_sysret_result_list_end(void)
{
	if (structured_output)
		tprint_array_end();
}

void
tprint_sysret_pseudo_rval(void)
{
	if (structured_output) {
		tprints_object_type("unavailable");
		return;
	}
	tprints_string("?");
}

void
tprint_sysret_interrupted(void)
{
	if (structured_output) {
		tprints_object_type("interrupted");
		return;
	}
	tprints_string("?");
}

void
tprint_sysret_errno(unsigned long u_error, const char *sym, const char *str)
{
	if (structured_output) {
		tprints_object_field_begin("errno");
		tprint_object_begin();
		tprints_object_type("errno");
		tprintf_object_field_string("raw", "%lu", u_error);
		if (sym)
			tprints_object_field_string("sym", sym);
		tprints_object_field_string("strerror", str);
		tprint_object_end();
		tprint_object_field_end();
	} else if (sym) {
		tprints_sysret_next("error");
		tprints_string(sym);
		tprints_sysret_string("strerror", str);
	} else {
		tprints_sysret_next("strerror");
		tprintf_string("(errno %lu)", u_error);
	}
}

void
tprint_sysret_end(void)
{
	if (structured_output) {
		tprint_object_end();
		tprint_object_field_end();
	}
}

/* Syscall event tail. */

void
tprint_syscall_duration(long long sec, long nsec)
{
	const int width = timescale_width(Tflag_scale);

	if (structured_output) {
		tprints_object_field_begin("duration");
		tprint_object_begin();
		tprints_object_type("duration");
		tprintf_object_field_string("seconds", "%lld", sec);
		tprintf_object_field_string("nanoseconds", "%ld", nsec);
		tprintf_object_field_string("precision", "%d", width);
		tprint_object_end();
		tprint_object_field_end();
		return;
	}

	tprints_sysret_next("time");
	tprint_associated_info_begin();
	PRINT_VAL_D(sec);
	if (width) {
		tprintf_string(".%0*ld", width,
			       nsec / (long) Tflag_scale);
	}
	tprint_associated_info_end();
}

void
tprint_sysret_injected(void)
{
	if (structured_output)
		tprints_object_field_bool("injected", true);
	else
		tprints_sysret_string("inject", "INJECTED");
}

void
tprint_sysret_injected_args(bool retval)
{
	if (structured_output) {
		if (retval)
			tprints_object_field_bool("injected", true);
	} else {
		tprints_sysret_string("inject",
				      retval ? "INJECTED: args, retval"
					     : "INJECTED: args");
	}
}

void
tprint_sysret_delayed(void)
{
	if (structured_output)
		tprints_object_field_bool("delayed", true);
	else
		tprints_sysret_string("delay", "DELAYED");
}

void
tprint_sysret_sanitized(void)
{
	if (!structured_output)
		tprints_sysret_string("sanitize", "SANITIZED");
}

void
tprint_syscall_poked_args(unsigned int poked)
{
	if (structured_output) {
		structured_output->injected_args = poked;
	}
}

void
tprint_value_sanitized(void)
{
	if (structured_output)
		tprints_object_field_bool("sanitized", true);
}

void
tprint_exit_args_lost(void)
{
	if (structured_output) {
		structured_output->exit_args_lost = true;
	} else {
		tprint_space();
		tprints_string("<unfinished ...>");
	}
}

void
tprint_event_end(void)
{
	if (!structured_output) {
		tprint_color_seq(COLOR_RESET);
		return;
	}

	structured_output->injected_args = 0;
	tprints_string(JSON_OBJ_END);
	json_stack_pop();
}

void
tprint_event_trailers(void (*print_fn)(struct tcb *), struct tcb *tcp)
{
	if (structured_output)
		print_fn(tcp);
}

void
tprint_line_trailers(void (*print_fn)(struct tcb *), struct tcb *tcp)
{
	if (!structured_output)
		print_fn(tcp);
}

void
tprint_syscall_exit_line_end(void)
{
	if (!structured_output) {
		tprint_event_end();
		tprint_newline();
	}
}

void
tprint_syscall_exit_event_end(void)
{
	if (structured_output) {
		tprint_event_end();
		tprint_newline();
	}
}

/* Event prefixes. */

void
tprintf_event_start(const char *type)
{
	if (!structured_output)
		return;

	json_stack_reset();
	tprint_object_begin();
	tprints_object_field_begin("event");
	tprintf_string_value("%s", type);
	tprint_object_field_end();
}

/* Emit a NUL-terminated string as a "field": [b0, b1, ...] decimal array. */
static void
tprint_event_time(const char *name, const char *type,
		  struct structured_time *t)
{
	if (!t->set)
		return;
	tprints_object_field_begin(name);
	tprint_object_begin();
	tprints_object_type(type);
	tprintf_object_field_string("seconds", "%lld", t->sec);
	tprintf_object_field_string("nanoseconds", "%ld", t->nsec);
	tprintf_object_field_string("precision", "%u", t->precision);
	tprint_object_end();
	tprint_object_field_end();
	t->set = false;
}

void
tprints_event_pid(int pid, const char *comm)
{
	tprints_object_field_begin("pid");
	tprint_object_begin();
	tprints_object_field_string("type", "tid");
	tprints_object_field_begin("raw");
	tprintf_string_value("%d", pid);
	tprint_object_field_end();
	if (comm && *comm) {
		tprints_object_field_begin("pid_info");
		tprint_object_begin();
		tprints_object_field_bytes("comm", comm, strlen(comm));
		tprint_object_end();
		tprint_object_field_end();
	}
	tprint_object_end();
	tprint_object_field_end();

	tprint_event_time("timestamp", "time", &structured_output->timestamp);
	tprint_event_time("relative_timestamp", "duration",
			  &structured_output->relative_timestamp);
	if (structured_output->ip[0]) {
		tprints_object_field_string("ip", structured_output->ip);
		structured_output->ip[0] = '\0';
	}
	if (structured_output->pid_secontext) {
		tprints_object_field_begin("secontext");
		tprint_object_begin();
		char *ctx = structured_output->pid_secontext;

		tprints_object_field_bytes("context", ctx,
					   structured_output->pid_secontext_len);
		tprint_object_end();
		tprint_object_field_end();
		free(ctx);
		structured_output->pid_secontext = NULL;
	}
}

void
tprint_timestamp(long long sec, long nsec, const char *format,
		 unsigned int width, unsigned int scale)
{
	if (structured_output) {
		structured_output->timestamp = (struct structured_time) {
			.set = true, .sec = sec, .nsec = nsec,
			.precision = width
		};
	} else {
		time_t local = sec;
		char str[MAX(sizeof("HH:MM:SS"), sizeof(local) * 3)];
		struct tm *tm = localtime(&local);

		if (tm)
			strftime(str, sizeof(str), format, tm);
		else
			xsprintf(str, "%lld", (long long) local);
		if (width)
			tprintf_string("%s.%0*ld ", str, width,
				       (long) (nsec / scale));
		else
			tprintf_string("%s ", str);
	}
}

void
tprint_relative_timestamp(long long sec, long nsec, unsigned int width,
			  unsigned int scale, bool with_absolute)
{
	if (structured_output) {
		structured_output->relative_timestamp =
			(struct structured_time) {
				.set = true, .sec = sec, .nsec = nsec,
				.precision = width
			};
	} else {
		tprintf_string("%s%6ld", with_absolute ? "(+" : "", (long) sec);
		if (width)
			tprintf_string(".%0*ld", width, (long) (nsec / scale));
		tprints_string(with_absolute ? ") " : " ");
	}
}

void
tprint_instruction_pointer(bool known, unsigned long long ip,
			   unsigned int wordsize)
{
	char str[sizeof("????????????????")];

	if (known)
		xsprintf(str, "%0*llx", wordsize == 4 ? 8 : 16, ip);
	else
		xsprintf(str, "%s", wordsize == 4 ? "????????"
						  : "????????????????");

	if (structured_output) {
		strcpy(structured_output->ip, str);
	} else {
		tprint_attribute_begin();
		tprints_string(str);
		tprint_attribute_end();
		tprint_space();
	}
}

/* Other events and data dumps. */

void
tprint_resuming_syscall(const char *name, unsigned long long nr,
			unsigned int pers)
{
	if (structured_output) {
		tprints_arg_name_unconditionally_at(0, "interrupted");
		if (name)
			tprint_syscall_nr(nr, name, NULL, pers);
		else
			tprint_unavailable();
	} else {
		tprints_string("<... resuming interrupted ");
		tprints_syscall_name(name);
		tprints_string(" ...>");
	}
}

void
tprint_superseded(int pid, const char *comm, int old_pid)
{
	if (structured_output) {
		tprintf_event_start("superseded");
		tprints_event_pid(pid, comm);
		tprints_object_field_begin("old_pid");
		tprint_object_begin();
		tprints_object_type("tid");
		tprintf_object_field_string("raw", "%d", old_pid);
		tprint_object_end();
		tprint_object_field_end();
		tprint_event_end();
	} else {
		tprintf_string("+++ superseded by execve in pid %d +++",
			       old_pid);
	}
}

void
tprint_personality(int pid, unsigned int personality, const char *name)
{
	if (!structured_output)
		tprintf_string("[ Process PID=%d runs in %s mode. ]\n",
			       pid, name);
}

void
tprint_summary_personality(FILE *outf, const char *name)
{
	if (!structured_output)
		fprintf(outf, "System call usage summary for %s mode:\n",
			name);
}

static void
tprint_summary_row(unsigned int personality, const struct summary_row *row,
		   const char *const *columns)
{
	tprintf_event_start(row->syscall ? "summary" : "summary_total");
	tprints_object_field_begin("personality");
	tprintf_string("%u", personality);
	tprint_object_field_end();
	tprints_object_field_begin("columns");
	tprint_list_begin();
	for (size_t i = 0; columns[i]; ++i) {
		tprint_list_element_begin();
		tprints_string_value(columns[i]);
		tprint_list_element_end();
	}
	tprint_list_end();
	tprint_object_field_end();
	if (row->syscall)
		tprints_object_field_string("syscall", row->syscall);
	tprintf_object_field_string("calls", "%" PRIu64, row->calls);
	tprintf_object_field_string("errors", "%" PRIu64, row->errors);
	tprintf_object_field_string("time_percent", "%.2f",
				    row->time_percent);
	tprintf_object_field_string("total_time", "%.6f", row->total_time);
	tprintf_object_field_string("avg_time", "%.9f", row->avg_time);
	tprintf_object_field_string("min_time", "%.6f", row->min_time);
	tprintf_object_field_string("max_time", "%.6f", row->max_time);
	if (row->wall) {
		tprintf_object_field_string("wall_total", "%.6f",
					    row->wall_total);
		tprintf_object_field_string("wall_min", "%.6f", row->wall_min);
		tprintf_object_field_string("wall_max", "%.6f", row->wall_max);
		tprintf_object_field_string("wall_avg", "%.9f", row->wall_avg);
	}
	tprint_event_end();
	tprint_newline();
	line_ended();
}

void
tprint_summary(unsigned int personality, const struct summary_row *rows,
	       size_t nrows, const struct summary_row *total,
	       const char *const *columns,
	       void (*print_table)(void *), void *data)
{
	if (structured_output) {
		for (size_t i = 0; i < nrows; ++i)
			tprint_summary_row(personality, &rows[i], columns);
		tprint_summary_row(personality, total, columns);
	} else {
		print_table(data);
	}
}

/*
 * The state of the stack field of the event being printed: not printed,
 * printing has been requested and nothing has been printed yet, or the
 * list of frames or the list of errors is open.
 */
static enum {
	STACK_NONE,
	STACK_PENDING,
	STACK_FRAMES,
	STACK_ERRORS,
} stack_state;

/* Print a string field with the string escaped as a JSON string.  */
static void
tprints_object_field_escaped(const char *field, const char *str)
{
	tprints_object_field_begin(field);
	tprints_string("\"");
	for (const unsigned char *p = (const unsigned char *) str; *p; ++p) {
		if (*p == '"' || *p == '\\')
			tprintf_string("\\%c", *p);
		else if (*p < ' ')
			tprintf_string("\\u%04x", *p);
		else
			tprintf_string("%c", *p);
	}
	tprints_string("\"");
	tprint_object_field_end();
}

static void
tprint_stack_list_begin(const char *name)
{
	if (stack_state == STACK_PENDING) {
		tprints_object_field_begin("stack");
		tprint_object_begin();
		tprints_object_field_begin("frames");
		tprint_list_begin();
		stack_state = STACK_FRAMES;
	}
	if (stack_state == STACK_FRAMES && !strcmp(name, "errors")) {
		tprint_list_end();
		tprint_object_field_end();
		tprints_object_field_begin("errors");
		tprint_list_begin();
		stack_state = STACK_ERRORS;
	}
}

void
tprint_stack_begin(void)
{
	if (structured_output)
		stack_state = STACK_PENDING;
}

void
tprint_stack_frame(const char *binary, const char *symbol,
		   unsigned long offset, unsigned long address,
		   const char *source_file, int source_line)
{
	if (structured_output) {
		if (stack_state != STACK_NONE) {
			tprint_stack_list_begin("frames");
			tprint_list_element_begin();
			tprint_object_begin();
			tprints_object_field_escaped("binary",
						     binary ? binary : "");
			if (symbol) {
				tprints_object_field_escaped("symbol", symbol);
				tprintf_object_field_string("offset", "%#lx",
							    offset);
			}
			tprintf_object_field_string("address", "%#lx",
						    address);
			if (symbol && source_file) {
				tprints_object_field_escaped("source_file",
							     source_file);
				tprints_object_field_begin("source_line");
				tprintf_string("%d", source_line);
				tprint_object_field_end();
			}
			tprint_object_end();
			tprint_list_element_end();
		}
	} else {
		if (symbol && source_file)
			tprintf_string(" > %s(%s+0x%lx) [0x%lx] %s:%d\n",
				       binary, symbol, offset, address,
				       source_file, source_line);
		else if (symbol)
			tprintf_string(" > %s(%s+0x%lx) [0x%lx]\n",
				       binary, symbol, offset, address);
		else
			tprintf_string(" > %s() [0x%lx]\n", binary, address);
		line_ended();
	}
}

void
tprint_stack_error(const char *error, unsigned long address)
{
	if (structured_output) {
		if (stack_state != STACK_NONE) {
			tprint_stack_list_begin("errors");
			tprint_list_element_begin();
			tprint_object_begin();
			tprints_object_field_escaped("message", error);
			if (address)
				tprintf_object_field_string("address", "%#lx",
							    address);
			tprint_object_end();
			tprint_list_element_end();
		}
	} else {
		if (address)
			tprintf_string(" > %s [0x%lx]\n", error, address);
		else
			tprintf_string(" > %s\n", error);
		line_ended();
	}
}

void
tprint_stack_end(void)
{
	if (structured_output) {
		if (stack_state == STACK_FRAMES
		    || stack_state == STACK_ERRORS) {
			tprint_list_end();
			tprint_object_field_end();
			tprint_object_end();
			tprint_object_field_end();
		}
		stack_state = STACK_NONE;
	}
}

static struct {
	bool iov;
	bool mmsg;
	bool mmsg_buffers;
	bool fetch_failed;
	unsigned long long size;
	unsigned long long addr;
	unsigned long long iovlen;
} io_dump;

void
tprint_io_dump_begin(void)
{
	if (structured_output) {
		if (io_dump.iov)
			tprint_list_element_begin();
		else
			tprints_object_field_begin("io_dump");
		tprint_object_begin();
		tprints_object_type("bytes");
		tprints_object_field_begin("value");
		tprint_list_begin();
	}
}

static void
print_hex_dump_line(const unsigned char *data, unsigned int size,
		    unsigned long long offset, unsigned long long total_size)
{
	/* xx xx xx xx xx xx xx xx  xx xx xx xx xx xx xx xx  1234567890123456 */
	enum {
		HEX_BIT = 4,

		DUMPSTR_GROUP_BYTES = 8,
		DUMPSTR_WIDTH_BYTES = IO_DUMP_LINE_BYTES,
		DUMPSTR_GROUPS = DUMPSTR_WIDTH_BYTES / DUMPSTR_GROUP_BYTES,

		/** Width of formatted dump in characters.  */
		DUMPSTR_WIDTH_CHARS = DUMPSTR_WIDTH_BYTES +
			sizeof("xx") * DUMPSTR_WIDTH_BYTES + DUMPSTR_GROUPS,

		DUMPSTR_GROUP_MASK = DUMPSTR_GROUP_BYTES - 1,

		/** Minimal width of the offset field in the output.  */
		DUMPSTR_OFFS_MIN_CHARS = 5,
	};

	static_assert(!(DUMPSTR_GROUP_BYTES & DUMPSTR_GROUP_MASK),
		      "DUMPSTR_GROUP_BYTES is not power of 2");
	static_assert(!(DUMPSTR_WIDTH_BYTES & DUMPSTR_GROUP_MASK),
		      "DUMPSTR_WIDTH_BYTES is not divisible "
		      "by DUMPSTR_GROUP_BYTES");

	/**
	 * Characters needed in order to print the offset field. We calculate
	 * it this way in order to avoid ilog2_64 call most of the time.
	 */
	const int offs_chars =
		total_size > (1 << (DUMPSTR_OFFS_MIN_CHARS * HEX_BIT))
		? 1 + ilog2_64(total_size - 1) / HEX_BIT
		: DUMPSTR_OFFS_MIN_CHARS;
	/*
	 * It is important to overwrite all the byte values, as we
	 * re-use the buffer in order to avoid its re-initialisation.
	 */
	static char outbuf[] = {
		[0 ... DUMPSTR_WIDTH_CHARS - 1] = ' ',
		'\0'
	};
	char *dst = outbuf;
	unsigned int i;

	/* hex dump */
	for (i = 0; i < DUMPSTR_WIDTH_BYTES; ++i) {
		if (i < size) {
			dst = sprint_byte_hex(dst, data[i]);
		} else {
			*dst++ = ' ';
			*dst++ = ' ';
		}
		dst++; /* space is there */
		if (((i + 1) & DUMPSTR_GROUP_MASK) == 0)
			dst++; /* space is there */
	}

	/* ASCII dump */
	for (i = 0; i < DUMPSTR_WIDTH_BYTES; ++i) {
		if (i < size) {
			if (is_print(data[i]))
				*dst++ = data[i];
			else
				*dst++ = '.';
		} else {
			*dst++ = ' ';
		}
	}

	tprintf_string(" | %0*llx  %s |\n", offs_chars, offset, outbuf);
}

/*
 * Print a line of a hex dump of `total_size' bytes: up to
 * IO_DUMP_LINE_BYTES bytes of `data' that start at `offset' of the dump.
 */
void
tprint_io_dump_line(const unsigned char *data, unsigned int size,
		    unsigned long long offset, unsigned long long total_size)
{
	if (structured_output) {
		for (unsigned int i = 0; i < size; ++i) {
			tprint_list_element_begin();
			tprintf_string("%u", data[i]);
			tprint_list_element_end();
		}
	} else {
		print_hex_dump_line(data, size, offset, total_size);
	}
}

void
tprint_io_dump_fetch_failed(unsigned long long size,
			    unsigned long long fetch_size, int pid,
			    unsigned long long addr, unsigned long long fetched)
{
	if (structured_output) {
		io_dump.fetch_failed = true;
		io_dump.size = size;
		io_dump.addr = addr;
	} else if (fetched) {
		/*
		 * Don't silently abort if something has been printed already.
		 */
		tprintf_string(" | <Cannot fetch %llu byte%s from pid %d"
			       " @%#llx>\n",
			       fetch_size, fetch_size == 1 ? "" : "s",
			       pid, addr);
	}
}

void
tprint_io_dump_end(void)
{
	if (structured_output) {
		tprint_list_end();
		tprint_object_field_end();
		if (io_dump.fetch_failed) {
			tprintf_object_field_string("size", "%llu",
						    io_dump.size);
			tprintf_object_field_string("fetch_failed_addr",
						    "%#llx", io_dump.addr);
			io_dump.fetch_failed = false;
		}
		tprint_object_end();
		if (io_dump.iov)
			tprint_list_element_end();
		else
			tprint_object_field_end();
	}
}

void
tprint_io_dump_iov_begin(void)
{
	if (structured_output) {
		if (io_dump.mmsg) {
			io_dump.mmsg_buffers = true;
		} else {
			tprints_object_field_begin("io_dump");
			tprint_object_begin();
		}
		tprint_array_begin();
		io_dump.iov = true;
	}
}

void
tprint_io_dump_iov_buffer(unsigned long long size, unsigned int index)
{
	if (!structured_output) {
		/*
		 * Include the buffer number to make it easy to match up
		 * the trace with the source.
		 */
		tprintf_string(" * %llu bytes in buffer %u\n", size, index);
	}
}

void
tprint_io_dump_iov_end(void)
{
	if (structured_output) {
		io_dump.iov = false;
		tprint_array_end();
		if (!io_dump.mmsg) {
			tprint_object_end();
			tprint_object_field_end();
		}
	}
}

void
tprint_io_dump_mmsg_begin(void)
{
	if (structured_output) {
		tprints_object_field_begin("io_dump");
		tprint_object_begin();
		tprint_array_begin();
		io_dump.mmsg = true;
	}
}

void
tprint_io_dump_mmsg_vector_begin(unsigned long long iovlen, unsigned int index)
{
	if (structured_output) {
		tprint_list_element_begin();
		tprint_object_begin();
		io_dump.iovlen = iovlen;
		io_dump.mmsg_buffers = false;
	} else {
		tprintf_string(" = %llu buffers in vector %u\n",
			       iovlen, index);
	}
}

void
tprint_io_dump_mmsg_vector_end(void)
{
	if (structured_output) {
		if (!io_dump.mmsg_buffers) {
			tprint_array_begin();
			tprint_array_end();
		}
		tprintf_object_field_string("iovlen", "%llu", io_dump.iovlen);
		tprint_object_end();
		tprint_list_element_end();
	}
}

void
tprint_io_dump_mmsg_end(void)
{
	if (structured_output) {
		io_dump.mmsg = false;
		tprint_array_end();
		tprint_object_end();
		tprint_object_field_end();
	}
}

void
trad_prints(const char *s)
{
	if (!structured_output)
		tprints_string(s);
}

void
tprint_vcpu_run_begin(int cpuid)
{
	if (structured_output) {
		tprints_object_field_begin("vcpu_run");
		tprint_object_begin();
		tprints_object_type("kvm_vcpu_run");
		if (cpuid >= 0)
			tprintf_object_field_string("vcpu", "%d", cpuid);
	}
}

void
tprint_vcpu_run_state_begin(int cpuid, bool after)
{
	if (structured_output) {
		tprints_object_field_begin(after ? "after" : "before");
		tprint_object_begin();
	} else if (cpuid >= 0) {
		tprintf_string(" VCPU:%d%c ", cpuid, after ? '>' : '<');
	} else {
		tprintf_string(" VCPU%c ", after ? '>' : '<');
	}
}

void
tprint_vcpu_run_state_end(void)
{
	if (structured_output) {
		tprint_object_end();
		tprint_object_field_end();
	} else {
		tprint_newline();
	}
}

void
tprint_vcpu_run_end(void)
{
	if (structured_output) {
		tprint_object_end();
		tprint_object_field_end();
	}
}
