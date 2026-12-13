/* SiporaPDF taskbar jump list. License: GPLv3. */

#include "utils/BaseUtil.h"
#include "utils/ScopedWin.h"
#include "utils/WinUtil.h"
#include "utils/ThreadUtil.h"

#include "SumatraConfig.h"
#include "Translations.h"
#include "AppTools.h"
#include "SiporaJumpListTasks.h"
#include "SiporaJumpList.h"

#include "utils/Log.h"

// PKEY_Title, spelled out so that propsys.lib is not needed
static const PROPERTYKEY kPropTitle = {{0xF29F85E0, 0x4FF9, 0x1068, {0xAB, 0x91, 0x08, 0x00, 0x2B, 0x27, 0xB3, 0xD9}},
                                       2};

struct JumpListData {
    LONG request = 0;
    WCHAR* exePath = nullptr;
    WCHAR* args[kJumpListTaskCount]{};
    WCHAR* titles[kJumpListTaskCount]{};
};

// updates run one at a time, and only the latest request is written
static SRWLOCK gJumpListLock = SRWLOCK_INIT;
static volatile LONG gJumpListLastRequest = 0;

static void FreeJumpListData(JumpListData* d) {
    str::Free(d->exePath);
    for (int i = 0; i < kJumpListTaskCount; i++) {
        str::Free(d->args[i]);
        str::Free(d->titles[i]);
    }
    delete d;
}

static const char* JumpListTaskTitleTemp(JumpListTask task) {
    if (task == JumpListTask::OpenFile) {
        return _TRA("Open file...");
    }
    return StripAccessKeyTemp(_TRA("New &window"));
}

// a shortcut to the executable with the given arguments, the executable's icon and a title
static IShellLinkW* NewTaskLink(const WCHAR* exePath, const WCHAR* args, const WCHAR* title) {
    ScopedComPtr<IShellLinkW> link;
    if (!link.Create(CLSID_ShellLink)) {
        return nullptr;
    }
    if (FAILED(link->SetPath(exePath)) || FAILED(link->SetArguments(args)) ||
        FAILED(link->SetIconLocation(exePath, 0))) {
        return nullptr;
    }
    ScopedComQIPtr<IPropertyStore> props(link);
    if (!props) {
        return nullptr;
    }
    PROPVARIANT pv{};
    pv.vt = VT_LPWSTR;
    pv.pwszVal = (WCHAR*)title;
    if (FAILED(props->SetValue(kPropTitle, pv)) || FAILED(props->Commit())) {
        return nullptr;
    }
    IShellLinkW* res = link.Get();
    res->AddRef();
    return res;
}

static HRESULT WriteJumpList(JumpListData* d) {
    ScopedComPtr<ICustomDestinationList> list;
    if (!list.Create(CLSID_DestinationList)) {
        return E_FAIL;
    }
    HRESULT hr = list->SetAppID(kAppUserModelId);
    if (FAILED(hr)) {
        return hr;
    }
    UINT minSlots = 0;
    ScopedComPtr<IObjectArray> removed;
    hr = list->BeginList(&minSlots, IID_PPV_ARGS(&removed));
    if (FAILED(hr)) {
        return hr;
    }
    // `removed` lists destinations the user removed from custom categories. There are none: the list only has the
    // tasks, which cannot be removed, and the Recent category, whose removals Windows applies itself.
    UINT nRemoved = 0;
    if (removed) {
        removed->GetCount(&nRemoved);
    }

    // Windows' own Recent list; this fails when recent items are turned off in Windows' settings, which only leaves
    // the category out
    HRESULT hrRecent = list->AppendKnownCategory(KDC_RECENT);

    ScopedComPtr<IObjectCollection> tasks;
    if (!tasks.Create(CLSID_EnumerableObjectCollection)) {
        list->AbortList();
        return E_FAIL;
    }
    for (int i = 0; i < kJumpListTaskCount; i++) {
        IShellLinkW* link = NewTaskLink(d->exePath, d->args[i], d->titles[i]);
        if (!link) {
            list->AbortList();
            return E_FAIL;
        }
        hr = tasks->AddObject(link);
        link->Release();
        if (FAILED(hr)) {
            list->AbortList();
            return hr;
        }
    }
    ScopedComQIPtr<IObjectArray> taskArray(tasks);
    hr = taskArray ? list->AddUserTasks(taskArray) : E_FAIL;
    if (FAILED(hr)) {
        list->AbortList();
        return hr;
    }
    hr = list->CommitList();
    logf("WriteJumpList: recent: 0x%x, removed: %d, commit: 0x%x\n", (uint)hrRecent, (int)nRemoved, (uint)hr);
    return hr;
}

static void UpdateJumpListThread(JumpListData* d) {
    ScopedCom com;
    AcquireSRWLockExclusive(&gJumpListLock);
    if (d->request == gJumpListLastRequest) {
        HRESULT hr = WriteJumpList(d);
        if (FAILED(hr)) {
            logf("UpdateJumpList: failed with 0x%x\n", (uint)hr);
        }
    }
    ReleaseSRWLockExclusive(&gJumpListLock);
    FreeJumpListData(d);
}

void UpdateJumpList() {
    if (!HasBeenInstalled()) {
        return;
    }
    auto d = new JumpListData();
    d->request = InterlockedIncrement(&gJumpListLastRequest);
    d->exePath = ToWStr(GetSelfExePathTemp());
    for (int i = 0; i < kJumpListTaskCount; i++) {
        JumpListTask task = (JumpListTask)i;
        d->args[i] = ToWStr(JumpListTaskArgs(task));
        d->titles[i] = ToWStr(JumpListTaskTitleTemp(task));
    }
    auto fn = MkFunc0<JumpListData>(UpdateJumpListThread, d);
    RunAsync(fn, "JumpListThread");
}

void DeleteJumpList() {
    ScopedComPtr<ICustomDestinationList> list;
    if (!list.Create(CLSID_DestinationList)) {
        return;
    }
    HRESULT hr = list->DeleteList(kAppUserModelId);
    logf("DeleteJumpList: 0x%x\n", (uint)hr);
}
