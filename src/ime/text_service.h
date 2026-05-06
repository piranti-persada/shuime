#pragma once

#include "common/guids.h"
#include "engine/dictionary.h"
#include "ime/candidate_window.h"

#include <atomic>
#include <string>
#include <vector>

#include <msctf.h>

class TextService : public ITfTextInputProcessorEx, public ITfKeyEventSink {
public:
    TextService();
    ~TextService() override;

    // IUnknown
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override;
    ULONG STDMETHODCALLTYPE AddRef() override;
    ULONG STDMETHODCALLTYPE Release() override;

    // ITfTextInputProcessor
    HRESULT STDMETHODCALLTYPE Activate(ITfThreadMgr* ptim, TfClientId tid) override;
    HRESULT STDMETHODCALLTYPE Deactivate() override;

    // ITfTextInputProcessorEx
    HRESULT STDMETHODCALLTYPE ActivateEx(ITfThreadMgr* ptim, TfClientId tid, DWORD dwFlags) override;

    // ITfKeyEventSink
    HRESULT STDMETHODCALLTYPE OnSetFocus(BOOL fForeground) override;
    HRESULT STDMETHODCALLTYPE OnTestKeyDown(ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) override;
    HRESULT STDMETHODCALLTYPE OnTestKeyUp(ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) override;
    HRESULT STDMETHODCALLTYPE OnKeyDown(ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) override;
    HRESULT STDMETHODCALLTYPE OnKeyUp(ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) override;
    HRESULT STDMETHODCALLTYPE OnPreservedKey(ITfContext* pic, REFGUID rguid, BOOL* pfEaten) override;

    void SetModuleInstance(HINSTANCE instance) { instance_ = instance; }

private:
    struct CommitEditSession : public ITfEditSession {
        CommitEditSession(TextService* owner, ITfContext* context, std::wstring text);
        ~CommitEditSession() override;
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override;
        ULONG STDMETHODCALLTYPE AddRef() override;
        ULONG STDMETHODCALLTYPE Release() override;
        HRESULT STDMETHODCALLTYPE DoEditSession(TfEditCookie ec) override;

        TextService* owner_ = nullptr;
        ITfContext* context_ = nullptr;
        std::wstring text_;
        std::atomic<ULONG> ref_count_{1};
    };

    struct CursorRect {
        LONG x = 0;
        LONG y = 0;
    };

    bool IsActive() const { return activated_; }
    void ResetState();
    bool HandlePinyinKey(WPARAM wParam, ITfContext* context, BOOL* pfEaten);
    bool HandleCommandKey(WPARAM wParam, ITfContext* context, BOOL* pfEaten);
    void RefreshCandidates();
    void CommitSelection(std::size_t index, ITfContext* context);
    void CommitQueryAsText(ITfContext* context);
    std::wstring BestCandidate() const;
    std::wstring CandidateText(std::size_t index) const;
    std::wstring GetDictionaryPath() const;
    bool IsModifierDown() const;
    void ShowPopup();
    void HidePopup();

    std::atomic<ULONG> ref_count_{1};
    ITfThreadMgr* thread_mgr_ = nullptr;
    TfClientId client_id_ = 0;
    DWORD key_sink_cookie_ = TF_INVALID_COOKIE;
    bool activated_ = false;

    std::wstring composition_;
    std::vector<std::wstring> candidates_;
    std::size_t selected_index_ = 0;

    HINSTANCE instance_ = nullptr;
    CandidateWindow candidate_window_;
    CedictDictionary dictionary_;
};

class TextServiceFactory : public IClassFactory {
public:
    TextServiceFactory();
    ~TextServiceFactory() override;

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override;
    ULONG STDMETHODCALLTYPE AddRef() override;
    ULONG STDMETHODCALLTYPE Release() override;
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* outer, REFIID riid, void** ppvObject) override;
    HRESULT STDMETHODCALLTYPE LockServer(BOOL lock) override;

private:
    std::atomic<ULONG> ref_count_{1};
};

extern volatile long g_dll_ref_count;
extern HINSTANCE g_module_instance;
