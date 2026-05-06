#pragma once

#include <string>
#include <vector>

#include <windows.h>

class CandidateWindow {
public:
    bool Create(HINSTANCE instance);
    void Destroy();
    void Hide();
    void Update(const std::wstring& query, const std::vector<std::wstring>& candidates, std::size_t selected_index);
    void MoveToCaret();
    void SetVisible(bool visible);
    bool IsVisible() const { return visible_; }
    HWND Hwnd() const { return hwnd_; }

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
    LRESULT HandleMessage(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
    void Paint(HDC hdc);
    RECT ItemRect(std::size_t index) const;

    HWND hwnd_ = nullptr;
    HINSTANCE instance_ = nullptr;
    bool visible_ = false;
    std::wstring query_;
    std::vector<std::wstring> candidates_;
    std::size_t selected_index_ = 0;
    int row_height_ = 28;
    int width_ = 360;
};

