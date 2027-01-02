#include "StoreCopy.h"

#include <QLoggingCategory>
#include <QtEnvironmentVariables>

#ifdef Q_OS_WIN
#include <windows.h>
#include <appmodel.h>
#include <asyncinfo.h>
#include <inspectable.h>
#include <roapi.h>
#include <winstring.h>

#include <thread>
#endif

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

#ifdef Q_OS_WIN
namespace {
// The name in mobile/windows/store/AppxManifest.xml.in.
constexpr wchar_t kTaskId[] = L"OksaSDRAlert";
constexpr wchar_t kTaskClass[] = L"Windows.ApplicationModel.StartupTask";
constexpr int kWaitMs = 3000;

// Windows.ApplicationModel.StartupTask as windows.applicationmodel.h has it,
// in Microsoft's order, written out: every other compiler's headers lack it,
// and C++/WinRT would be a large thing to bring in for two calls.
constexpr IID kStaticsId = {0xee5b60bd, 0xa148, 0x41a7, {0xb2, 0x6e, 0xe8, 0xb8, 0x8a, 0x1e, 0x62, 0xf8}};
constexpr IID kAsyncInfoId = {0x00000036, 0x0000, 0x0000, {0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

enum TaskState : int { Disabled = 0, DisabledByUser = 1, Enabled = 2, DisabledByPolicy = 3, EnabledByPolicy = 4 };

template <typename Result>
struct Operation : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE put_Completed(IUnknown* handler) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Completed(IUnknown** handler) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetResults(Result* result) = 0;
};
struct StartupTask : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE RequestEnableAsync(Operation<TaskState>** operation) = 0;
    virtual HRESULT STDMETHODCALLTYPE Disable() = 0;
    virtual HRESULT STDMETHODCALLTYPE get_State(TaskState* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_TaskId(HSTRING* value) = 0;
};
struct StartupTaskStatics : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE GetForCurrentPackageAsync(IUnknown** operation) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetAsync(HSTRING taskId, Operation<StartupTask*>** operation) = 0;
};

template <typename Result>
HRESULT finish(Operation<Result>* operation, Result* result)
{
    IAsyncInfo* info = nullptr;
    HRESULT hr = operation->QueryInterface(kAsyncInfoId, reinterpret_cast<void**>(&info));
    if (FAILED(hr)) {
        return hr;
    }
    AsyncStatus status = AsyncStatus::Started;
    for (int waited = 0; SUCCEEDED(hr = info->get_Status(&status)) && status == AsyncStatus::Started; waited += 5) {
        if (waited >= kWaitMs) {
            hr = HRESULT_FROM_WIN32(ERROR_TIMEOUT);
            break;
        }
        Sleep(5);
    }
    info->Release();
    // An operation that failed says why in its own result.
    return FAILED(hr) ? hr : operation->GetResults(result);
}

HRESULT setTask(bool on, TaskState* state)
{
    HSTRING_HEADER header;
    HSTRING text = nullptr;
    HRESULT hr = WindowsCreateStringReference(kTaskClass, ARRAYSIZE(kTaskClass) - 1, &header, &text);
    StartupTaskStatics* statics = nullptr;
    if (SUCCEEDED(hr)) {
        hr = RoGetActivationFactory(text, kStaticsId, reinterpret_cast<void**>(&statics));
    }
    if (FAILED(hr)) {
        return hr;
    }
    StartupTask* task = nullptr;
    Operation<StartupTask*>* found = nullptr;
    hr = WindowsCreateStringReference(kTaskId, ARRAYSIZE(kTaskId) - 1, &header, &text);
    if (SUCCEEDED(hr) && SUCCEEDED(hr = statics->GetAsync(text, &found))) {
        hr = finish(found, &task);
        found->Release();
    }
    statics->Release();
    if (FAILED(hr) || !task) {
        return FAILED(hr) ? hr : E_POINTER;
    }
    hr = task->get_State(state);
    if (SUCCEEDED(hr) && on && *state == Disabled) {
        Operation<TaskState>* asked = nullptr;
        hr = task->RequestEnableAsync(&asked);
        if (SUCCEEDED(hr)) {
            hr = finish(asked, state);
            asked->Release();
        }
    } else if (SUCCEEDED(hr) && !on && *state == Enabled) {
        hr = task->Disable();
        if (SUCCEEDED(hr)) {
            hr = task->get_State(state);
        }
    }
    task->Release();
    return hr;
}
} // namespace
#endif

bool storeCopy()
{
    static const bool store = [] {
#ifdef Q_OS_WIN
        UINT32 length = 0;
        if (GetCurrentPackageFullName(&length, nullptr) != APPMODEL_ERROR_NO_PACKAGE) {
            return true;
        }
#endif
        return qEnvironmentVariableIntValue("OKSASDR_FROM_STORE") == 1;
    }();
    return store;
}

QString storePage()
{
    return storeCopy() ? QStringLiteral("ms-windows-store://pdp/?productid=9N8DQQSZ952B") : QString();
}

void storeStartAtSignIn(bool on)
{
#ifdef Q_OS_WIN
    // The rules are written again at every change of theirs; the task is
    // asked once for each answer.
    static int asked = -1;
    if (asked == int(on)) {
        return;
    }
    asked = int(on);
    // A thread of its own: the calls wait for an answer, which the window's
    // thread takes only through its message loop.
    HRESULT hr = S_OK;
    TaskState state = Disabled;
    std::thread([&] {
        const HRESULT started = RoInitialize(RO_INIT_MULTITHREADED);
        hr = setTask(on, &state);
        if (SUCCEEDED(started)) {
            RoUninitialize();
        }
    }).join();
    if (FAILED(hr)) {
        qCWarning(lcMobile).noquote() << "alert watch: the start at the sign-in was not set:" << QString::number(quint32(hr), 16);
        return;
    }
    static const char* const names[] = {"off", "off in Windows' own settings", "on", "off by the computer's administrator",
                                        "on by the computer's administrator"};
    qCInfo(lcMobile) << "alert watch: the start at the sign-in is"
                     << (state >= Disabled && state <= EnabledByPolicy ? names[state] : "unknown");
#else
    Q_UNUSED(on);
#endif
}

} // namespace AetherSDR::mobile
