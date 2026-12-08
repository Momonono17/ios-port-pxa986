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

## Step 2 (patch `tools/xnu/patches/xnu-hd2-darwin15-syscalls.patch`)

`syscalls.master` extended to 500 slots with the Darwin 15 numbering; `bsd/kern/kern_darwin15.c` adds:
- `*at` family (open/faccessat/fchmodat/fchownat/fstatat(64)/linkat/unlinkat/readlinkat/symlinkat/mkdirat/
  renameat/getattrlistat): works for `AT_FDCWD` or an absolute path; a real directory fd gives ENOSYS (TODO: nameiat).
- `guarded_*_np`: plain calls, guards not enforced. `pselect`: via select, sigmask ignored.
- `kdebug_trace64/_string`, `thread_selfusage`, `vfs_purge`, `system_override`, `proc_trace_log`: succeed, do nothing.
- ENOSYS for now: `kevent_qos`, `bsdthread_ctl`, `usrctl`, `telemetry`, `sfi_*`, `getattrlistbulk`, `openbyid_np`,
  `work_interval_ctl`, `proc_rlimit_control`, stackshot/pgo.
- 394/395 were `setlcid/getlcid` in Darwin 13 (Darwin 15 reuses them for pselect): moved to 447/448.
Not compiled yet on CI when written: first build may need small fixes.

## GPU (spoof)

`drivers/xnu/gpu-spoof/`: faux IOAccelerator `IMGSGX543` (iPad2,1) avec un backend remplaçable
(`goya_gpu=0|1|2` : null, CPU, Vivante). Squelette, non compilé. Un faux nom ne suffit pas à
dessiner : les bibliothèques d'iOS 9 émettent du PowerVR ; il faut un backend qui les traite.

### Vérifier avant de coder le pilote GL
Un texte reçu d'une autre IA donne des noms (`IOGLBundleName`, `gliCreateContext`, `GLIFunctionDispatch`)
non vérifiés. `tools/ios9/inspect-gl.sh` lit le vrai rootfs iOS 9 et écrit `build/ios9/gl-report.txt`
(extensions GL, chaînes du dyld shared cache, symboles du bundle `IMGSGX543GLDriver`). Ne rien coder
sur ces noms avant ce rapport. Ordre : (1) accélérateur factice + driver GL « stub » (écran uni) pour
que backboardd/SpringBoard démarrent ; (2) rendu CPU vers le framebuffer ; (3) Vivante (Mesa/Etnaviv).

### Résultat de inspect-gl.sh (iPad2,1 9.3.5, rootfs réel)
Confirmé dans le dyld shared cache : `/System/Library/Extensions/IMGSGX543GLDriver.bundle` (existe dans le
rootfs), `IMGSGX543-124.1`, services `IOAcceleratorES` / `IOAcceleratorESLegacy`, fonctions
`gliCreateContext`, `gliCreateContextWithShared`, `gliAttachDrawable`, `gliAttachDrawableWithOptions`,
structures `__GLIContextRec` et `__GLIFunctionDispatchRec` (table de pointeurs). `IOGLBundleName` : non trouvé.
`OpenGLES.framework/GLEngine.bundle` est un vrai fichier (hors cache). À lire ensuite : les symboles exportés
de IMGSGX543GLDriver et de GLEngine (script étendu).

### inspect-gl (2e tour) : les exécutables GL sont dans le cache dyld
`IMGSGX543GLDriver.bundle` (Info.plist + _CodeSignature seulement) et `OpenGLES.framework/GLEngine.bundle`
(vide) n'ont PAS d'exécutable sur disque : ils sont dans dyld_shared_cache_armv7. Poser un fichier au même chemin
ne remplace rien. Piste (hypothèse à confirmer, `tools/ios9/inspect-gl2.sh`) : le nom du bundle vient du service
IOKit de l'accélérateur ("IMGSGX543-124.1") ; publier un autre nom (ex. GoyaSW) depuis `drivers/xnu/gpu-spoof`
ferait charger depuis le disque un bundle absent du cache. rootfs.hfs fait bien 2 GiB (le volume HFS déclare 1 905 336 320 o,
242 Mo libres).

### inspect-gl 3e tour : CONFIRMÉ
Le chargeur GL lit la propriété IOKit `IOGLESBundleName` du service accélérateur, puis ouvre
`/System/Library/Extensions/%s.bundle/%s`. Le pilote exporte l'API `gld*` (gldInitializeLibrary, gldGetVersion,
gldCreateDevice, gldPopulateRendererInfo, …). Plan : GoyaGPUSpoof publie IOGLESBundleName="GoyaSW" ; un bundle
GoyaSW.bundle/GoyaSW (dylib armv7) exporte gld* ; il rend d'abord une couleur unie, puis CPU, puis Vivante.
