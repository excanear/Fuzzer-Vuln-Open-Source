// gui_ui.h
#ifndef GUI_UI_H
#define GUI_UI_H

#include "ui_base.h"
#include <mutex>
#include <thread>
#include <windows.h>

// Statistics window. It lives entirely in its own thread, because Windows
// delivers a window's messages to the thread that created it.
class GuiUI : public UI
{
public:
    GuiUI();
    ~GuiUI();
    void update_stats(const FuzzStats &stats) override;
    void display() override;

private:
    static const int LINES = 6;

    HWND hwnd_ = NULL;
    HWND labels_[LINES] = {};
    FuzzStats stats_;
    std::mutex mutex_;
    std::thread ui_thread_;

    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
    void create_window();
    void refresh_labels();
};

#endif
