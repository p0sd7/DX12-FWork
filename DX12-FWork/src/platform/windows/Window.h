#ifndef WINDOW_H
#define WINDOW_H

#include <utility>
#include <windows.h>

class InputDevice;

class Window
{
public:
    explicit Window(InputDevice& input);
    ~Window();

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    bool Create(HINSTANCE instance, int show_command);
    HWND GetHandle() const;
	std::pair<UINT, UINT> GetClientSize() const;

private:
    static LRESULT CALLBACK WndProc(
        HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

    LRESULT HandleMessage(
        HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

    InputDevice& input_;
    HWND hwnd_ = nullptr;
};

#endif // !WINDOW_H