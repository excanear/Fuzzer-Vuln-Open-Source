// main_gui.cpp
#include "engine/fuzzer_engine.h"
#include <windows.h> // Before the headers below, which depend on it

#include <commctrl.h>
#include <commdlg.h>
#include <filesystem>
#include <memory>
#include <shlobj.h>
#include <string>
#include <thread>

#define ID_TARGET_EDIT 101
#define ID_CORPUS_EDIT 102
#define ID_TIMEOUT_EDIT 103
#define ID_DRY_RUN_CHECK 104
#define ID_BROWSE_TARGET 105
#define ID_BROWSE_CORPUS 106
#define ID_START 107
#define ID_STOP 108

// Posted by the fuzzing thread when it ends, for any reason
static const UINT WM_APP_FINISHED = WM_APP + 1;

static HWND hTargetEdit, hCorpusEdit, hTimeoutEdit, hDryRunCheck, hStartBtn, hStopBtn, hStatus;
static FuzzerConfig base_config;
static std::unique_ptr<FuzzerEngine> engine;
static std::thread fuzz_thread;
static std::string fuzz_error;

static std::string get_text(HWND control)
{
    char text[1024];
    GetWindowTextA(control, text, sizeof(text));
    return text;
}

static void browse_target(HWND hwnd)
{
    char file[MAX_PATH] = {};
    OPENFILENAMEA ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFile = file;
    ofn.nMaxFile = sizeof(file);
    ofn.lpstrFilter = "Executables\0*.exe\0All\0*.*\0";
    ofn.nFilterIndex = 1;
    // Without NOCHANGEDIR, the dialog changes what relative paths mean
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameA(&ofn))
        SetWindowTextA(hTargetEdit, file);
}

static void browse_corpus(HWND hwnd)
{
    BROWSEINFOA bi = {};
    bi.hwndOwner = hwnd;
    bi.lpszTitle = "Select Corpus Directory";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    LPITEMIDLIST pidl = SHBrowseForFolderA(&bi);
    if (!pidl)
        return;
    char path[MAX_PATH];
    if (SHGetPathFromIDListA(pidl, path))
        SetWindowTextA(hCorpusEdit, path);
    CoTaskMemFree(pidl);
}

static void start_fuzzing(HWND hwnd)
{
    if (engine)
        return;
    try
    {
        FuzzerConfig config = base_config;
        config.target = get_text(hTargetEdit);
        config.corpus_dir = get_text(hCorpusEdit);
        config.timeout_ms = static_cast<int>(parse_number("Timeout", get_text(hTimeoutEdit), 1, 3600000));
        config.dry_run = SendMessage(hDryRunCheck, BM_GETCHECK, 0, 0) == BST_CHECKED;
        config.use_gui = true;
        engine = std::make_unique<FuzzerEngine>(config);
    }
    catch (const std::exception &e)
    {
        MessageBoxA(hwnd, e.what(), "Cannot start", MB_ICONERROR);
        return;
    }

    fuzz_error.clear();
    EnableWindow(hStartBtn, FALSE);
    EnableWindow(hStopBtn, TRUE);
    SetWindowTextA(hStatus, "Running...");
    fuzz_thread = std::thread([hwnd]()
                              {
        try
        {
            engine->run();
        }
        catch (const std::exception &e)
        {
            fuzz_error = e.what();
        }
        PostMessage(hwnd, WM_APP_FINISHED, 0, 0); });
}

static void finish_fuzzing(HWND hwnd)
{
    if (!engine)
        return;
    fuzz_thread.join();
    std::string summary = "Finished: " + std::to_string(engine->get_total_execs()) + " executions, " +
                          std::to_string(engine->get_crash_count()) + " crashes, " +
                          std::to_string(engine->get_hang_count()) + " hangs";
    engine.reset();
    SetWindowTextA(hStatus, summary.c_str());
    EnableWindow(hStartBtn, TRUE);
    EnableWindow(hStopBtn, FALSE);
    if (!fuzz_error.empty())
        MessageBoxA(hwnd, fuzz_error.c_str(), "Fuzzing stopped", MB_ICONERROR);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_COMMAND:
        switch (LOWORD(wParam))
        {
        case ID_BROWSE_TARGET:
            browse_target(hwnd);
            break;
        case ID_BROWSE_CORPUS:
            browse_corpus(hwnd);
            break;
        case ID_START:
            start_fuzzing(hwnd);
            break;
        case ID_STOP:
            if (engine)
                engine->stop(); // WM_APP_FINISHED arrives when it ends
            break;
        }
        return 0;
    case WM_APP_FINISHED:
        finish_fuzzing(hwnd);
        return 0;
    case WM_DESTROY:
        if (engine)
        {
            engine->stop();
            fuzz_thread.join();
            engine.reset();
        }
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

static HWND add_control(HWND parent, const char *type, const char *text, DWORD style, int x, int y, int w, int h, int id)
{
    return CreateWindowA(type, text, WS_VISIBLE | WS_CHILD | style, x, y, w, h, parent,
                         reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandle(NULL), NULL);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int nCmdShow)
{
    INITCOMMONCONTROLSEX icex = {sizeof(INITCOMMONCONTROLSEX), ICC_WIN95_CLASSES};
    InitCommonControlsEx(&icex);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED); // Folder picker

    try
    {
        if (std::filesystem::exists("fuzzer_config.ini"))
            load_config_file("fuzzer_config.ini", base_config);
        load_config_environment(base_config);
    }
    catch (const std::exception &e)
    {
        MessageBoxA(NULL, e.what(), "Invalid configuration", MB_ICONERROR);
        return 1;
    }

    WNDCLASSA wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = "FuzzerGUIApp";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    RegisterClassA(&wc);

    HWND hwnd = CreateWindowA("FuzzerGUIApp", "Fuzzer GUI", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                              500, 250, NULL, NULL, hInstance, NULL);

    add_control(hwnd, "STATIC", "Target Executable:", 0, 10, 12, 125, 20, 0);
    hTargetEdit = add_control(hwnd, "EDIT", "", WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, 140, 10, 250, 22, ID_TARGET_EDIT);
    add_control(hwnd, "BUTTON", "Browse", WS_TABSTOP, 400, 10, 65, 22, ID_BROWSE_TARGET);

    add_control(hwnd, "STATIC", "Corpus Directory:", 0, 10, 42, 125, 20, 0);
    hCorpusEdit = add_control(hwnd, "EDIT", base_config.corpus_dir.c_str(), WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, 140, 40, 250, 22, ID_CORPUS_EDIT);
    add_control(hwnd, "BUTTON", "Browse", WS_TABSTOP, 400, 40, 65, 22, ID_BROWSE_CORPUS);

    add_control(hwnd, "STATIC", "Timeout (ms):", 0, 10, 72, 125, 20, 0);
    hTimeoutEdit = add_control(hwnd, "EDIT", std::to_string(base_config.timeout_ms).c_str(), WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, 140, 70, 100, 22, ID_TIMEOUT_EDIT);

    hDryRunCheck = add_control(hwnd, "BUTTON", "Dry Run", WS_TABSTOP | BS_AUTOCHECKBOX, 10, 100, 100, 20, ID_DRY_RUN_CHECK);

    hStartBtn = add_control(hwnd, "BUTTON", "Start Fuzzing", WS_TABSTOP, 10, 130, 110, 30, ID_START);
    hStopBtn = add_control(hwnd, "BUTTON", "Stop", WS_TABSTOP | WS_DISABLED, 130, 130, 100, 30, ID_STOP);
    hStatus = add_control(hwnd, "STATIC", "", 0, 10, 172, 460, 20, 0);

    ShowWindow(hwnd, nCmdShow);

    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0) > 0)
    {
        if (IsDialogMessage(hwnd, &msg))
            continue;
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return static_cast<int>(msg.wParam);
}
