// gui_ui.cpp
#include "gui_ui.h"
#include <future>
#include <string>

static const UINT WM_APP_REFRESH = WM_APP + 1;
static const UINT WM_APP_QUIT = WM_APP + 2;

GuiUI::GuiUI()
{
    std::promise<void> ready;
    ui_thread_ = std::thread([this, &ready]()
                             {
        create_window();
        ready.set_value();
        MSG msg;
        while (hwnd_ && GetMessage(&msg, NULL, 0, 0) > 0)
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        } });
    ready.get_future().wait();
}

GuiUI::~GuiUI()
{
    if (hwnd_)
        PostMessage(hwnd_, WM_APP_QUIT, 0, 0);
    ui_thread_.join();
}

void GuiUI::update_stats(const FuzzStats &stats)
{
    std::lock_guard<std::mutex> lock(mutex_);
    stats_ = stats;
}

void GuiUI::display()
{
    if (hwnd_)
        PostMessage(hwnd_, WM_APP_REFRESH, 0, 0);
}

void GuiUI::create_window()
{
    WNDCLASSA wc = {};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = "FuzzerGUI";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    RegisterClassA(&wc);

    hwnd_ = CreateWindowA("FuzzerGUI", "Fuzzer Stats", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                          400, 220, NULL, NULL, wc.hInstance, this);
    if (!hwnd_)
        return;
    for (int i = 0; i < LINES; ++i)
        labels_[i] = CreateWindowA("STATIC", "", WS_VISIBLE | WS_CHILD, 10, 10 + 25 * i, 360, 20,
                                   hwnd_, NULL, wc.hInstance, NULL);
    refresh_labels();
    ShowWindow(hwnd_, SW_SHOW);
}

void GuiUI::refresh_labels()
{
    FuzzStats s;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        s = stats_;
    }
    const std::string lines[LINES] = {
        "Execs/sec: " + std::to_string(s.execs_per_sec), "Total: " + std::to_string(s.total_execs),
        "Coverage: " + std::to_string(s.coverage),       "Crashes: " + std::to_string(s.crashes),
        "Hangs: " + std::to_string(s.hangs),             "Corpus: " + std::to_string(s.corpus_size)};
    for (int i = 0; i < LINES; ++i)
        SetWindowTextA(labels_[i], lines[i].c_str());
}

LRESULT CALLBACK GuiUI::WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (uMsg == WM_NCCREATE)
        SetWindowLongPtr(hwnd, GWLP_USERDATA,
                         reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCT *>(lParam)->lpCreateParams));
    GuiUI *self = reinterpret_cast<GuiUI *>(GetWindowLongPtr(hwnd, GWLP_USERDATA));

    switch (uMsg)
    {
    case WM_APP_REFRESH:
        if (self)
            self->refresh_labels();
        return 0;
    case WM_APP_QUIT:
        DestroyWindow(hwnd);
        return 0;
    case WM_CLOSE: // Closing the statistics does not stop the fuzzing
        ShowWindow(hwnd, SW_MINIMIZE);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}
