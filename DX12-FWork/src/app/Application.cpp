#include "Application.h"
#include "Timer.h"

bool Application::Initialize(HINSTANCE instance, int show_command)
{
    if (!window_.Create(instance, show_command))
        return false;
	auto size = window_.GetClientSize();
    return renderer_.init(window_.GetHandle(), size.first, size.second);
}

int Application::Run()
{
	Timer timer;
    MSG message{};

    while (true)
    {
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
        {
            
            if (message.message == WM_QUIT)
                return static_cast<int>(message.wParam);

            TranslateMessage(&message);
            DispatchMessageW(&message);
        }

        if (IsIconic(window_.GetHandle())) {
            WaitMessage();
            timer.Tick();
            continue;
        }
        Update(timer.Tick());
        Draw();
    }
}

void Application::Update(float dt)
{
    auto [w,h] = window_.GetClientSize();
    renderer_.resize(w,h);
    if (input_.IsKeyDown(VK_LEFT)) angle_ -= dt * 1.5f;
    else if (input_.IsKeyDown(VK_RIGHT)) angle_ += dt * 1.5f;
    else if (!input_.IsKeyDown(VK_SPACE) && !input_.IsKeyDown(VK_LBUTTON))
        angle_ += dt * 0.65f;
}

void Application::Draw()
{
    renderer_.render(angle_);
}
