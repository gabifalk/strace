#!/bin/sh
#
# Common body for the generated JSONL tests of netlink decoding: like jsonl.sh,
# but skipped when NETLINK_SOCK_DIAG cannot report the netlink protocol of a
# socket, as in netlink_sock_diag.test.
#
# Copyright (c) 2026 The strace developers.
# All rights reserved.
#
# SPDX-License-Identifier: GPL-2.0-or-later

. "${srcdir=.}/init.sh"

run_prog ../netlink_netlink_diag
. "${srcdir=.}/jsonl.sh"
