// SchedAssistExtImpl.cpp - clean-room A52s implementation of ISchedAssistExt.
//
// Replaces the donor libSchedAssistExtImpl.so (system_ext) whose backend
// talks to Oplus-only kernel nodes (/proc/oplus_binder/ux_flag,
// /proc/oplus_scheduler/sched_assist/*, /proc/oplus_frame_boost/*,
// /proc/<pid>/task/<tid>/ux_state) that do not exist on the Samsung A52s
// kernel, producing constant E-log spam and zero applied boosts.
//
// Samsung mechanism used instead: per-thread util-clamp via
// sched_setattr(2)/sched_getattr(2) (the same mechanism the donor uses for
// setThreadUclamp/getThreadUclamp). Frame-boost (OFB) and other Oplus-only
// surfaces are accepted as successful no-ops (identical functional outcome
// to today on A52s, without the error spam). binderSetThreadUxFlagByIoctl
// deliberately returns -1 so framework Java falls back to the native
// setBinderThreadUxFlag below (its designed fallback path).
#include "android/SchedAssistExt.h"

#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <sys/syscall.h>
#include <unistd.h>

#ifndef SYS_sched_setattr
#define SYS_sched_setattr 274
#endif
#ifndef SYS_sched_getattr
#define SYS_sched_getattr 275
#endif

namespace android {
namespace {

struct SchedAttr {
    uint32_t size;
    uint32_t policy;  // SCHED_NORMAL = 0
    uint64_t flags;
    int32_t nice;
    uint32_t prio;
    uint64_t runtime;
    uint64_t deadline;
    uint64_t period;
    uint32_t util_min;
    uint32_t util_max;
};

int schedSetUclamp(int tid, uint32_t utilMin, uint32_t utilMax) {
    SchedAttr attr{};
    attr.size = sizeof(attr);
    attr.policy = 0;  // SCHED_NORMAL
    attr.util_min = utilMin;
    attr.util_max = utilMax;
    return (int)syscall(SYS_sched_setattr, tid, &attr, 0);
}

int schedGetUclamp(int tid, uint32_t* utilMin, uint32_t* utilMax) {
    SchedAttr attr{};
    attr.size = sizeof(attr);
    long r = syscall(SYS_sched_getattr, tid, &attr, sizeof(attr), 0);
    if (r != 0) return (int)r;
    if (utilMin) *utilMin = attr.util_min;
    if (utilMax) *utilMax = attr.util_max;
    return 0;
}

uint32_t uxToUtilMin(int ux) {
    return ux != 0 ? 512u : 0u;
}

}  // namespace

class SchedAssistExtImpl : public ISchedAssistExt {
public:
    ~SchedAssistExtImpl() override = default;
    // -- Frame boost surface: accepted no-ops (no Samsung equivalent node;
    //    identical functional outcome to the donor impl on this kernel).
    int ofbSetFps(int, int, int64_t, int64_t) override { return 0; }
    int ofbSetSfMsgTrans(int, int, int, int) override { return 0; }
    int ofbBoostHint(int, int, int, int, int, int) override { return 0; }
    int ofbEndFrame(int, int, int64_t) override { return 0; }
    int mfbFrameHint(int, int) override { return 0; }
    int mfbSetFrameBufferObject(int64_t) override { return 0; }
    int ofbIsHwuiRenderThread(int) override { return 0; }
    int ofbSetTaskTagging(int, int) override { return 0; }
    int ofbSfFrameMissed(int, int) override { return 0; }
    int ofbSfComposeHint(int, int, int64_t, int64_t, int64_t) override { return 0; }
    int ofbSetHwuiTaskId(int, int) override { return 0; }
    int ofbSetRenderThreadId(int tid) override { mRenderTid = tid; return 0; }
    int ofbFrameBufferHint(int, unsigned long, int, unsigned long) override { return 0; }

    // -- Binder/UI thread UX via sched_setattr util-clamp.
    int binderSetThreadUxFlagByIoctl(int, int) override {
        // No oplus_binder kernel node on Samsung; returning -1 makes the
        // framework fall back to native setBinderThreadUxFlag (by design).
        return -1;
    }
    int ctrlThreadUx(int pid, int tid, int ux) override {
        return setThreadAsUx(tid, pid, ux);
    }
    int ctrlKpWindowChanged(int, int) override { return 0; }
    int readThreadUx(int pid, int tid) override {
        uint32_t mn = 0, mx = 0;
        if (schedGetUclamp(tid > 0 ? tid : pid, &mn, &mx) != 0) return 0;
        return mn > 0 ? 1 : 0;
    }
    int ctrlAppThreadUx(int pid, int tid, int ux) override {
        return setThreadAsUx(tid, pid, ux);
    }
    int readAppThreadUx(int pid, int tid) override { return readThreadUx(pid, tid); }
    int getRenderThreadId() override { return mRenderTid; }

    // -- Frame-boost configuration: accepted no-ops.
    int ofbCfgEnabled(bool enable) override { mOfbEnabled = enable; return 0; }
    int ofbCfgAppFrameParam(int, int, int, int, int, int, int, int, int, int,
                            int, int, int, int, int, int, int) override { return 0; }
    int ofbCfgFrameTask(int, int, int, int, int) override { return 0; }

    // -- Input-method flag: no Samsung equivalent; accept silently.
    int setImFlag(int, int) override { return 0; }
    int getImFlag(int, int) override { return 0; }
    int setImFlagForApp(int, int) override { return 0; }

    // -- Audio task state: map to util-clamp on the audio tid best-effort.
    int setAudioStatus(int) override { return 0; }
    int setAudioTaskBoost(int pid, int tid, bool boost) override {
        return setThreadAsUx(tid, pid, boost ? 1 : 0);
    }
    int setAudioTaskBoostForApp(int pid, int tid, bool boost) override {
        return setThreadAsUx(tid, pid, boost ? 1 : 0);
    }

    // -- Info queries: no fabricated data.
    int getUIInfo() override { return 0; }
    int getRasterInfo() override { return 0; }

    // -- Flutter/surface: accepted no-ops.
    int markFlutter() override { return 0; }
    int connectSurface() override { return 0; }
    int disconnectSurface() override { return 0; }

    // -- App UX tids / binder UX / uclamp.
    int getUxAppTids(int* o1, int* o2, int* o3, int* o4) override {
        if (o1) *o1 = 0;
        if (o2) *o2 = 0;
        if (o3) *o3 = 0;
        if (o4) *o4 = 0;
        return 0;
    }
    int setBinderThreadUxFlag(int tid, int uxFlag) override {
        int target = tid > 0 ? tid : 0;  // 0 = calling thread
        return schedSetUclamp(target, uxToUtilMin(uxFlag), 1024) == 0 ? 0 : -1;
    }
    int setThreadUclamp(int tid, int minUclamp, int maxUclamp) override {
        uint32_t mn = minUclamp < 0 ? 0 : (uint32_t)minUclamp;
        uint32_t mx = maxUclamp < 0 ? 1024u : (uint32_t)maxUclamp;
        return schedSetUclamp(tid, mn, mx) == 0 ? 0 : -1;
    }
    int getThreadUclamp(int tid, int* minUclamp, int* maxUclamp) override {
        uint32_t mn = 0, mx = 0;
        int r = schedGetUclamp(tid, &mn, &mx);
        if (r != 0) return -1;
        if (minUclamp) *minUclamp = (int)mn;
        if (maxUclamp) *maxUclamp = (int)mx;
        return 0;
    }

    int lockBoostHint(bool) override { return 0; }
    int ofbNotifyMsg(const int&, const unsigned long&, const int&,
                     const unsigned long&, const unsigned long&) override { return 0; }
    int setDDLParams(int, int, int, int) override { return 0; }

    // Non-virtual helpers (donor impl exports these; framework JNI calls
    // sharedFdOpen/fdClose directly by symbol).
    int sharedFdOpen(char* /*path*/) {
        // Framework Java ioctls this fd; /dev/null makes ioctl fail with
        // ENOTTY so Java takes its native fallback (setBinderThreadUxFlag)
        // instead of logging "mSharedBinderUxFd=-1" errors forever.
        return open("/dev/null", O_RDWR | O_CLOEXEC);
    }
    int fdClose(int fd) {
        if (fd >= 0) close(fd);
        return 0;
    }
    int setThreadAsUx(int tid, int pid, int ux) {
        int target = tid > 0 ? tid : (pid > 0 ? pid : 0);
        return schedSetUclamp(target, uxToUtilMin(ux), 1024) == 0 ? 0 : -1;
    }
    int setThreadAsUx(int tid, int pid, int ux, int /*mode*/) {
        return setThreadAsUx(tid, pid, ux);
    }

private:
    int mRenderTid = 0;
    bool mOfbEnabled = false;
};

class SchedAssistExtFactoryImpl : public SchedAssistExtFactory {
public:
    virtual ~SchedAssistExtFactoryImpl() = default;
    ISchedAssistExt* createSchedAssistExt() override {
        // Donor semantics: process-wide singleton, raw pointer return.
        static SchedAssistExtImpl* inst = new SchedAssistExtImpl();
        return inst;
    }
};

}  // namespace android

extern "C" android::SchedAssistExtFactory* createExtendedFactory() {
    return new android::SchedAssistExtFactoryImpl();
}

namespace android {

SchedAssistExtFactory* SchedAssistExtFactory::get() {
    static SchedAssistExtFactoryImpl* inst = new SchedAssistExtFactoryImpl();
    return inst;
}

SchedAssistExtFactory* SchedAssistExtFactory::getVendor() {
    return get();
}

}  // namespace android
