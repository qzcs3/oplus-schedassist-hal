// SchedAssistExt.h - reconstructed ISchedAssistExt interface (ColorOS 17).
//
// Reverse-engineered from the donor ColorOS 17.0.1 binaries:
//   - system_ext/lib64/libSchedAssistExtImpl.so (43-slot vtable; the layout
//     libSchedAssistJni.so in system_server calls through)
//   - odm/lib64/libSchedAssistExtImpl_vendor.so (older 42-slot layout)
//
// Virtual declaration ORDER is load-bearing and matches the donor
// SchedAssistExtImpl vtable slot-for-slot (verified by relocation dump).
// The donor RefBase is a slim custom variant: virtual destructor only,
// strong/weak int64 counters inline at +8/+16 (no onFirstRef virtuals in
// the vtable). Our shim below replicates that exact ABI so sp<> handling
// in the prebuilt JNI library manipulates our objects correctly.
#pragma once

#include <atomic>
#include <cstdint>

namespace android {

class RefBase {
public:
    RefBase() : mStrong(-1), mWeak(-1) {}
    virtual ~RefBase() = default;

    // NOTE: no virtual hooks here on purpose - the donor slim RefBase has
    // only the virtual destructor in its vtable (ISchedAssistExt methods
    // start at slot 2). Adding virtuals would shift every slot.
    void incStrong(const void* /*id*/) { mStrong.fetch_add(1); }
    void decStrong(const void* /*id*/) {
        if (mStrong.fetch_sub(1) == 1) delete this;
    }
    void incWeak(const void* /*id*/) { mWeak.fetch_add(1); }
    void decWeak(const void* /*id*/) { mWeak.fetch_sub(1); }

private:
    std::atomic<int64_t> mStrong;
    std::atomic<int64_t> mWeak;
};

template <typename T>
class sp {
public:
    sp() : mPtr(nullptr) {}
    explicit sp(T* other) : mPtr(other) {
        if (mPtr) mPtr->incStrong(this);
    }
    sp(const sp<T>& other) : mPtr(other.mPtr) {
        if (mPtr) mPtr->incStrong(this);
    }
    ~sp() {
        if (mPtr) mPtr->decStrong(this);
    }
    sp<T>& operator=(const sp<T>& other) {
        T* bar = other.mPtr;
        if (bar) bar->incStrong(this);
        if (mPtr) mPtr->decStrong(this);
        mPtr = bar;
        return *this;
    }
    sp<T>& operator=(T* other) {
        if (other) other->incStrong(this);
        if (mPtr) mPtr->decStrong(this);
        mPtr = other;
        return *this;
    }
    T* get() const { return mPtr; }
    T* operator->() const { return mPtr; }
    T& operator*() const { return *mPtr; }
    operator T*() const { return mPtr; }
    bool operator==(const sp<T>& o) const { return mPtr == o.mPtr; }
    bool operator!=(const sp<T>& o) const { return mPtr != o.mPtr; }
    operator bool() const { return mPtr != nullptr; }

private:
    T* mPtr;
};

class ISchedAssistExt : public RefBase {
public:
    ~ISchedAssistExt() override = default;

    // Frame-boost (OFB) surface.
    virtual int ofbSetFps(int fps, int window, int64_t param1, int64_t param2) = 0;
    virtual int ofbSetSfMsgTrans(int a, int b, int c, int d) = 0;
    virtual int ofbBoostHint(int a, int b, int c, int d, int e, int f) = 0;
    virtual int ofbEndFrame(int a, int b, int64_t c) = 0;
    virtual int mfbFrameHint(int a, int b) = 0;
    virtual int mfbSetFrameBufferObject(int64_t frameObject) = 0;
    virtual int ofbIsHwuiRenderThread(int tid) = 0;
    virtual int ofbSetTaskTagging(int pid, int tid) = 0;
    virtual int ofbSfFrameMissed(int a, int b) = 0;
    virtual int ofbSfComposeHint(int a, int b, int64_t c, int64_t d, int64_t e) = 0;
    virtual int ofbSetHwuiTaskId(int pid, int tid) = 0;
    virtual int ofbSetRenderThreadId(int tid) = 0;
    virtual int ofbFrameBufferHint(int a, unsigned long b, int c, unsigned long d) = 0;

    // Binder/UI thread UX.
    virtual int binderSetThreadUxFlagByIoctl(int tid, int uxFlag) = 0;
    virtual int ctrlThreadUx(int pid, int tid, int ux) = 0;
    virtual int ctrlKpWindowChanged(int a, int b) = 0;
    virtual int readThreadUx(int pid, int tid) = 0;
    virtual int ctrlAppThreadUx(int pid, int tid, int ux) = 0;
    virtual int readAppThreadUx(int pid, int tid) = 0;
    virtual int getRenderThreadId() = 0;

    // Frame-boost configuration.
    virtual int ofbCfgEnabled(bool enable) = 0;
    virtual int ofbCfgAppFrameParam(int a1, int a2, int a3, int a4, int a5, int a6,
                                    int a7, int a8, int a9, int a10, int a11, int a12,
                                    int a13, int a14, int a15, int a16, int a17) = 0;
    virtual int ofbCfgFrameTask(int a, int b, int c, int d, int e) = 0;

    // Input-method flag.
    virtual int setImFlag(int pid, int flag) = 0;
    virtual int getImFlag(int pid, int dummy) = 0;
    virtual int setImFlagForApp(int pid, int flag) = 0;

    // Audio task state.
    virtual int setAudioStatus(int status) = 0;
    virtual int setAudioTaskBoost(int pid, int tid, bool boost) = 0;
    virtual int setAudioTaskBoostForApp(int pid, int tid, bool boost) = 0;

    // UI/raster info queries.
    virtual int getUIInfo() = 0;
    virtual int getRasterInfo() = 0;

    // Flutter / surface connection.
    virtual int markFlutter() = 0;
    virtual int connectSurface() = 0;
    virtual int disconnectSurface() = 0;

    // App UX tids + binder thread UX + uclamp.
    virtual int getUxAppTids(int* out1, int* out2, int* out3, int* out4) = 0;
    virtual int setBinderThreadUxFlag(int tid, int uxFlag) = 0;
    virtual int setThreadUclamp(int tid, int minUclamp, int maxUclamp) = 0;
    virtual int getThreadUclamp(int tid, int* minUclamp, int* maxUclamp) = 0;

    // Boost lock + notify + DDL.
    virtual int lockBoostHint(bool lock) = 0;
    virtual int ofbNotifyMsg(const int& a, const unsigned long& b, const int& c,
                             const unsigned long& d, const unsigned long& e) = 0;
    virtual int setDDLParams(int a, int b, int c, int d) = 0;
};

// Factory base: polymorphic, no data members (donor alloc is 8 bytes).
// createSchedAssistExt returns a RAW pointer to a process singleton
// (verified in donor disassembly: returned in x0, no sret/sp involved).
// NOTE: no virtual destructor in the base (donor layout: create is slot 0,
// the impl's destructor occupies slots 1,2). Declaring a virtual dtor here
// would shift create to slot 2 and crash SF/JNI callers.
class SchedAssistExtFactory {
public:
    ~SchedAssistExtFactory() = default;
    virtual ISchedAssistExt* createSchedAssistExt() = 0;
    static SchedAssistExtFactory* get();
    static SchedAssistExtFactory* getVendor();
};

}  // namespace android
