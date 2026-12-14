#include "Application.h"
#include <chrono>

bool Application::Initialize(HINSTANCE instance, int show_command)
{
    if (!window_.Create(instance, show_command))
        return false;
	auto size = window_.GetClientSize();
    return renderer_.init(window_.GetHandle(), size.first, size.second);
}

int Application::Run()
{
	auto start = std::chrono::steady_clock::now();
    MSG message{};

    while (true)
    {
        double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
        {
            
            if (message.message == WM_QUIT)
                return static_cast<int>(message.wParam);

            TranslateMessage(&message);
            DispatchMessageW(&message);
        }

        const wchar_t* title = L"DX12 FWork";

        if (input_.IsKeyDown('W'))
            title = L"DX12 FWork | fucking W pressed";
        else if (input_.IsKeyDown(VK_LBUTTON))
            title = L"DX12 FWork | fucking left mouse button pressed";

        SetWindowTextW(window_.GetHandle(), title);
        if (IsIconic(window_.GetHandle()))
        {
            WaitMessage();
        }
        else
        {
            renderer_.render(elapsed);
        }
    }
}