/*
 * SPDX-License-Identifier: Apache-2.0
 */

#define LOG_TAG "mtkpower-service.klimt"

#include <aidl/android/hardware/power/BnPower.h>
#include <aidl/android/hardware/power/Mode.h>
#include <android-base/logging.h>
#include <android-base/unique_fd.h>
#include <android/binder_interface_utils.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <pthread.h>
#include <sys/ioctl.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <string>

using aidl::android::hardware::power::BnPower;
using aidl::android::hardware::power::IPower;
using aidl::android::hardware::power::IPowerDelegator;
using aidl::android::hardware::power::Mode;
using ndk::ICInterface;
using ndk::ScopedAStatus;
using ndk::SharedRefBase;

namespace {

// Exact object sizes used by the stock Android 15 vendor.mediatek.hardware.mtkpower-service.mediatek
// binary when constructing Power and MtkPowerService.
constexpr size_t kMtkPowerSize = 0x68;
constexpr size_t kMtkPowerServiceSize = 0x50;
static_assert(sizeof(BnPower) == 0x50,
              "BnPower size mismatch with stock MediaTek Power HAL");

constexpr char kPowerLib[] = "android.hardware.power-service-mediatek.so";
constexpr char kPowerCtorSymbol[] =
        "_ZN4aidl7android8hardware5power4impl8mediatek5PowerC1Ev";

constexpr char kMtkPowerLib[] = "vendor.mediatek.hardware.mtkpower-aidl-impl.so";
constexpr char kMtkPowerLibFallback[] =
        "/vendor/lib64/hw/vendor.mediatek.hardware.mtkpower-aidl-impl.so";
constexpr char kMtkPowerServiceCtorSymbol[] =
        "_ZN4aidl6vendor8mediatek8hardware8mtkpower15MtkPowerServiceC1Ev";
constexpr char kMtkPowerServiceInstance[] =
        "vendor.mediatek.hardware.mtkpower.IMtkPowerService/default";

constexpr char kPowerTimerLib[] = "libpower_timer.so";
constexpr char kCreateTimerThreadSymbol[] = "createTimerThread";

// Dali touch ABI used by xiaomi_touch_dali.ko (matches UdfpsHandler.cpp).
constexpr char kTouchPath[] = "/dev/xiaomi-touch";
constexpr uint16_t kDoubleTapMode = 14;

struct TouchRequest {
    uint8_t touchId;
    uint8_t command;
    uint16_t mode;
    uint16_t count;
    uint16_t reserved;
    int32_t values[256];
};
static_assert(sizeof(TouchRequest) == 0x408);
static_assert(offsetof(TouchRequest, values) == 8);
constexpr unsigned long kSelectTouch = _IOC(_IOC_WRITE, 'T', 3, 0);
constexpr unsigned long kTouchMode = _IOWR('T', 0, TouchRequest);
static_assert(kSelectTouch == 0x40005403);
static_assert(kTouchMode == 0xc4085400);

using PlacementCtorFn = void (*)(void*);
using CreateTimerThreadFn = void (*)(pthread_t*);

void* openLibrary(const char* primary, const char* fallback = nullptr) {
    void* handle = dlopen(primary, RTLD_NOW);
    if (handle == nullptr && fallback != nullptr) {
        handle = dlopen(fallback, RTLD_NOW);
    }
    if (handle == nullptr) {
        LOG(ERROR) << "Failed to dlopen " << primary << ": " << dlerror();
    }
    return handle;
}

class KlimtPower : public IPowerDelegator {
  public:
    explicit KlimtPower(const std::shared_ptr<IPower>& impl)
        : IPowerDelegator(impl), mImpl(impl) {}

    ScopedAStatus setMode(Mode type, bool enabled) override {
        if (type == Mode::DOUBLE_TAP_TO_WAKE) {
            setDoubleTapWake(enabled);
            return ScopedAStatus::ok();
        }
        if (type == Mode::EXPENSIVE_RENDERING) {
            return ScopedAStatus::ok();
        }
        return IPowerDelegator::setMode(type, enabled);
    }

    ScopedAStatus isModeSupported(Mode type, bool* _aidl_return) override {
        if (type == Mode::DOUBLE_TAP_TO_WAKE) {
            *_aidl_return = true;
            return ScopedAStatus::ok();
        }
        if (type == Mode::EXPENSIVE_RENDERING) {
            *_aidl_return = false;
            return ScopedAStatus::ok();
        }
        return IPowerDelegator::isModeSupported(type, _aidl_return);
    }

    binder_status_t dump(int fd, const char** args, uint32_t numArgs) override {
        return mImpl->dump(fd, args, numArgs);
    }

  private:
    void setDoubleTapWake(bool enabled) {
        std::lock_guard<std::mutex> lock(mTouchLock);

        android::base::unique_fd fd(open(kTouchPath, O_RDWR | O_CLOEXEC));
        if (fd < 0) {
            PLOG(ERROR) << "Cannot open " << kTouchPath;
            return;
        }
        if (ioctl(fd.get(), kSelectTouch, 0) < 0) {
            PLOG(ERROR) << "Cannot select the primary touch panel";
            return;
        }

        TouchRequest request{};
        request.touchId = 0;
        request.command = 0;
        request.mode = kDoubleTapMode;
        request.count = 1;
        request.values[0] = enabled ? 1 : 0;

        if (ioctl(fd.get(), kTouchMode, &request) < 0) {
            PLOG(ERROR) << "Cannot set double tap to wake mode to " << enabled;
            return;
        }

        LOG(INFO) << "Set double tap to wake mode to " << (enabled ? 1 : 0);
    }

    std::shared_ptr<IPower> mImpl;
    std::mutex mTouchLock;
};

std::shared_ptr<IPower> createStockPower() {
    void* handle = openLibrary(kPowerLib);
    if (handle == nullptr) {
        return nullptr;
    }

    auto ctor = reinterpret_cast<PlacementCtorFn>(dlsym(handle, kPowerCtorSymbol));
    if (ctor == nullptr) {
        LOG(ERROR) << "Missing symbol " << kPowerCtorSymbol << ": " << dlerror();
        return nullptr;
    }

    void* raw = std::calloc(1, kMtkPowerSize);
    if (raw == nullptr) {
        LOG(ERROR) << "Failed to allocate Power instance";
        return nullptr;
    }

    ctor(raw);
    return static_cast<SharedRefBase*>(raw)->ref<IPower>();
}

std::shared_ptr<ICInterface> createStockMtkPowerService() {
    void* handle = openLibrary(kMtkPowerLib, kMtkPowerLibFallback);
    if (handle == nullptr) {
        return nullptr;
    }

    auto ctor = reinterpret_cast<PlacementCtorFn>(
            dlsym(handle, kMtkPowerServiceCtorSymbol));
    if (ctor == nullptr) {
        LOG(ERROR) << "Missing symbol " << kMtkPowerServiceCtorSymbol << ": " << dlerror();
        return nullptr;
    }

    void* raw = std::calloc(1, kMtkPowerServiceSize);
    if (raw == nullptr) {
        LOG(ERROR) << "Failed to allocate MtkPowerService instance";
        return nullptr;
    }

    ctor(raw);
    return static_cast<SharedRefBase*>(raw)->ref<ICInterface>();
}

void* serviceThreadMain(void*) {
    ABinderProcess_setThreadPoolMaxThreadCount(0);

    std::shared_ptr<IPower> stockPower = createStockPower();
    if (stockPower == nullptr) {
        LOG(FATAL) << "Failed to initialize stock MediaTek Power HAL";
    }

    std::shared_ptr<KlimtPower> power = SharedRefBase::make<KlimtPower>(stockPower);
    const std::string powerInstance = std::string(IPower::descriptor) + "/default";
    binder_status_t status =
            AServiceManager_addService(power->asBinder().get(), powerInstance.c_str());
    if (status != STATUS_OK) {
        LOG(FATAL) << "Failed to register " << powerInstance << ": " << status;
    }
    LOG(INFO) << "Registered " << powerInstance << " with DT2W touch bridge";

    std::shared_ptr<ICInterface> mtkPower = createStockMtkPowerService();
    if (mtkPower == nullptr) {
        LOG(FATAL) << "Failed to initialize stock MediaTek MtkPowerService";
    }

    status = AServiceManager_addService(mtkPower->asBinder().get(), kMtkPowerServiceInstance);
    if (status != STATUS_OK) {
        LOG(FATAL) << "Failed to register " << kMtkPowerServiceInstance << ": " << status;
    }
    LOG(INFO) << "Registered " << kMtkPowerServiceInstance;

    ABinderProcess_joinThreadPool();
    return nullptr;
}

}  // namespace

int main() {
    pthread_t serviceThread{};
    if (pthread_create(&serviceThread, nullptr, serviceThreadMain, nullptr) != 0) {
        PLOG(FATAL) << "Failed to create AIDL service thread";
    }
    pthread_setname_np(serviceThread, "mtkpower_aidl");

    pthread_t timerThread{};
    bool hasTimerThread = false;
    void* timerLib = openLibrary(kPowerTimerLib);
    if (timerLib != nullptr) {
        auto createTimerThread = reinterpret_cast<CreateTimerThreadFn>(
                dlsym(timerLib, kCreateTimerThreadSymbol));
        if (createTimerThread != nullptr) {
            createTimerThread(&timerThread);
            hasTimerThread = true;
        } else {
            LOG(ERROR) << "Missing symbol " << kCreateTimerThreadSymbol << ": " << dlerror();
        }
    }

    pthread_join(serviceThread, nullptr);
    if (hasTimerThread) {
        pthread_join(timerThread, nullptr);
    }
    return 0;
}
