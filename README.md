# oplus-schedassist-hal

Clean-room `ISchedAssistExt` implementation for ColorOS 17 on Samsung Galaxy
A52s 5G. Replaces the donor `libSchedAssistExtImpl.so`, whose backend talks to
Oplus-only kernel nodes (`/proc/oplus_binder`, `/proc/oplus_scheduler`,
`/proc/oplus_frame_boost`) that do not exist on the A52s kernel — every
SchedAssist call failed with error-log spam and no boost was ever applied.

Our implementation matches the donor 43-slot vtable exactly (verified by
relocation dump) and maps thread-UX operations onto Samsung-available
mechanisms (`sched_setattr` util-clamp); Oplus-only surfaces (frame boost,
input-method flag) are accepted as silent no-ops. See `docs/RE.md` for the
full reverse engineering (loader architecture, Java ioctl fallback, factory
contract, slim RefBase ABI).

## Build

```bash
./standalone/build.sh
```

Produces `standalone/dist/libSchedAssistExtImpl.so` (AArch64, static libc++).

## Install

Stage over `/system_ext/lib64/libSchedAssistExtImpl.so` in the system image
(same SONAME/exports; file contexts from the donor system image apply).

---

## Target device & community

Ported for **ColorOS 17.0.1 (Android 17) on the Samsung Galaxy A52s 5G
(`a52sxq`, SM7325)** — clean-room implementation bound to the real A52s
sysfs/hardware nodes; no donor-only nodes and no fabricated values.

**Telegram**
- Main channel: [@CoreXports](https://t.me/CoreXports)
- Discussion group: [@CoreXHubb](https://t.me/CoreXHubb)
