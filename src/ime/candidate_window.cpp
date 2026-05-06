#include "ime/candidate_window.h"

#include <algorithm>
#include <windowsx.h>

namespace {

constexpr wchar_t kClassName[] = L"ShuimeCandidateWindow";

HFONT GetUiFont() {
    static HFONT font = nullptr;
    if (!font) {
        LOGFONTW lf{};
        lf.lfHeight = -18;
        lf.lfWeight = FW_NORMAL;
        lf.lfQuality = CLEARTYPE_QUALITY;
        wcscpy_s(lf.lfFaceName, L"Segoe UI");
        font = CreateFontIndirectW(&lf);
    }
    return font;
}

} // namespace

bool CandidateWindow::Create(HINSTANCE instance) {
    instance_ = instance;
    WNDCLASSW wc{};
    wc.lpfnWndProc = CandidateWindow::WndProc;
    wc.hInstance = instance_;
    wc.lpszClassName = kClassName;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.cbWndExtra = sizeof(void*);

    if (!GetClassInfoW(instance_, kClassName, &wc)) {
        RegisterClassW(&wc);
    }

    hwnd_ = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                            kClassName, L"", WS_POPUP, 0, 0, width_, row_height_ * 2,
                            nullptr, nullptr, instance_, this);
    return hwnd_ != nullptr;
}

void CandidateWindow::Destroy() {
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
}

void CandidateWindow::Hide() {
    visible_ = false;
    if (hwnd_) {
        ShowWindow(hwnd_, SW_HIDE);
    }
}

void CandidateWindow::SetVisible(bool visible) {
    visible_ = visible;
    if (hwnd_) {
        ShowWindow(hwnd_, visible ? SW_SHOWNOACTIVATE : SW_HIDE);
    }
}

void CandidateWindow::Update(const std::wstring& query, const std::vector<std::wstring>& candidates,
                             std::size_t selected_index) {
    query_ = query;
    candidates_ = candidates;
    selected_index_ = std::min(selected_index, candidates_.empty() ? 0 : candidates_.size() - 1);

    if (hwnd_) {
        const int rows = static_cast<int>(std::max<std::size_t>(1, candidates_.size()));
        const int height = row_height_ * (rows + 1);
        SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, width_, height,
                     SWP_NOACTIVATE | SWP_NOMOVE | SWP_SHOWWINDOW);
        InvalidateRect(hwnd_, nullptr, TRUE);
        MoveToCaret();
        SetVisible(true);
    }
}

void CandidateWindow::MoveToCaret() {
    if (!hwnd_) {
        return;
    }

    GUITHREADINFO info{};
    info.cbSize = sizeof(info);
    const HWND foreground = GetForegroundWindow();
    const DWORD thread_id = foreground ? GetWindowThreadProcessId(foreground, nullptr) : 0;
    if (thread_id != 0 && GetGUIThreadInfo(thread_id, &info)) {
        const int x = info.rcCaret.left;
        const int y = info.rcCaret.bottom + 8;
        SetWindowPos(hwnd_, HWND_TOPMOST, x, y, 0, 0,
                     SWP_NOACTIVATE | SWP_NOSIZE | SWP_SHOWWINDOW);
        return;
    }

    POINT pt{};
    GetCursorPos(&pt);
    SetWindowPos(hwnd_, HWND_TOPMOST, pt.x + 8, pt.y + 24, 0, 0,
                 SWP_NOACTIVATE | SWP_NOSIZE | SWP_SHOWWINDOW);
}

RECT CandidateWindow::ItemRect(std::size_t index) const {
    RECT rc{0, static_cast<LONG>((index + 1) * row_height_), width_, static_cast<LONG>((index + 2) * row_height_)};
    return rc;
}

LRESULT CALLBACK CandidateWindow::WndProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    CandidateWindow* self = nullptr;
    if (message == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
        self = static_cast<CandidateWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<CandidateWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (self) {
        return self->HandleMessage(hwnd, message, wparam, lparam);
    }

    return DefWindowProcW(hwnd, message, wparam, lparam);
}

LRESULT CandidateWindow::HandleMessage(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
    case WM_ERASEBKGND:
        return TRUE;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_LBUTTONDOWN: {
        const int y = GET_Y_LPARAM(lparam);
        const std::size_t row = static_cast<std::size_t>(y / row_height_);
        if (row > 0 && row - 1 < candidates_.size()) {
            selected_index_ = row - 1;
            InvalidateRect(hwnd, nullptr, TRUE);
        }
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);
        Paint(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_NCDESTROY:
        hwnd_ = nullptr;
        break;
    default:
        break;
    }

    return DefWindowProcW(hwnd, message, wparam, lparam);
}

void CandidateWindow::Paint(HDC hdc) {
    RECT rc{};
    GetClientRect(hwnd_, &rc);

    const HBRUSH bg = CreateSolidBrush(RGB(28, 28, 30));
    FillRect(hdc, &rc, bg);
    DeleteObject(bg);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(245, 245, 245));
    SelectObject(hdc, GetUiFont());

    RECT header = rc;
    header.bottom = row_height_;
    std::wstring title = query_.empty() ? L" " : query_;
    DrawTextW(hdc, title.c_str(), static_cast<int>(title.size()), &header,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    for (std::size_t i = 0; i < candidates_.size(); ++i) {
        RECT item = ItemRect(i);
        if (i == selected_index_) {
            HBRUSH sel = CreateSolidBrush(RGB(64, 96, 160));
            FillRect(hdc, &item, sel);
            DeleteObject(sel);
        }

        std::wstring line = std::to_wstring(i + 1) + L". " + candidates_[i];
        SetTextColor(hdc, i == selected_index_ ? RGB(255, 255, 255) : RGB(230, 230, 230));
        InflateRect(&item, -8, -4);
        DrawTextW(hdc, line.c_str(), static_cast<int>(line.size()), &item,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
}
