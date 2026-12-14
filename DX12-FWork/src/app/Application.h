#ifndef APPLICATION_H
#define APPLICATION_H

#include "../input/InputDevice.h"
#include "../platform/windows/Window.h"
#include "../graphics/D3D12/Renderer.h"


class Application
{
public:
    bool Initialize(HINSTANCE instance, int show_command);
    int Run();

private:
    InputDevice input_;
    Window window_{ input_ };
    Renderer renderer_;
};

#endif // !APPLICATION_H