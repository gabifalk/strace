# Automake input for strace tests.
#
# Copyright (c) 2011-2016 Dmitry V. Levin <ldv@strace.io>
# Copyright (c) 2011-2026 The strace developers.
# All rights reserved.
#
# SPDX-License-Identifier: GPL-2.0-or-later

OS = linux
CC = @CC@
ARCH = @arch@
KARCH = @karch@
NATIVE_ARCH = @arch_native@
STRACE_SIZEOF_KERNEL_LONG_T = @SIZEOF_KERNEL_LONG_T@
SIZEOF_KERNEL_LONG_T = @SIZEOF_KERNEL_LONG_T@
STRACE_SIZEOF_LONG = @SIZEOF_LONG@
SIZEOF_LONG = @SIZEOF_LONG@
MPERS_NAME =
MPERS_CC_FLAGS =
ARCH_MFLAGS =
AM_CFLAGS = $(WARN_CFLAGS) $(TEST_WARN_CFLAGS)
bundled_CPPFLAGS =
if USE_BUNDLED_HEADERS
bundled_CPPFLAGS += -isystem $(top_srcdir)/bundled/$(OS)/arch/$(KARCH)/include/uapi \
		    -isystem $(top_srcdir)/bundled/$(OS)/include/uapi
endif
AM_CPPFLAGS = $(ARCH_MFLAGS) \
	      -I$(builddir) \
	      -I$(top_builddir)/src/$(OS)/$(ARCH) \
	      -I$(top_srcdir)/src/$(OS)/$(ARCH) \
	      -I$(top_builddir)/src/$(OS)/generic \
	      -I$(top_srcdir)/src/$(OS)/generic \
	      -I$(top_builddir)/src \
	      -I$(top_srcdir)/src \
	      $(bundled_CPPFLAGS) \
	      -DSTRACE_SIZEOF_KERNEL_LONG_T=$(STRACE_SIZEOF_KERNEL_LONG_T) \
	      -DTESTS_SIZEOF_KERNEL_LONG_T=$(SIZEOF_KERNEL_LONG_T) \
	      -DSTRACE_SIZEOF_LONG=$(STRACE_SIZEOF_LONG) \
	      -DTESTS_SIZEOF_LONG=$(SIZEOF_LONG) \
	      #
AM_LDFLAGS = $(ARCH_MFLAGS)

if HAVE_SELINUX_RUNTIME
libselinux_LDADD = $(libselinux_LIBS)
else
libselinux_LDADD =
endif

libtests_a_SOURCES = \
	clock_ids_for_tests.c \
	clock_ids_for_tests.h \
	clock_t_str.c \
	create_nl_socket.c \
	create_tmpfile.c \
	dirfd.c \
	errno2name.c \
	error_msg.c \
	fill_memory.c \
	futex2_flags.h \
	get_page_size.c \
	get_sigset_size.c \
	hexdump_strdup.c \
	hexquote_strndup.c \
	ifindex.c \
	inode_of_sockfd.c \
	k_sockopt.c \
	k_sockopt.h \
	libmmsg.c \
	libsocketcall.c \
	lock_file.c \
	overflowuid.c \
	pidns.c \
	pidns.h \
	pipe_maxfd.c \
	prctl_marker.c \
	print_fields.c \
	print_quoted_string.c \
	print_time.c \
	printflags.c \
	printxval-Xabbrev.c \
	printxval-Xraw.c \
	printxval-Xverbose.c \
	secontext.c \
	secontext.h \
	signal2name.c \
	skip_unavailable.c \
	sprintrc.c \
	status.c \
	subdir.c \
	tail_alloc.c \
	test_netlink.h \
	test_nlattr.h \
	test_printpath.c \
	test_printstrn.c \
	test_ucopy.c \
	test_ucopy.h \
	tests.h \
	tprintf.c \
	xmalloc_for_tests.c \
	# end of libtests_a_SOURCES
libtests_a_CPPFLAGS = $(AM_CPPFLAGS) -D_FILE_OFFSET_BITS=64
check_LIBRARIES = libtests.a
LDADD = libtests.a ${m_LIBS}

include pure_executables.am

include secontext.am

check_PROGRAMS = $(PURE_EXECUTABLES) \
	$(secontext_EXECUTABLES) \
	_newselect-P \
	answer \
	arch_prctl-success \
	arch_prctl-success-Xabbrev \
	arch_prctl-success-Xraw \
	arch_prctl-success-Xverbose \
	attach-f-p \
	attach-f-p-cmd \
	attach-p-cmd-cmd \
	attach-p-cmd-p \
	block_reset_raise_run \
	block_reset_run \
	bpf-obj_get_info_by_fd \
	bpf-obj_get_info_by_fd-link \
	bpf-obj_get_info_by_fd-prog \
	bpf-obj_get_info_by_fd-prog-v \
	bpf-obj_get_info_by_fd-v \
	bpf-success \
	bpf-success-long-y \
	bpf-success-v \
	caps-abbrev \
	check_sigblock \
	check_sigign \
	clone3-success \
	clone3-success-Xabbrev \
	clone3-success-Xraw \
	clone3-success-Xverbose \
	clone3_untraced \
	clone_parent \
	clone_parent--quiet-exit \
	clone_parent-q \
	clone_parent-qq \
	clone_ptrace \
	clone_ptrace--quiet-attach \
	clone_ptrace--quiet-exit \
	clone_ptrace-q \
	clone_ptrace-qq \
	clone_untraced \
	close_range \
	count-f \
	count_unknown \
	count_unknown_many \
	count_unknown_mixed \
	delay \
	detach-vfork \
	dyxlat_test \
	env-i \
	execve-v \
	execveat-v \
	fcntl--pidns-translation \
	fcntl64--pidns-translation \
	filter-unavailable \
	filter_seccomp-flag \
	filter_seccomp-perf \
	fork--pidns-translation \
	fork-f \
	fsync-y \
	get_process_reaper \
	getpgrp--pidns-translation	\
	getpid--pidns-translation	\
	getsid--pidns-translation \
	gettid \
	gettid--pidns-translation \
	inject-nf \
	int_0x80 \
	io_uring_register-success \
	io_uring_register-success-Xabbrev \
	io_uring_register-success-Xraw \
	io_uring_register-success-Xverbose \
	ioctl_block--pidns-translation \
	ioctl_dm-v \
	ioctl_epoll-success \
	ioctl_epoll-success-Xabbrev \
	ioctl_epoll-success-Xraw \
	ioctl_epoll-success-Xverbose \
	ioctl_evdev-success \
	ioctl_evdev-success-Xabbrev \
	ioctl_evdev-success-Xraw \
	ioctl_evdev-success-Xverbose \
	ioctl_evdev-success-v \
	ioctl_evdev-success-v-Xabbrev \
	ioctl_evdev-success-v-Xraw \
	ioctl_evdev-success-v-Xverbose \
	ioctl_fiemap-success \
	ioctl_fiemap-success-Xabbrev \
	ioctl_fiemap-success-Xraw \
	ioctl_fiemap-success-Xverbose \
	ioctl_fiemap-success-v \
	ioctl_fiemap-success-v-Xabbrev \
	ioctl_fiemap-success-v-Xraw \
	ioctl_fiemap-success-v-Xverbose \
	ioctl_fs_0x15-success \
	ioctl_fs_0x15-success-Xabbrev \
	ioctl_fs_0x15-success-Xraw \
	ioctl_fs_0x15-success-Xverbose \
	ioctl_fs_x-success \
	ioctl_fs_x-success-Xabbrev \
	ioctl_fs_x-success-Xraw \
	ioctl_fs_x-success-Xverbose \
	ioctl_gpio-success \
	ioctl_gpio-success-Xabbrev \
	ioctl_gpio-success-Xraw \
	ioctl_gpio-success-Xverbose \
	ioctl_gpio-success-v \
	ioctl_gpio-success-v-Xabbrev \
	ioctl_gpio-success-v-Xraw \
	ioctl_gpio-success-v-Xverbose \
	ioctl_hdio-success \
	ioctl_hdio-success-Xabbrev \
	ioctl_hdio-success-Xraw \
	ioctl_hdio-success-Xverbose \
	ioctl_hdio-success-v \
	ioctl_hdio-success-v-Xabbrev \
	ioctl_hdio-success-v-Xraw \
	ioctl_hdio-success-v-Xverbose \
	ioctl_kd-success \
	ioctl_kd-success-Xabbrev \
	ioctl_kd-success-Xraw \
	ioctl_kd-success-Xverbose \
	ioctl_kd-success-s1024 \
	ioctl_kd-success-s1024-Xabbrev \
	ioctl_kd-success-s1024-Xraw \
	ioctl_kd-success-s1024-Xverbose \
	ioctl_lirc-success \
	ioctl_loop-nv \
	ioctl_loop-v \
	ioctl_mtd-success \
	ioctl_nsfs \
	ioctl_nsfs-ns_get_pid \
	ioctl_nsfs-ns_get_pid--pidns-translation \
	ioctl_perf-success \
	ioctl_pidfd_get_info-success \
	ioctl_pidfd_get_info-success-Xabbrev \
	ioctl_pidfd_get_info-success-Xraw \
	ioctl_pidfd_get_info-success-Xverbose \
	ioctl_ptp-success \
	ioctl_ptp-success-Xabbrev \
	ioctl_ptp-success-Xraw \
	ioctl_ptp-success-Xverbose \
	ioctl_rtc-success \
	ioctl_rtc-v \
	ioctl_seccomp \
	ioctl_seccomp--pidns-translation \
	ioctl_seccomp-success \
	ioctl_seccomp-y \
	ioctl_seccomp-y-success \
	ioctl_seccomp-y-success--pidns-translation \
	ioctl_seccomp-y-success--pidns-translation-Xabbrev \
	ioctl_seccomp-y-success--pidns-translation-Xraw \
	ioctl_seccomp-y-success--pidns-translation-Xverbose \
	ioctl_seccomp-y-success-Xabbrev \
	ioctl_seccomp-y-success-Xraw \
	ioctl_seccomp-y-success-Xverbose \
	ioctl_tun-success \
	ioctl_tun-v-success \
	ioctl_tun-y-success \
	ioctl_ubi-success \
	ioctl_v4l2-success \
	ioctl_v4l2-success-Xabbrev \
	ioctl_v4l2-success-Xraw \
	ioctl_v4l2-success-Xverbose \
	ioctl_v4l2-success-v \
	ioctl_v4l2-success-v-Xabbrev \
	ioctl_v4l2-success-v-Xraw \
	ioctl_v4l2-success-v-Xverbose \
	ioctl_watchdog-success \
	ioctl_watchdog-success-v \
	ioprio--pidns-translation \
	ip_local_port_range-success \
	ip_local_port_range-success-Xabbrev \
	ip_local_port_range-success-Xraw \
	ip_local_port_range-success-Xverbose \
	is_linux_mips_n64 \
	jsonl-accept-f \
	jsonl-access \
	jsonl-access-secontext \
	jsonl-adjtimex \
	jsonl-aio \
	jsonl-bpf \
	jsonl-capset \
	jsonl-chdir \
	jsonl-clock_gettime \
	jsonl-clone \
	jsonl-clone3 \
	jsonl-clone_untraced \
	jsonl-close_range \
	jsonl-connect-sockaddr \
	jsonl-copy_file_range \
	jsonl-delayed \
	jsonl-dev-tun-yy \
	jsonl-dup-y \
	jsonl-dup-yy \
	jsonl-execve \
	jsonl-execve-detach \
	jsonl-execveat-thread \
	jsonl-exit_args_lost \
	jsonl-fanotify_init \
	jsonl-fcntl-getfd \
	jsonl-fcntl-getfl \
	jsonl-fcntl-getlease \
	jsonl-fcntl-seals \
	jsonl-fcntl-sig \
	jsonl-file_setattr \
	jsonl-fork-f \
	jsonl-fsconfig \
	jsonl-futex_waitv \
	jsonl-get_mempolicy \
	jsonl-get_thread_area \
	jsonl-getcpu \
	jsonl-getdents64 \
	jsonl-getdents64-v \
	jsonl-getegid \
	jsonl-geteuid \
	jsonl-getgid \
	jsonl-getrandom \
	jsonl-getresuid \
	jsonl-getsockname \
	jsonl-getxattrat \
	jsonl-group_req \
	jsonl-injected \
	jsonl-io_uring_register \
	jsonl-ioctl \
	jsonl-ioctl_evdev \
	jsonl-ioctl_evdev_bitset \
	jsonl-ioctl_kd \
	jsonl-ioctl_kd_io \
	jsonl-ioctl_kd_kbent \
	jsonl-ioctl_kd_sound \
	jsonl-ioctl_kd_tone \
	jsonl-ioctl_kd_uniscrnmap \
	jsonl-ioctl_gpio \
	jsonl-ioctl_kvm_run \
	jsonl-ioctl_lirc \
	jsonl-ioctl_pidfd \
	jsonl-ioctl_random \
	jsonl-ioctl_block \
	jsonl-ioctl_btrfs \
	jsonl-ioctl_dm \
	jsonl-ioctl_perf \
	jsonl-ioctl_ptp \
	jsonl-ioctl_scsi \
	jsonl-ioctl_seccomp \
	jsonl-ioctl_sock_gifconf \
	jsonl-ioctl_termios \
	jsonl-ioctl_tun_filter \
	jsonl-ioctl_unknown \
	jsonl-ioprio_get \
	jsonl-ip \
	jsonl-ip_mreq \
	jsonl-keyctl \
	jsonl-kill \
	jsonl-killed \
	jsonl-landlock_create_ruleset \
	jsonl-listmount \
	jsonl-lsm_get_self_attr \
	jsonl-lsm_set_self_attr \
	jsonl-membarrier \
	jsonl-memfd_create \
	jsonl-memfd_secret \
	jsonl-mincore \
	jsonl-mknodat \
	jsonl-mlockall \
	jsonl-mmap \
	jsonl-mount \
	jsonl-move_pages \
	jsonl-mseal \
	jsonl-name_to_handle_at \
	jsonl-net-packet_mreq \
	jsonl-netlink_crypto \
	jsonl-netlink_generic \
	jsonl-netlink_kobject_uevent \
	jsonl-netlink_netfilter \
	jsonl-netlink_nlctrl \
	jsonl-netlink_protocol \
	jsonl-netlink_route \
	jsonl-netlink_selinux \
	jsonl-nfnetlink_acct \
	jsonl-nfnetlink_cthelper \
	jsonl-nfnetlink_ctnetlink \
	jsonl-nfnetlink_ctnetlink_exp \
	jsonl-nfnetlink_cttimeout \
	jsonl-nfnetlink_ipset \
	jsonl-nfnetlink_nft_compat \
	jsonl-nfnetlink_nftables \
	jsonl-nfnetlink_osf \
	jsonl-nfnetlink_queue \
	jsonl-nfnetlink_ulog \
	jsonl-nlattr \
	jsonl-nlattr_br_port_msg \
	jsonl-nlattr_cachereport \
	jsonl-nlattr_crypto_user_alg \
	jsonl-nlattr_dcbmsg \
	jsonl-nlattr_fib_rule_hdr \
	jsonl-nlattr_ifaddrlblmsg \
	jsonl-nlattr_ifaddrmsg \
	jsonl-nlattr_ifinfomsg \
	jsonl-nlattr_ifla_af_spec \
	jsonl-nlattr_ifla_brport \
	jsonl-nlattr_ifla_linkinfo \
	jsonl-nlattr_ifla_port \
	jsonl-nlattr_ifla_protinfo \
	jsonl-nlattr_ifla_proto_down_reason \
	jsonl-nlattr_ifla_vfinfo \
	jsonl-nlattr_ifla_xdp \
	jsonl-nlattr_ifstats \
	jsonl-nlattr_inet_diag_req_compat \
	jsonl-nlattr_inet_diag_req_v2 \
	jsonl-nlattr_mdba_router_port \
	jsonl-nlattr_ndmsg \
	jsonl-nlattr_ndtmsg \
	jsonl-nlattr_netconfmsg \
	jsonl-nlattr_netlink_diag_msg \
	jsonl-nlattr_nhmsg \
	jsonl-nlattr_nlmsgerr \
	jsonl-nlattr_rtgenmsg \
	jsonl-nlattr_rtmsg \
	jsonl-nlattr_tc_stats \
	jsonl-nlattr_tca_stab \
	jsonl-nlattr_tcamsg \
	jsonl-nlattr_tcmsg \
	jsonl-nlattr_unix_diag_msg \
	jsonl-pause \
	jsonl-perf_event_open \
	jsonl-perf_event_open-v \
	jsonl-personality \
	jsonl-personality_switch \
	jsonl-pidfd_getfd-yy \
	jsonl-pidfd_send_signal \
	jsonl-poke \
	jsonl-ppoll \
	jsonl-prctl \
	jsonl-restart_syscall \
	jsonl-sched_getaffinity \
	jsonl-recvfrom \
	jsonl-recvmsg \
	jsonl-seccomp-filter \
	jsonl-sendfile \
	jsonl-signalfd4 \
	jsonl-sendmmsg \
	jsonl-semctl \
	jsonl-shmget \
	jsonl-sock_filter \
	jsonl-prctl-dumpable \
	jsonl-prctl-mce-kill \
	jsonl-prctl-no-args \
	jsonl-prctl-pdeathsig \
	jsonl-prctl-sched-core \
	jsonl-prctl-tsc \
	jsonl-printsignal \
	jsonl-prlimit64 \
	jsonl-process_vm_readv \
	jsonl-process_vm_writev \
	jsonl-ptrace \
	jsonl-pwritev \
	jsonl-quotactl \
	jsonl-recvmmsg \
	jsonl-rt_sigprocmask \
	jsonl-rt_sigtimedwait \
	jsonl-rt_tgsigqueueinfo \
	jsonl-sched_get_priority_mxx \
	jsonl-sched_getscheduler \
	jsonl-seccomp_get_notif_sizes \
	jsonl-select \
	jsonl-set_thread_area \
	jsonl-setgroups \
	jsonl-setxattr \
	jsonl-sigchld \
	jsonl-signal \
	jsonl-sockopt-icmp_filter \
	jsonl-sockopt-port_range \
	jsonl-stack \
	jsonl-status-none \
	jsonl-statx \
	jsonl-stopped \
	jsonl-summary \
	jsonl-summary-wall \
	jsonl-superseded \
	jsonl-swapon \
	jsonl-sysinfo \
	jsonl-time \
	jsonl-times \
	jsonl-timespec \
	jsonl-timestamps \
	jsonl-unshare \
	jsonl-ustat \
	jsonl-utime \
	jsonl-v4l2 \
	jsonl-v4l2-create_bufs \
	jsonl-v4l2-querycap \
	jsonl-vfork-f \
	jsonl-wait4 \
	jsonl-write \
	jsonl-writev \
	jsonl-xattr \
	kcmp-y--pidns-translation \
	kill--pidns-translation \
	kill_child \
	ksysent \
	landlock_create_ruleset-success \
	landlock_create_ruleset-success-y \
	link-P \
	list_sigaction_signum \
	localtime \
	looping_threads \
	memfd_secret-success \
	memfd_secret-success-y \
	migrate_pages--pidns-translation \
	mmsg-silent \
	mmsg_name-v \
	move_pages--pidns-translation \
	msg_control-v \
	net-accept-connect \
	net-sockaddr--pidns-translation \
	net-tpacket_stats-success \
	netlink_audit--pidns-translation \
	netlink_inet_diag \
	netlink_netlink_diag \
	netlink_unix_diag \
	nlattr_ifla_xdp-y \
	nsyscalls \
	nsyscalls-d \
	oldselect-P \
	oldselect-efault-P \
	orphaned_process_group \
	pc \
	perf_event_open_nonverbose \
	perf_event_open_unabbrev \
	pidfd_open--pidns-translation \
	pidfd_send_signal--pidns-translation \
	pidns-cache \
	poll-P \
	ppoll-P \
	ppoll-e-trace-fds-23 \
	ppoll-e-trace-fds-23-42 \
	ppoll-e-trace-fds-not-9-42-P \
	ppoll-v \
	prctl-fp-mode \
	prctl-mdwe \
	prctl-no-args-success \
	prctl-no-args-success-Xabbrev \
	prctl-no-args-success-Xraw \
	prctl-no-args-success-Xverbose \
	prctl-pac-enabled-keys-success \
	prctl-pac-enabled-keys-success-Xabbrev \
	prctl-pac-enabled-keys-success-Xraw \
	prctl-pac-enabled-keys-success-Xverbose \
	prctl-ppc-dexcr-success \
	prctl-ppc-dexcr-success-Xabbrev \
	prctl-ppc-dexcr-success-Xraw \
	prctl-ppc-dexcr-success-Xverbose \
	prctl-riscv-v-ctrl-success \
	prctl-riscv-v-ctrl-success-Xabbrev \
	prctl-riscv-v-ctrl-success-Xraw \
	prctl-riscv-v-ctrl-success-Xverbose \
	prctl-sched-core--pidns-translation \
	prctl-sched-core--pidns-translation-Xabbrev \
	prctl-sched-core--pidns-translation-Xraw \
	prctl-sched-core--pidns-translation-Xverbose \
	prctl-sched-core-success \
	prctl-sched-core-success--pidns-translation \
	prctl-sched-core-success--pidns-translation-Xabbrev \
	prctl-sched-core-success--pidns-translation-Xraw \
	prctl-sched-core-success--pidns-translation-Xverbose \
	prctl-sched-core-success-Xabbrev \
	prctl-sched-core-success-Xraw \
	prctl-sched-core-success-Xverbose \
	prctl-seccomp-filter-v \
	prctl-seccomp-strict \
	prctl-securebits-success \
	prctl-securebits-success-Xabbrev \
	prctl-securebits-success-Xraw \
	prctl-securebits-success-Xverbose \
	prctl-set-ptracer-success \
	prctl-set-ptracer-success--pidns-translation \
	prctl-set-ptracer-success-Xabbrev \
	prctl-set-ptracer-success-Xabbrev--pidns-translation \
	prctl-set-ptracer-success-Xraw \
	prctl-set-ptracer-success-Xraw--pidns-translation \
	prctl-set-ptracer-success-Xverbose \
	prctl-set-ptracer-success-Xverbose--pidns-translation \
	prctl-sme-success \
	prctl-sme-success-Xabbrev \
	prctl-sme-success-Xraw \
	prctl-sme-success-Xverbose \
	prctl-spec-inject \
	prctl-sve-success \
	prctl-sve-success-Xabbrev \
	prctl-sve-success-Xraw \
	prctl-sve-success-Xverbose \
	prctl-tagged-addr-success \
	prctl-tagged-addr-success-Xabbrev \
	prctl-tagged-addr-success-Xraw \
	prctl-tagged-addr-success-Xverbose \
	print_maxfd \
	print_personality_names \
	print_ppid_tracerpid \
	prlimit64--pidns-translation \
	prlimit64-success \
	prlimit64-success--pidns-translation \
	process_vm_readv--pidns-translation \
	process_vm_writev--pidns-translation \
	qual_fault \
	qual_inject-error-signal \
	qual_inject-retval \
	qual_inject-signal \
	qual_signal \
	quotactl-success \
	quotactl-success-v \
	quotactl-v \
	quotactl-xfs-success \
	quotactl-xfs-success-v \
	quotactl-xfs-v \
	redirect-fds \
	restart_syscall \
	rt_sigqueueinfo--pidns-translation \
	rt_tgsigqueueinfo--pidns-translation \
	run_expect_termsig \
	sched_getscheduler-success \
	sched_xetaffinity--pidns-translation \
	sched_xetattr--pidns-translation \
	sched_xetparam--pidns-translation \
	sched_xetscheduler--pidns-translation \
	sched_xetscheduler--pidns-translation-Xabbrev \
	sched_xetscheduler--pidns-translation-Xraw \
	sched_xetscheduler--pidns-translation-Xverbose \
	scm_rights \
	seccomp-filter-v \
	seccomp-strict \
	seccomp_get_notif_sizes-success \
	segv_accerr \
	segv_pkuerr \
	select-P \
	select-trace-fd-7 \
	select-trace-fd-7-9 \
	select-trace-fd-7-P \
	set_ptracer_any \
	set_sigblock \
	set_sigign \
	setpgrp-exec \
	signal_receive \
	signal_receive--pidns-translation \
	sleep \
	sleep-timing \
	so_peercred--pidns-translation \
	sockopt-orig_dst-success \
	sockopt-sol_socket-success \
	sockopt-sol_socket-success-Xabbrev \
	sockopt-sol_socket-success-Xraw \
	sockopt-sol_socket-success-Xverbose \
	sol_tipc-group_join \
	sol_tipc-group_join-Xabbrev \
	sol_tipc-group_join-Xraw \
	sol_tipc-group_join-Xverbose \
	sol_tipc-group_join-success \
	sol_tipc-group_join-success-Xabbrev \
	sol_tipc-group_join-success-Xraw \
	sol_tipc-group_join-success-Xverbose \
	sol_tipc-importance \
	sol_tipc-importance-Xabbrev \
	sol_tipc-importance-Xraw \
	sol_tipc-importance-Xverbose \
	sol_tipc-importance-success \
	sol_tipc-importance-success-Xabbrev \
	sol_tipc-importance-success-Xraw \
	sol_tipc-importance-success-Xverbose \
	stack-fcall \
	stack-fcall-attach \
	stack-fcall-mangled \
	status-detached-threads \
	status-none-threads \
	status-successful-threads \
	status-unfinished-threads \
	strace--decode-pids-comm \
	strace--syscall-limit \
	strace--syscall-limit-c \
	strace--syscall-limit-path \
	strace--syscall-limit-status \
	strace--syscall-limit-status-c \
	strace--syscall-limit-status-summary \
	strace--syscall-limit-summary \
	strace-Y-0123456789 \
	strace-k-z \
	strace-p-Y-p2 \
	strace-p1-Y-p \
	symlink-P \
	syslog-success \
	tgkill--pidns-translation \
	threads-execve \
	threads-execve--quiet-thread-execve \
	threads-execve-q \
	threads-execve-qq \
	threads-execve-qqq \
	times-inject \
	times-inject-Xraw \
	times-inject-Xverbose \
	tkill--pidns-translation \
	tracer_ppid_pgid_sid \
	trie_test \
	unblock_reset_raise \
	unix-pair-send-recv \
	unix-pair-sendto-recvfrom \
	vfork-f \
	wait4-v \
	waitid-Y \
	waitid-v \
	xet_robust_list--pidns-translation \
	xetpgid--pidns-translation \
	xetpriority--pidns-translation \
	zeroargc \
	# end of check_PROGRAMS

attach_f_p_LDADD = -lpthread $(LDADD)
jsonl_access_secontext_LDADD = $(LDADD) $(libselinux_LDADD)
jsonl_execveat_thread_LDADD = -lpthread $(LDADD)
jsonl_ioctl_kvm_run_LDADD = -lpthread $(LDADD)
jsonl_exit_args_lost_LDADD = -lpthread $(LDADD)
jsonl_superseded_LDADD = -lpthread $(LDADD)
bpf_obj_get_info_by_fd_LDADD = $(clock_LIBS) $(LDADD)
bpf_obj_get_info_by_fd_v_LDADD = $(clock_LIBS) $(LDADD)
bpf_obj_get_info_by_fd_prog_LDADD = $(clock_LIBS) $(LDADD)
bpf_obj_get_info_by_fd_prog_v_LDADD = $(clock_LIBS) $(LDADD)
count_f_LDADD = -lpthread $(LDADD)
delay_LDADD = $(clock_LIBS) $(LDADD)
filter_unavailable_LDADD = -lpthread $(LDADD)
fstat64_CPPFLAGS = $(AM_CPPFLAGS) -D_FILE_OFFSET_BITS=64
fstatat64_CPPFLAGS = $(AM_CPPFLAGS) -D_FILE_OFFSET_BITS=64
ftruncate_CPPFLAGS = $(AM_CPPFLAGS) -D_FILE_OFFSET_BITS=64
ftruncate64_CPPFLAGS = $(AM_CPPFLAGS) -D_FILE_OFFSET_BITS=64
jsonl_pwritev_CPPFLAGS = $(AM_CPPFLAGS) -D_FILE_OFFSET_BITS=64
localtime_LDADD = $(clock_LIBS) $(LDADD)
looping_threads_LDADD = -lpthread $(LDADD)
lseek_CPPFLAGS = $(AM_CPPFLAGS) -D_FILE_OFFSET_BITS=64
lstat64_CPPFLAGS = $(AM_CPPFLAGS) -D_FILE_OFFSET_BITS=64
maybe_switch_current_tcp_LDADD = -lpthread $(LDADD)
maybe_switch_current_tcp__quiet_thread_execve_LDADD = -lpthread $(LDADD)
mmap64_CPPFLAGS = $(AM_CPPFLAGS) -D_FILE_OFFSET_BITS=64
mmap64_Xabbrev_CPPFLAGS = $(AM_CPPFLAGS) -D_FILE_OFFSET_BITS=64
mmap64_Xraw_CPPFLAGS = $(AM_CPPFLAGS) -D_FILE_OFFSET_BITS=64
mmap64_Xverbose_CPPFLAGS = $(AM_CPPFLAGS) -D_FILE_OFFSET_BITS=64
mq_LDADD = $(mq_LIBS) $(LDADD)
newfstatat_CPPFLAGS = $(AM_CPPFLAGS) -D_FILE_OFFSET_BITS=64
nlattr_mdba_router_port_LDADD = ${m_LIBS} $(LDADD)
pc_LDADD = $(dl_LIBS) $(LDADD)
pread64_pwrite64_CPPFLAGS = $(AM_CPPFLAGS) -D_FILE_OFFSET_BITS=64
preadv_CPPFLAGS = $(AM_CPPFLAGS) -D_FILE_OFFSET_BITS=64
preadv_pwritev_CPPFLAGS = $(AM_CPPFLAGS) -D_FILE_OFFSET_BITS=64
print_personality_names_CPPFLAGS = -I$(top_srcdir)/src/$(OS)/$(NATIVE_ARCH) \
				   $(AM_CPPFLAGS)
pwritev_CPPFLAGS = $(AM_CPPFLAGS) -D_FILE_OFFSET_BITS=64
stat64_CPPFLAGS = $(AM_CPPFLAGS) -D_FILE_OFFSET_BITS=64
statfs_CPPFLAGS = $(AM_CPPFLAGS) -D_FILE_OFFSET_BITS=64
status_detached_threads_LDADD = -lpthread $(LDADD)
status_none_threads_LDADD = -lpthread $(LDADD)
status_successful_threads_LDADD = -lpthread $(LDADD)
status_unfinished_threads_LDADD = -lpthread $(LDADD)
threads_execve_LDADD = -lpthread $(clock_LIBS) $(LDADD)
threads_execve__quiet_thread_execve_LDADD = -lpthread $(clock_LIBS) $(LDADD)
threads_execve_q_LDADD = -lpthread $(clock_LIBS) $(LDADD)
threads_execve_qq_LDADD = -lpthread $(clock_LIBS) $(LDADD)
threads_execve_qqq_LDADD = -lpthread $(clock_LIBS) $(LDADD)
times_LDADD = $(clock_LIBS) $(LDADD)
times_Xabbrev_LDADD = $(clock_LIBS) $(LDADD)
times_Xraw_LDADD = $(clock_LIBS) $(LDADD)
times_Xverbose_LDADD = $(clock_LIBS) $(LDADD)
truncate_CPPFLAGS = $(AM_CPPFLAGS) -D_FILE_OFFSET_BITS=64
truncate64_CPPFLAGS = $(AM_CPPFLAGS) -D_FILE_OFFSET_BITS=64
uio_CPPFLAGS = $(AM_CPPFLAGS) -D_FILE_OFFSET_BITS=64

jsonl_stack_SOURCES = jsonl-stack.c \
	stack-fcall-0.c stack-fcall-1.c stack-fcall-2.c stack-fcall-3.c

stack_fcall_SOURCES = stack-fcall.c \
	stack-fcall-0.c stack-fcall-1.c stack-fcall-2.c stack-fcall-3.c
if USE_LIBDW
if ACCEPT_GDWARF_ARANGES
stack_fcall_CFLAGS = $(AM_CFLAGS) -gdwarf-aranges
endif
endif

stack_fcall_attach_SOURCES = stack-fcall-attach.c \
	stack-fcall-0.c stack-fcall-1.c stack-fcall-2.c stack-fcall-3.c
if USE_LIBDW
if ACCEPT_GDWARF_ARANGES
stack_fcall_attach_CFLAGS = $(AM_CFLAGS) -gdwarf-aranges
endif
endif

stack_fcall_mangled_SOURCES = stack-fcall-mangled.c \
	stack-fcall-mangled-0.c stack-fcall-mangled-1.c \
	stack-fcall-mangled-2.c stack-fcall-mangled-3.c

dyxlat_test_SOURCES = dyxlat_test.c dyxlat_for_tests.c
dyxlat_test_CPPFLAGS = $(AM_CPPFLAGS) $(CODE_COVERAGE_CPPFLAGS)
dyxlat_test_CFLAGS = $(AM_CFLAGS) $(CODE_COVERAGE_CFLAGS)
dyxlat_test_LDADD = $(LDADD) $(CODE_COVERAGE_LIBS)

trie_test_SOURCES = trie_test.c trie_for_tests.c
trie_test_CPPFLAGS = $(AM_CPPFLAGS) $(CODE_COVERAGE_CPPFLAGS)
trie_test_CFLAGS = $(AM_CFLAGS) $(CODE_COVERAGE_CFLAGS)
trie_test_LDADD = $(LDADD) $(CODE_COVERAGE_LIBS)

include gen_tests.am

if ENABLE_STACKTRACE
STACKTRACE_TESTS = strace-k.test strace-k-p.test strace-k-with-depth-limit.test
if USE_LIBDW
STACKTRACE_TESTS += strace-kk.test strace-kk-p.test strace-k-z.test
endif
if USE_DEMANGLE
STACKTRACE_TESTS += strace-k-demangle.test
endif
if USE_LIBUNWIND
STACKTRACE_XFAIL_TESTS = $(STACKTRACE_TESTS) \
	jsonl-merged-stack.gen.test jsonl-split-stack.gen.test
else
STACKTRACE_XFAIL_TESTS =
endif
else
STACKTRACE_TESTS =
STACKTRACE_XFAIL_TESTS =
endif

DECODER_TESTS = \
	bpf-success-long-y.test \
	brk.test \
	btrfs-X.test \
	btrfs-v.test \
	btrfs-vX.test \
	btrfs-vw.test \
	btrfs-vwX.test \
	btrfs-w.test \
	btrfs-wX.test \
	caps-abbrev.test \
	caps.test \
	clone-flags.test \
	eventfd.test \
	execve-v.test \
	execve.test \
	faccessat.test \
	faccessat2.test \
	fadvise64.test \
	futex.test \
	getuid.test \
	inotify_init-y.test \
	int_0x80.test \
	ioctl.test \
	ioctl_block--pidns-translation.test \
	ioctl_evdev-success.test \
	ipc_msgbuf.test \
	kern_features-fault.test \
	llseek.test \
	lseek.test \
	mmap.test \
	net-y-unix.test \
	net-yy-inet.test \
	net-yy-netlink.test \
	net-yy-unix.test \
	net.test \
	netlink_sock_diag.test \
	nsyscalls-d.test \
	nsyscalls-nd.test \
	nsyscalls.test \
	personality.test \
	pipe.test \
	poll-P.test \
	poll.test \
	prctl-seccomp-strict.test \
	qual_fault-exit_group.test \
	readv.test \
	restart_syscall-p.test \
	rt_sigaction.test \
	scm_rights-fd.test \
	seccomp-strict.test \
	sigaltstack.test \
	sun_path.test \
	syslog-success.test \
	uio.test \
	umount.test \
	umount2.test \
	umovestr.test \
	umovestr2.test \
	uname.test \
	unix-pair-send-recv.test \
	unix-pair-sendto-recvfrom.test \
	xet_thread_area_x86.test \
	xet_thread_area_x86-N.test \
	# end of DECODER_TESTS

MISC_TESTS = \
	attach-f-p.test \
	attach-p-cmd.test \
	attach-p-eperm-already-traced.test \
	attach-p-eperm-already-traced--pidns.test \
	attach-p-eperm-signal.test \
	attach-p-eperm-tracer-outside-pidns.test \
	attach-p-eperm-yama.test \
	bexecve.test \
	clone_ptrace.test \
	count-f.test \
	count_unknown-S.test \
	count_unknown-wall.test \
	count_unknown.test \
	count_unknown_many.test \
	count_unknown_mixed.test \
	delay.test \
	detach-running.test \
	detach-sleeping.test \
	detach-stopped.test \
	detach-vfork.test \
	exec-PATH.test \
	fflush.test \
	filter-unavailable.test \
	filter_seccomp-exitkill.test \
	filter_seccomp-perf.test \
	filtering_fd-syntax.test \
	filtering_syscall-syntax.test \
	first_exec_failure.test \
	fork--pidns-translation.test \
	get_regs.test \
	gettid--pidns-translation.test \
	inject-nf.test \
	interactive_block.test \
	kill-on-exit.test \
	kill_child.test \
	legacy_syscall_info.test \
	legacy_syscall_tampering.test \
	localtime.test \
	looping_threads.test \
	netlink_audit--pidns-translation.test \
	opipe.test \
	options-syntax.test \
	pc.test \
	pidns-cache.test \
	poke-ptrace.test \
	poke-range.test \
	poke-unaligned.test \
	poke.test \
	printpath-umovestr-legacy.test \
	printstrn-umoven-legacy.test \
	qual_fault-syntax.test \
	qual_fault-syscall.test \
	qual_fault.test \
	qual_inject-error-signal-syscall.test \
	qual_inject-error-signal.test \
	qual_inject-retval-syscall.test \
	qual_inject-retval.test \
	qual_inject-signal-syscall.test \
	qual_inject-signal.test \
	qual_inject-syntax.test \
	qual_signal.test \
	qual_syscall.test \
	redirect-fds.test \
	redirect.test \
	restart_syscall.test \
	sigblock.test \
	sigign.test \
	status-detached-threads.test \
	status-detached.test \
	status-none-threads.test \
	status-successful-threads.test \
	status-unfinished-threads.test \
	strace--argv0.test \
	strace--color-no-tty.test \
	strace--color-tty.test \
	strace--hyperlink-no-tty.test \
	strace--hyperlink-tty.test \
	strace--syscall-limit--seccomp-bpf.test \
	strace--syscall-limit.test \
	strace--tips-full.test \
	strace--tips.test \
	strace-C.test \
	strace-D.test \
	strace-DD.test \
	strace-DDD.test \
	strace-E-override.test \
	strace-E-unset.test \
	strace-E.test \
	strace-J-color.test \
	strace-J-get_regs.test \
	strace-J-header-ff.test \
	strace-J-header-merged.test \
	strace-J-header-split.test \
	strace-J-syscall-times.test \
	strace-S.test \
	strace-T_upper.test \
	strace-V.test \
	strace-c-wall-col.test \
	strace-c.test \
	strace-cw.test \
	strace-ff.test \
	strace-log-merge-error.test \
	strace-log-merge-suffix.test \
	strace-p-Y-p.test \
	strace-r.test \
	strace-self.test \
	strace-t.test \
	strace-tt.test \
	strace-ttt.test \
	tampering-notes.test \
	termsig.test \
	threads-execve.test \
	umovestr_cached.test \
	# end of MISC_TESTS

TESTS = $(GEN_TESTS) $(DECODER_TESTS) $(MISC_TESTS) $(STACKTRACE_TESTS)

XFAIL_TESTS_ =
XFAIL_TESTS_m32 = $(STACKTRACE_XFAIL_TESTS)
XFAIL_TESTS_mx32 = $(STACKTRACE_XFAIL_TESTS)
XFAIL_TESTS = $(XFAIL_TESTS_$(MPERS_NAME)) $(XFAIL_TESTS_$(ARCH))

TEST_LOG_COMPILER = env
AM_TEST_LOG_FLAGS = STRACE_ARCH=$(ARCH) STRACE_NATIVE_ARCH=$(NATIVE_ARCH) \
			SIZEOF_KERNEL_LONG_T=$(SIZEOF_KERNEL_LONG_T) \
			SIZEOF_LONG=$(SIZEOF_LONG) \
			MIPS_ABI=$(MIPS_ABI) $(srcdir)/run.sh

@VALGRIND_CHECK_RULES@
VALGRIND_FLAGS = --quiet
VALGRIND_SUPPRESSIONS_FILES = $(abs_srcdir)/strace.supp

check_SCRIPTS = \
	PTRACE_SEIZE.sh \
	arch_prctl.sh \
	filter_seccomp.sh \
	init-once.sh \
	init.sh \
	ioctl-success.sh \
	ipc.sh \
	prctl-success.sh \
	prctl.sh \
	print_scno_getcwd.sh \
	procfs-pidns.sh \
	qualify_personality.sh \
	qualify_personality_all.sh \
	run.sh \
	scno_tampering.sh \
	strace-k-demangle.test \
	strace-k-p.test \
	strace-k-with-depth-limit.test \
	strace-k-z.test \
	strace-k.test \
	strace-kk-p.test \
	strace-kk.test \
	syntax.sh \
	syscall-success.sh \
	# end of check_SCRIPTS

check_DATA = \
	COPYING \
	GPL-2.0-or-later \
	caps-abbrev.awk \
	caps.awk \
	clock.in \
	count-f.expected \
	eventfd.expected \
	filter-unavailable.expected \
	filter_seccomp.in \
	fork--pidns-translation.awk \
	match.awk \
	net.expected \
	pipe.expected \
	poke-range.expected \
	poke-unaligned.expected \
	pure_executables.list \
	qual_fault-exit_group.expected \
	qual_inject-error-signal.expected \
	qual_inject-signal.expected \
	qualify_personality_empty.in \
	regex.in \
	rt_sigaction.awk \
	sched.in \
	sigaltstack.expected \
	status-detached.expected \
	strace--argv0.expected \
	strace--follow-forks-output-separately.expected \
	strace--relative-timestamps-ms.expected \
	strace--relative-timestamps-ns.expected \
	strace--relative-timestamps-s.expected \
	strace--relative-timestamps-us.expected \
	strace--relative-timestamps.expected \
	strace--syscall-limit--seccomp-bpf-1.expected \
	strace--syscall-limit--seccomp-bpf-2.expected \
	strace--syscall-limit--seccomp-bpf-3.expected \
	strace--syscall-times-ms.expected \
	strace--syscall-times-ns.expected \
	strace--syscall-times-s.expected \
	strace--syscall-times-us.expected \
	strace--syscall-times.expected \
	strace--tips-0.exp \
	strace--tips.exp \
	strace-C.expected \
	strace-D.expected \
	strace-DDD.expected \
	strace-E-unset.expected \
	strace-E.expected \
	strace-T_upper.expected \
	strace-ff.expected \
	strace-k-demangle.expected \
	strace-k-p.expected \
	strace-k-with-depth-limit.expected \
	strace-k.expected \
	strace-kk-p.expected \
	strace-kk.expected \
	strace-r.expected \
	strace.supp \
	strauss_body.exp \
	strauss_head.exp \
	sun_path.expected \
	trace_clock.in \
	trace_creds.in \
	trace_fstat.in \
	trace_fstatfs.in \
	trace_lstat.in \
	trace_personality_32.in \
	trace_personality_64.in \
	trace_personality_number_32.in \
	trace_personality_number_64.in \
	trace_personality_number_x32.in \
	trace_personality_regex_32.in \
	trace_personality_regex_64.in \
	trace_personality_regex_x32.in \
	trace_personality_statfs_32.in \
	trace_personality_statfs_64.in \
	trace_personality_statfs_x32.in \
	trace_personality_x32.in \
	trace_question.in \
	trace_stat.in \
	trace_stat_like.in \
	trace_statfs.in \
	trace_statfs_like.in \
	uio.expected \
	umovestr.expected \
	unix-pair-send-recv.expected \
	unix-pair-sendto-recvfrom.expected \
	# end of check_DATA

EXTRA_DIST = \
	attach-p-cmd.h \
	clock_adjtime-common.c \
	clock_xettime-common.c \
	clone_untraced-inject.sh \
	clone_untraced.sh \
	cur_audit_arch.h \
	fadvise.h \
	fcntl-common.c \
	file_xetattr-common.c \
	fstatat.c \
	fstatx.c \
	gen_pure_executables.sh \
	gen_tests.in \
	gen_tests.sh \
	getresugid.c \
	getsiginfo-esrch.sh \
	init_delete_module.h \
	ioctl_kvm_run_common.c \
	jsonl-accept-f.c \
	jsonl-access-secontext.c \
	jsonl-access.c \
	jsonl-adjtimex.c \
	jsonl-aio.c \
	jsonl-bpf.c \
	jsonl-capset.c \
	jsonl-chdir.c \
	jsonl-clock_gettime.c \
	jsonl-clone.c \
	jsonl-clone3.c \
	jsonl-clone_untraced.c \
	jsonl-close_range.c \
	jsonl-connect-sockaddr.c \
	jsonl-copy_file_range.c \
	jsonl-delayed.c \
	jsonl-dev-tun-yy.c \
	jsonl-dup-y.c \
	jsonl-dup-yy.c \
	jsonl-execve-detach.c \
	jsonl-execve.c \
	jsonl-execveat-thread.c \
	jsonl-exit_args_lost.c \
	jsonl-fanotify_init.c \
	jsonl-fcntl-getfd.c \
	jsonl-fcntl-getfl.c \
	jsonl-fcntl-getlease.c \
	jsonl-fcntl-seals.c \
	jsonl-fcntl-sig.c \
	jsonl-file_setattr.c \
	jsonl-fork-f.c \
	jsonl-fsconfig.c \
	jsonl-futex_waitv.c \
	jsonl-get_mempolicy.c \
	jsonl-get_thread_area.c \
	jsonl-getcpu.c \
	jsonl-getdents64-v.c \
	jsonl-getdents64.c \
	jsonl-getegid.c \
	jsonl-geteuid.c \
	jsonl-getgid.c \
	jsonl-getrandom.c \
	jsonl-getresuid.c \
	jsonl-getsockname.c \
	jsonl-getxattrat.c \
	jsonl-group_req.c \
	jsonl-injected.c \
	jsonl-io_uring_register.c \
	jsonl-ioctl_evdev.c \
	jsonl-ioctl_evdev_bitset.c \
	jsonl-ioctl_kd.c \
	jsonl-ioctl_kd_io.c \
	jsonl-ioctl_kd_kbent.c \
	jsonl-ioctl_kd_sound.c \
	jsonl-ioctl_kd_tone.c \
	jsonl-ioctl_kd_uniscrnmap.c \
	jsonl-ioctl_gpio.c \
	jsonl-ioctl_kvm_run.c \
	jsonl-ioctl_lirc.c \
	jsonl-ioctl_pidfd.c \
	jsonl-ioctl_random.c \
	jsonl-ioctl_block.c \
	jsonl-ioctl_btrfs.c \
	jsonl-ioctl_dm.c \
	jsonl-ioctl_perf.c \
	jsonl-ioctl_ptp.c \
	jsonl-ioctl_scsi.c \
	jsonl-ioctl_seccomp.c \
	jsonl-ioctl_sock_gifconf.c \
	jsonl-ioctl_termios.c \
	jsonl-ioctl_tun_filter.c \
	jsonl-ioctl_unknown.c \
	jsonl-ioprio_get.c \
	jsonl-ip.c \
	jsonl-ip_mreq.c \
	jsonl-keyctl.c \
	jsonl-kill.c \
	jsonl-killed.c \
	jsonl-landlock_create_ruleset.c \
	jsonl-listmount.c \
	jsonl-lsm_get_self_attr.c \
	jsonl-lsm_set_self_attr.c \
	jsonl-membarrier.c \
	jsonl-memfd_create.c \
	jsonl-memfd_secret.c \
	jsonl-mincore.c \
	jsonl-mknodat.c \
	jsonl-mlockall.c \
	jsonl-mmap.c \
	jsonl-mount.c \
	jsonl-move_pages.c \
	jsonl-mseal.c \
	jsonl-name_to_handle_at.c \
	jsonl-net-packet_mreq.c \
	jsonl-netlink_crypto.c \
	jsonl-netlink_generic.c \
	jsonl-netlink_kobject_uevent.c \
	jsonl-netlink_netfilter.c \
	jsonl-netlink_nlctrl.c \
	jsonl-netlink_protocol.c \
	jsonl-netlink_route.c \
	jsonl-netlink_selinux.c \
	jsonl-nfnetlink_acct.c \
	jsonl-nfnetlink_cthelper.c \
	jsonl-nfnetlink_ctnetlink.c \
	jsonl-nfnetlink_ctnetlink_exp.c \
	jsonl-nfnetlink_cttimeout.c \
	jsonl-nfnetlink_ipset.c \
	jsonl-nfnetlink_nft_compat.c \
	jsonl-nfnetlink_nftables.c \
	jsonl-nfnetlink_osf.c \
	jsonl-nfnetlink_queue.c \
	jsonl-nfnetlink_ulog.c \
	jsonl-nlattr.c \
	jsonl-nlattr_br_port_msg.c \
	jsonl-nlattr_cachereport.c \
	jsonl-nlattr_crypto_user_alg.c \
	jsonl-nlattr_dcbmsg.c \
	jsonl-nlattr_fib_rule_hdr.c \
	jsonl-nlattr_ifaddrlblmsg.c \
	jsonl-nlattr_ifaddrmsg.c \
	jsonl-nlattr_ifinfomsg.c \
	jsonl-nlattr_ifla_af_spec.c \
	jsonl-nlattr_ifla_brport.c \
	jsonl-nlattr_ifla_linkinfo.c \
	jsonl-nlattr_ifla_port.c \
	jsonl-nlattr_ifla_protinfo.c \
	jsonl-nlattr_ifla_proto_down_reason.c \
	jsonl-nlattr_ifla_vfinfo.c \
	jsonl-nlattr_ifla_xdp.c \
	jsonl-nlattr_ifstats.c \
	jsonl-nlattr_inet_diag_req_compat.c \
	jsonl-nlattr_inet_diag_req_v2.c \
	jsonl-nlattr_mdba_router_port.c \
	jsonl-nlattr_ndmsg.c \
	jsonl-nlattr_ndtmsg.c \
	jsonl-nlattr_netconfmsg.c \
	jsonl-nlattr_netlink_diag_msg.c \
	jsonl-nlattr_nhmsg.c \
	jsonl-nlattr_nlmsgerr.c \
	jsonl-nlattr_rtgenmsg.c \
	jsonl-nlattr_rtmsg.c \
	jsonl-nlattr_tc_stats.c \
	jsonl-nlattr_tca_stab.c \
	jsonl-nlattr_tcamsg.c \
	jsonl-nlattr_tcmsg.c \
	jsonl-nlattr_unix_diag_msg.c \
	jsonl-pause.c \
	jsonl-perf_event_open.c \
	jsonl-perf_event_open-v.c \
	jsonl-personality.c \
	jsonl-personality_switch.c \
	jsonl-pidfd_getfd-yy.c \
	jsonl-pidfd_send_signal.c \
	jsonl-poke.c \
	jsonl-ppoll.c \
	jsonl-prctl.c \
	jsonl-restart_syscall.c \
	jsonl-sched_getaffinity.c \
	jsonl-recvfrom.c \
	jsonl-recvmsg.c \
	jsonl-seccomp-filter.c \
	jsonl-sendfile.c \
	jsonl-signalfd4.c \
	jsonl-sendmmsg.c \
	jsonl-semctl.c \
	jsonl-shmget.c \
	jsonl-sock_filter.c \
	jsonl-prctl-dumpable.c \
	jsonl-prctl-mce-kill.c \
	jsonl-prctl-no-args.c \
	jsonl-prctl-pdeathsig.c \
	jsonl-prctl-sched-core.c \
	jsonl-prctl-tsc.c \
	jsonl-printsignal.c \
	jsonl-prlimit64.c \
	jsonl-process_vm_readv.c \
	jsonl-process_vm_writev.c \
	jsonl-ptrace.c \
	jsonl-pwritev.c \
	jsonl-quotactl.c \
	jsonl-recvmmsg.c \
	jsonl-rt_sigprocmask.c \
	jsonl-rt_sigtimedwait.c \
	jsonl-rt_tgsigqueueinfo.c \
	jsonl-sched_get_priority_mxx.c \
	jsonl-sched_getscheduler.c \
	jsonl-seccomp_get_notif_sizes.c \
	jsonl-select.c \
	jsonl-set_thread_area.c \
	jsonl-setgroups.c \
	jsonl-setxattr.c \
	jsonl-sigchld.c \
	jsonl-signal.c \
	jsonl-sockopt-icmp_filter.c \
	jsonl-sockopt-port_range.c \
	jsonl-stack.c \
	jsonl-status-none.c \
	jsonl-statx.c \
	jsonl-stopped.c \
	jsonl-summary-wall.c \
	jsonl-summary.c \
	jsonl-superseded.c \
	jsonl-swapon.c \
	jsonl-sysinfo.c \
	jsonl-time.c \
	jsonl-times.c \
	jsonl-timespec.c \
	jsonl-timestamps.c \
	jsonl-unshare.c \
	jsonl-ustat.c \
	jsonl-utime.c \
	jsonl-v4l2-create_bufs.c \
	jsonl-v4l2-querycap.c \
	jsonl-v4l2.c \
	jsonl-vfork-f.c \
	jsonl-wait4.c \
	jsonl-write.c \
	jsonl-writev.c \
	jsonl-xattr.c \
	jsonl.h \
	jsonl-clone_untraced.sh \
	jsonl-ioctl.sh \
	jsonl-netlink_sock_diag.sh \
	jsonl-ip.sh \
	jsonl-personality_switch.sh \
	jsonl-stack.sh \
	jsonl-summary.sh \
	jsonl-timestamps.sh \
	jsonl.sh \
	jsonl_ioctl.h \
	jsonl_netlink.h \
	jsonl_nlattr_ifla.h \
	jsonl_nlattr_ifla_af_inet6.h \
	jsonl_setsockopt.h \
	kernel_old_timespec.h \
	kernel_old_timex.h \
	kill-on-exit.sh \
	ksysent.sed \
	legacy_poke_arg.sh \
	lstatx.c \
	nlattr_ifla.h \
	nlattr_ifla_af_inet6.h \
	nsyscalls.h \
	poke_arg.c \
	poke_arg.sh \
	print_user_desc.c \
	printclockname.c \
	printsignal.c \
	printxval.c \
	process_vm_readv_writev.c \
	pselect6-common.c \
	quotactl.h \
	semop-common.c \
	semtimedop-common.c \
	semtimedop-syscall.c \
	setfsugid.c \
	setns-report-ns-id-children.c \
	setns-report-ns-id-common.h \
	setns-report-ns-id-user-common.c \
	setns-report-ns-id.c \
	setresugid.c \
	setreugid.c \
	setugid.c \
	sockaddr_xlat.c \
	sockname.c \
	stack-fcall.h \
	test_fs_xflags.h \
	time_enjoyment.h \
	umode_t.c \
	xchownx.c \
	xgetdents.c \
	xgetrlimit.c \
	xselect.c \
	xstatfs.c \
	xstatfs64.c \
	xstatfsx.c \
	xstatx.c \
	xutimes.c \
	$(check_DATA) \
	$(check_SCRIPTS) \
	$(TESTS) \
	# end of EXTRA_DIST

if ENABLE_INSTALL_TESTS
testslibexecdir = $(libexecdir)/strace/tests$(MPERS_NAME)
testslibexec_PROGRAMS = $(check_PROGRAMS)
testslibexec_DATA = $(check_DATA)
testslibexec_SCRIPTS = $(check_SCRIPTS) $(TESTS)
endif

ksysent.h: $(srcdir)/ksysent.sed
	echo '#include <asm/unistd.h>' | \
		$(CPP) $(AM_CPPFLAGS) $(CPPFLAGS) -dM - > $@.t1
	LC_COLLATE=C sed -E -n -f $(srcdir)/ksysent.sed < $@.t1 > $@.t2
	mv -f $@.t2 $@
	rm -f $@.t1

$(ksysent_OBJECTS): ksysent.h

clean-local: clean-local-check
.PHONY: clean-local-check
clean-local-check:
	-rm -rf -- $(TESTS:.test=.dir) $(GEN_TESTS:.gen.test=.dir)

.PHONY: check-prerequisites-local
check-prerequisites-local: $(check_LIBRARIES) $(check_PROGRAMS)

.PHONY: check-valgrind-local
check-valgrind-local: $(check_LIBRARIES) $(check_PROGRAMS)

CLEANFILES = ksysent.h

include ../src/scno.am
