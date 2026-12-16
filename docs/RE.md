# SchedAssistExt reverse engineering (donor -> A52s clean-room)

## Why

ColorOS ships `libSchedAssistExtImpl.so` (system_ext) whose backend talks to
Oplus-only kernel nodes that do not exist on the Samsung A52s kernel:

- `/proc/oplus_binder/ux_flag` (shared fd, ioctl from Java)
- `/proc/oplus_scheduler/sched_assist/{ux_task,ux_task_app,im_flag,im_flag_app,audio/status,hint_message,ddl_task}`
- `/proc/oplus_frame_boost/{ctrl,sys_ctrl}`, `/proc/oplus_frame_boost_async/async_perf_ctrl`
- `/proc/<pid>/task/<tid>/ux_state`
- `/proc/sys/fbg/`

Result on A52s (2026-12-15 perf capture): 3,737 `SchedAssist` W/E lines
(`binderSetThreadUxFlagByIoctl: mSharedBinderUxFd=-1 is invalid` 3,130x,
`open sharedFd failed` 546x), zero boosts ever applied.

## Loader architecture (verified by disassembly)

- `libSchedAssistJni.so` (system_server) contains
  `ExtensionsLoader<SchedAssistExtFactory>`:
  - `get()` dlopens `libSchedAssistExtImpl.so` (system_ext) and dlsyms
    `createExtendedFactory`. **This is the path in use on A52s.**
  - `getVendor()` dlopens `libSchedAssistExtImpl_vendor.so` (odm) first for
    vendor-specific calls.
- Donor Ace 6 ships both impls, but they are **different interface
  versions**: vendor impl vtable = 42 slots, system impl = 43 slots with
  shifted layout from slot 15 (`binderSetThreadUxFlagByIoctl`,
  `ctrlKpWindowChanged`, `getImFlag`, `getUIInfo`, `getRasterInfo`,
  `markFlutter`, `connectSurface`, `ofbNotifyMsg`, `setDDLParams` exist
  only in the system layout). The shipped JNI calls through the **system
  (43-slot) layout**, so our replacement targets that layout and installs
  as `/system_ext/lib64/libSchedAssistExtImpl.so`.
- Factory contract: `createExtendedFactory()` returns a raw
  `SchedAssistExtFactory*` (`new SchedAssistExtFactoryImpl`, 8-byte object,
  vptr only). `SchedAssistExtFactoryImpl::createSchedAssistExt()` returns
  `sp<ISchedAssistExt>` (singleton via `sInst` in donor impls).
- RefBase in donor headers is a slim custom variant: virtual destructor
  only in the vtable (slots 0/1), strong/weak counters are inline int64 at
  object offsets +8/+16 initialized to -1. Our header replicates that ABI
  exactly (verified: our vtable matches donor slot-for-slot, 360 bytes).

## Java side

`TransitionControllerExtImpl.hookSetBinderUxFlag` and siblings:

```java
if (manager.setBinderThreadUxFlagByIoctl(tid, ux) != 0) {
    manager.setBinderThreadUxFlag(tid, ux);  // native fallback
}
```

`setBinderThreadUxFlagByIoctl` ioctls the fd from `sharedFdOpen()`. When
that fd is -1 it logs `mSharedBinderUxFd=-1 is invalid` (the spam) and
returns nonzero -> native fallback. Our impl returns a valid `/dev/null`
fd from `sharedFdOpen` (ioctl fails ENOTTY -> fallback, no -1 spam) and
implements the native path with `sched_setattr` util-clamp.

## Samsung mapping (our impl)

| Donor surface | A52s implementation |
|---|---|
| Thread UX (`setThreadAsUx`, `ctrlThreadUx`, `ctrlAppThreadUx`, binder UX) | `sched_setattr(tid, SCHED_NORMAL, util_min = ux?512:0, util_max=1024)` |
| `setThreadUclamp`/`getThreadUclamp` | same syscalls (donor semantics preserved) |
| `readThreadUx`/`readAppThreadUx` | `sched_getattr` util_min > 0 |
| `sharedFdOpen` | `open("/dev/null", O_RDWR)` (ioctl ENOTTY -> Java native fallback) |
| Frame boost OFB/MFB (`/proc/oplus_frame_boost/*`) | accepted no-op success (no Samsung equivalent; same functional outcome as donor impl on A52s = no boost, minus error spam) |
| `im_flag*` (input method) | accepted no-op |
| Audio task boost | util-clamp on the given tid |
| `getUxAppTids` | zeroes (no fabricated tids) |
| `getRenderThreadId` | last id from `ofbSetRenderThreadId` (0 if unset) |
| Info queries | 0 (no fabricated values) |
| Flutter/surface/notify/DDL/cfg | accepted no-ops |

## Verification

- Vtable slot-for-slot vs donor system impl (llvm-readelf relocations):
  43/43 match (slot 0 is an ICF alias to the base dtor with identical
  trivial-dtor code; slot 1 deleting dtor matches by symbol).
- Live device: see project handoff for flash/boot/log results.

## Risks

- Runs inside `system_server` (framework process). A bad vtable or crash
  = bootloop; rollback = previous system image (kept alongside).
- `sched_setattr` from system_server on other processes' tids: allowed
  for uid 1000 on own threads; cross-process may EPERM -> we return -1
  and framework proceeds (same as donor fail path, minus spam).
