# iOS 9.3.5 on xnu-hd2 (Darwin 13): first gap measurement

Compared `bsd/kern/syscalls.master` of xnu-hd2 (Darwin 13.0.0, the base of jakaco/goya-ios-port)
with Apple's `xnu-3248.60.10` (Darwin 15.6, the kernel of iOS 9.3). Script-based, approximate.

- 440 vs 500 syscall slots. **No syscall was renumbered**, so existing numbers stay valid.
- About 44 names exist only in Darwin 15 (output of the script, some like `sysctl` may be a parsing
  artefact): the `*at` family (openat, fstatat, mkdirat, unlinkat, renameat, linkat, symlinkat,
  readlinkat, faccessat, fchmodat, fchownat, getattrlistat), `guarded_*_np`, `pselect`, `kevent_qos`,
  `getattrlistbulk`, `bsdthread_ctl`, `proc_rlimit_control`, `telemetry`, `sfi_*`, `usrctl`,
  `work_interval_ctl`, `thread_selfusage`, `kdebug_trace_string/64`, `openbyid_np`, `vfs_purge`.
- Mach side: Darwin 15 adds `mach_voucher.defs`, `mach_voucher_attr_control.defs`,
  `coalition_notification.defs`; xnu-hd2 has legacy `mach_norma.defs`, `memory_object_name.defs`.
  Vouchers are used by libdispatch/launchd in iOS 9, so they cannot be skipped.

Not measured yet (needs the iOS 9 IPSW): commpage layout, dyld shared cache version, code signing /
AMFI hooks, sandbox, kevent_qos/workqueue behaviour, `proc_info` flavours.

Order of work: stub the missing syscalls to ENOSYS and run iOS 9's launchd until it needs one; add
the `*at` family first (simple wrappers over the existing calls); then vouchers.
