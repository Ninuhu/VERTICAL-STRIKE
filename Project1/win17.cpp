#include "dx6.h"
#include "GameApplication.h"
#include <chrono>
#include <memory>
#include <exception>

HWND h_WIN = nullptr;
bool finish = false;
namespace
{
constexpr const wchar_t* kWindowClass = L"Project1VerticalStrike";
LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_DESTROY: finish = true; PostQuitMessage(0); return 0;
    case WM_GETMINMAXINFO:
        // 画面を読めない大きさまで縮小する操作だけを制限する。
        reinterpret_cast<MINMAXINFO*>(lParam)->ptMinTrackSize = {320, 400}; return 0;
    case WM_ERASEBKGND:
    {
        RECT client{}; GetClientRect(window, &client);
        FillRect(reinterpret_cast<HDC>(wParam), &client, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        return 1;
    }
    }
    return DefWindowProcW(window, message, wParam, lParam);
}
// 既存のウィンドウ生成方法とクライアント領域400×480を使用する。
bool CreateGameWindow(HINSTANCE instance, int show)
{
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass); windowClass.style = CS_HREDRAW | CS_VREDRAW;
    windowClass.lpfnWndProc = WindowProc; windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)); windowClass.lpszClassName = kWindowClass;
    if (!RegisterClassExW(&windowClass)) return false;
    RECT rectangle{0, 0, WIN_W, WIN_H}; AdjustWindowRect(&rectangle, WS_OVERLAPPEDWINDOW, FALSE);
    h_WIN = CreateWindowExW(0, kWindowClass, L"2D SHOOTING - VERTICAL STRIKE", WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, rectangle.right - rectangle.left, rectangle.bottom - rectangle.top,
        nullptr, nullptr, instance, nullptr);
    if (!h_WIN) return false;
    ShowWindow(h_WIN, show); UpdateWindow(h_WIN);
    return true;
}
// 途中で例外が起きても、アプリケーション破棄後に基盤を片付ける。
struct DeviceLifetime { ~DeviceLifetime() { device_clear(); } };
}
int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int show)
{
    if (!CreateGameWindow(instance, show)) return 1;
    DeviceLifetime lifetime;
    graphic_init(); input_init();
    if (!GRAPHIC_DEV || !SPRITE || !INPUT_DEV)
    {
        MessageBoxW(h_WIN, L"DirectXの初期化に失敗しました。Direct3D 9と入力デバイスをご確認ください。", L"Project1", MB_OK | MB_ICONERROR);
        return 1;
    }
    try
    {
        auto application = std::make_unique<Shooting::GameApplication>();
        using Clock = std::chrono::steady_clock;
        auto previous = Clock::now();
        MSG message{};
        while (!finish)
        {
            while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
            {
                if (message.message == WM_QUIT) { finish = true; break; }
                TranslateMessage(&message); DispatchMessageW(&message);
            }
            if (finish) break;
            auto now = Clock::now();
            float elapsed = std::chrono::duration<float>(now - previous).count();
            if (elapsed < 1.0f / 120) { Sleep(1); continue; }
            previous = now;
            // 長い停止から復帰しても弾が画面を飛び越さないよう1回の更新幅を制限。
            // メニュー操作やブレークポイント中の経過時間を戦闘へ持ち込まない。
            float dt = std::min(elapsed, 1.0f / 30);
            application->Update(dt); application->Draw();
        }
    }
    catch (const std::exception&)
    {
        OutputDebugStringW(L"[Project1] 回復不能な例外により終了します。\n");
        MessageBoxW(h_WIN, L"リソース確保またはファイル処理に失敗しました。", L"Project1", MB_OK | MB_ICONERROR);
        return 1;
    }
    return 0;
}
