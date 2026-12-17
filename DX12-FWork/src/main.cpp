#include "app/Application.h"
#include <cstdio>
#include <exception>

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show_command)
{
#ifdef _DEBUG
    if (AllocConsole()) {
        FILE* stream = nullptr;
        freopen_s(&stream, "CONOUT$", "w", stdout);
        freopen_s(&stream, "CONOUT$", "w", stderr);
    }
#endif
    try {
    Application app;

    if (!app.Initialize(instance, show_command))
        return 1;

    return app.Run();
    } catch (const std::exception& e) {
        MessageBoxA(nullptr, e.what(), "DX12 FWork", MB_ICONERROR);
        return 1;
    }
}
