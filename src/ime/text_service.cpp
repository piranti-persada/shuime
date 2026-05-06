#include "ime/text_service.h"

#include "engine/pinyin.h"
#include "engine/unicode.h"

#include <algorithm>
#include <filesystem>
#include <cwctype>

#include <windows.h>

namespace {

bool HasCtrlAlt() {
    return (GetKeyState(VK_CONTROL) & 0x8000) != 0 || (GetKeyState(VK_MENU) & 0x8000) != 0;
}

std::wstring ModuleDir() {
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(g_module_instance, path, MAX_PATH);
    std::filesystem::path p(path);
    return p.parent_path().wstring();
}

bool StartsWithInsensitive(const std::wstring& value, const std::wstring& prefix) {
    if (value.size() < prefix.size()) {
        return false;
    }
    for (std::size_t i = 0; i < prefix.size(); ++i) {
        if (towlower(value[i]) != towlower(prefix[i])) {
            return false;
        }
    }
    return true;
}

} // namespace

TextService::CommitEditSession::CommitEditSession(TextService* owner, ITfContext* context, std::wstring text)
    : owner_(owner), context_(context), text_(std::move(text)) {
    if (context_) {
        context_->AddRef();
    }
}

TextService::CommitEditSession::~CommitEditSession() {
    if (context_) {
        context_->Release();
        context_ = nullptr;
    }
}

HRESULT STDMETHODCALLTYPE TextService::CommitEditSession::QueryInterface(REFIID riid, void** ppvObject) {
    if (!ppvObject) {
        return E_POINTER;
    }
    *ppvObject = nullptr;
    if (riid == IID_IUnknown || riid == IID_ITfEditSession) {
        *ppvObject = static_cast<ITfEditSession*>(this);
        AddRef();
        return S_OK;
    }
    return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE TextService::CommitEditSession::AddRef() {
    return ++ref_count_;
}

ULONG STDMETHODCALLTYPE TextService::CommitEditSession::Release() {
    const ULONG value = --ref_count_;
    if (value == 0) {
        delete this;
    }
    return value;
}

HRESULT STDMETHODCALLTYPE TextService::CommitEditSession::DoEditSession(TfEditCookie ec) {
    if (!owner_ || !context_) {
        return E_FAIL;
    }

    ITfInsertAtSelection* inserter = nullptr;
    HRESULT hr = context_->QueryInterface(IID_ITfInsertAtSelection, reinterpret_cast<void**>(&inserter));
    if (FAILED(hr) || !inserter) {
        return E_FAIL;
    }

    ITfRange* range = nullptr;
    hr = inserter->InsertTextAtSelection(ec, 0, text_.c_str(), static_cast<LONG>(text_.size()), &range);
    if (range) {
        range->Release();
    }
    inserter->Release();
    return hr;
}

TextService::TextService() {
    InterlockedIncrement(&g_dll_ref_count);
    candidate_window_.Create(g_module_instance);
}

TextService::~TextService() {
 	Deactivate();
    candidate_window_.Destroy();
    InterlockedDecrement(&g_dll_ref_count);
}

HRESULT STDMETHODCALLTYPE TextService::QueryInterface(REFIID riid, void** ppvObject) {
    if (!ppvObject) {
        return E_POINTER;
    }

    *ppvObject = nullptr;
    if (riid == IID_IUnknown || riid == IID_ITfTextInputProcessor || riid == IID_ITfTextInputProcessorEx) {
        *ppvObject = static_cast<ITfTextInputProcessorEx*>(this);
    } else if (riid == IID_ITfKeyEventSink) {
        *ppvObject = static_cast<ITfKeyEventSink*>(this);
    } else {
        return E_NOINTERFACE;
    }

    AddRef();
    return S_OK;
}

ULONG STDMETHODCALLTYPE TextService::AddRef() {
    return ++ref_count_;
}

ULONG STDMETHODCALLTYPE TextService::Release() {
    const ULONG value = --ref_count_;
    if (value == 0) {
        delete this;
    }
    return value;
}

HRESULT STDMETHODCALLTYPE TextService::Activate(ITfThreadMgr* ptim, TfClientId tid) {
    return ActivateEx(ptim, tid, 0);
}

HRESULT STDMETHODCALLTYPE TextService::ActivateEx(ITfThreadMgr* ptim, TfClientId tid, DWORD) {
    if (activated_) {
        return S_OK;
    }

    if (!ptim) {
        return E_INVALIDARG;
    }

    thread_mgr_ = ptim;
    if (thread_mgr_) {
        thread_mgr_->AddRef();
    }
    client_id_ = tid;

    ITfKeystrokeMgr* key_mgr = nullptr;
    HRESULT hr = thread_mgr_->QueryInterface(IID_ITfKeystrokeMgr, reinterpret_cast<void**>(&key_mgr));
    if (FAILED(hr) || !key_mgr) {
        thread_mgr_->Release();
        thread_mgr_ = nullptr;
        return E_FAIL;
    }

    hr = key_mgr->AdviseKeyEventSink(client_id_, this, TRUE);
    key_mgr->Release();
    if (FAILED(hr)) {
        thread_mgr_->Release();
        thread_mgr_ = nullptr;
        return hr;
    }

    const std::wstring dictionary_path = GetDictionaryPath();
    std::wstring error;
    dictionary_.LoadFromFile(dictionary_path, &error);

    activated_ = true;
    ResetState();
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TextService::Deactivate() {
    if (!activated_) {
        return S_OK;
    }

    ITfKeystrokeMgr* key_mgr = nullptr;
    if (thread_mgr_ && SUCCEEDED(thread_mgr_->QueryInterface(IID_ITfKeystrokeMgr, reinterpret_cast<void**>(&key_mgr))) && key_mgr) {
        key_mgr->UnadviseKeyEventSink(client_id_);
        key_mgr->Release();
    }

    HidePopup();
    ResetState();

    if (thread_mgr_) {
        thread_mgr_->Release();
        thread_mgr_ = nullptr;
    }

    activated_ = false;
    client_id_ = 0;
    key_sink_cookie_ = TF_INVALID_COOKIE;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TextService::OnSetFocus(BOOL fForeground) {
    if (!fForeground) {
        HidePopup();
    }
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TextService::OnTestKeyDown(ITfContext* pic, WPARAM wParam, LPARAM, BOOL* pfEaten) {
    if (!pfEaten) {
        return E_POINTER;
    }
    *pfEaten = FALSE;
    if (!activated_ || HasCtrlAlt()) {
        return S_OK;
    }

    const wchar_t ch = VirtualKeyToChar(wParam);
    if (composition_.empty()) {
        if (IsPinyinBufferChar(ch)) {
            *pfEaten = TRUE;
        }
        return S_OK;
    }

    if (IsPinyinBufferChar(ch) || IsPinyinCommitKey(ch) || ch == L'\b' || (ch >= L'1' && ch <= L'9') ||
        ch == L'\x1b') {
        *pfEaten = TRUE;
    }
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TextService::OnTestKeyUp(ITfContext*, WPARAM, LPARAM, BOOL* pfEaten) {
    if (pfEaten) {
        *pfEaten = FALSE;
    }
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TextService::OnKeyDown(ITfContext* pic, WPARAM wParam, LPARAM, BOOL* pfEaten) {
    if (!pfEaten) {
        return E_POINTER;
    }
    *pfEaten = FALSE;

    if (!activated_ || HasCtrlAlt()) {
        return S_OK;
    }

    if (HandleCommandKey(wParam, pic, pfEaten)) {
        return S_OK;
    }

    if (HandlePinyinKey(wParam, pic, pfEaten)) {
        return S_OK;
    }

    return S_OK;
}

HRESULT STDMETHODCALLTYPE TextService::OnKeyUp(ITfContext*, WPARAM, LPARAM, BOOL* pfEaten) {
    if (pfEaten) {
        *pfEaten = FALSE;
    }
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TextService::OnPreservedKey(ITfContext*, REFGUID, BOOL* pfEaten) {
    if (pfEaten) {
        *pfEaten = FALSE;
    }
    return S_OK;
}

void TextService::ResetState() {
    composition_.clear();
    candidates_.clear();
    selected_index_ = 0;
}

bool TextService::HandlePinyinKey(WPARAM wParam, ITfContext* context, BOOL* pfEaten) {
    const wchar_t ch = VirtualKeyToChar(wParam);
    if (!ch) {
        return false;
    }

    if (ch == L'\x1b') {
        ResetState();
        HidePopup();
        *pfEaten = TRUE;
        return true;
    }

    if (ch == L'\b') {
        if (!composition_.empty()) {
            composition_.pop_back();
            RefreshCandidates();
            *pfEaten = TRUE;
            return true;
        }
        return false;
    }

    if (IsPinyinBufferChar(ch)) {
        composition_.push_back(static_cast<wchar_t>(towlower(ch)));
        RefreshCandidates();
        *pfEaten = TRUE;
        return true;
    }

    return false;
}

bool TextService::HandleCommandKey(WPARAM wParam, ITfContext* context, BOOL* pfEaten) {
    const wchar_t ch = VirtualKeyToChar(wParam);
    if (composition_.empty()) {
        return false;
    }

    if ((ch >= L'1' && ch <= L'9') || (wParam >= VK_NUMPAD1 && wParam <= VK_NUMPAD9)) {
        const std::size_t index = (ch >= L'1' && ch <= L'9')
                                      ? static_cast<std::size_t>(ch - L'1')
                                      : static_cast<std::size_t>(wParam - VK_NUMPAD1);
        CommitSelection(index, context);
        *pfEaten = TRUE;
        return true;
    }

    if (ch == L' ' || ch == L'\r' || ch == L'\n') {
        if (!candidates_.empty()) {
            CommitSelection(selected_index_, context);
        } else {
            CommitQueryAsText(context);
        }
        *pfEaten = TRUE;
        return true;
    }

    if (wParam == VK_LEFT) {
        if (!candidates_.empty()) {
            selected_index_ = (selected_index_ == 0) ? candidates_.size() - 1 : selected_index_ - 1;
            RefreshCandidates();
            *pfEaten = TRUE;
            return true;
        }
    }

    if (wParam == VK_RIGHT || wParam == VK_DOWN) {
        if (!candidates_.empty()) {
            selected_index_ = (selected_index_ + 1) % candidates_.size();
            RefreshCandidates();
            *pfEaten = TRUE;
            return true;
        }
    }

    if (wParam == VK_UP) {
        if (!candidates_.empty()) {
            selected_index_ = (selected_index_ == 0) ? candidates_.size() - 1 : selected_index_ - 1;
            RefreshCandidates();
            *pfEaten = TRUE;
            return true;
        }
    }

    return false;
}

void TextService::RefreshCandidates() {
    const std::string normalized = NormalizePinyinKey(composition_);
    candidates_ = dictionary_.Lookup(normalized, 9);
    if (selected_index_ >= candidates_.size()) {
        selected_index_ = 0;
    }

    if (composition_.empty()) {
        HidePopup();
        return;
    }

    std::vector<std::wstring> display = candidates_;
    if (display.empty()) {
        display.push_back(composition_);
    }
    candidate_window_.Update(composition_, display, selected_index_);
}

void TextService::CommitSelection(std::size_t index, ITfContext* context) {
    if (!context) {
        return;
    }

    std::wstring text;
    if (!candidates_.empty()) {
        if (index >= candidates_.size()) {
            index = selected_index_;
        }
        text = candidates_[index];
    } else {
        text = composition_;
    }

    CommitEditSession* session = new CommitEditSession(this, context, text);
    HRESULT hr = context->RequestEditSession(client_id_, session, TF_ES_SYNC | TF_ES_READWRITE, nullptr);
    session->Release();

    if (SUCCEEDED(hr)) {
        ResetState();
        HidePopup();
    }
}

void TextService::CommitQueryAsText(ITfContext* context) {
    if (!context || composition_.empty()) {
        return;
    }

    CommitEditSession* session = new CommitEditSession(this, context, composition_);
    HRESULT hr = context->RequestEditSession(client_id_, session, TF_ES_SYNC | TF_ES_READWRITE, nullptr);
    session->Release();

    if (SUCCEEDED(hr)) {
        ResetState();
        HidePopup();
    }
}

std::wstring TextService::BestCandidate() const {
    if (!candidates_.empty()) {
        return candidates_[selected_index_];
    }
    return composition_;
}

std::wstring TextService::CandidateText(std::size_t index) const {
    if (index >= candidates_.size()) {
        return {};
    }
    return candidates_[index];
}

std::wstring TextService::GetDictionaryPath() const {
    const std::wstring dir = ModuleDir();
    const std::filesystem::path path = std::filesystem::path(dir) / L"data" / L"cedict_1_0_ts_utf-8_mdbg.txt";
    return path.wstring();
}

bool TextService::IsModifierDown() const {
    return HasCtrlAlt();
}

void TextService::ShowPopup() {
    if (!composition_.empty()) {
        candidate_window_.SetVisible(true);
    }
}

void TextService::HidePopup() {
    candidate_window_.Hide();
}

TextServiceFactory::TextServiceFactory() {
    InterlockedIncrement(&g_dll_ref_count);
}

TextServiceFactory::~TextServiceFactory() {
    InterlockedDecrement(&g_dll_ref_count);
}

HRESULT STDMETHODCALLTYPE TextServiceFactory::QueryInterface(REFIID riid, void** ppvObject) {
    if (!ppvObject) {
        return E_POINTER;
    }

    *ppvObject = nullptr;
    if (riid == IID_IUnknown || riid == IID_IClassFactory) {
        *ppvObject = static_cast<IClassFactory*>(this);
        AddRef();
        return S_OK;
    }
    return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE TextServiceFactory::AddRef() {
    return ++ref_count_;
}

ULONG STDMETHODCALLTYPE TextServiceFactory::Release() {
    const ULONG value = --ref_count_;
    if (value == 0) {
        delete this;
    }
    return value;
}

HRESULT STDMETHODCALLTYPE TextServiceFactory::CreateInstance(IUnknown* outer, REFIID riid, void** ppvObject) {
    if (outer) {
        return CLASS_E_NOAGGREGATION;
    }

    auto* service = new TextService();
    service->SetModuleInstance(g_module_instance);
    HRESULT hr = service->QueryInterface(riid, ppvObject);
    service->Release();
    return hr;
}

HRESULT STDMETHODCALLTYPE TextServiceFactory::LockServer(BOOL lock) {
    if (lock) {
        InterlockedIncrement(&g_dll_ref_count);
    } else {
        InterlockedDecrement(&g_dll_ref_count);
    }
    return S_OK;
}
