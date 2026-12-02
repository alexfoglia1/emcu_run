#include <Windows.h>
#include <GL/gl.h>

#include <iostream>
#include <filesystem>

#ifdef TEXT
#undef TEXT
#endif
#include "mem.h"
#include "cputhread.h"

static bool running = true;

static LRESULT CALLBACK WindowProc(
    HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_CLOSE:
        running = false;
        return 0;

    case WM_DESTROY:
        running = false;
        PostQuitMessage(0);
        return 0;

    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE)
            running = false;
        return 0;
    }

    return DefWindowProc(hwnd, msg, wParam, lParam);
}

int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        std::cerr << "Usage: emcu-run <file.eelf>" << std::endl;
        return 1;
    }

    std::filesystem::path executable(argv[1]);

    if (executable.extension() != ".eelf" ||
        !std::filesystem::is_regular_file(executable))
    {
        std::cerr << "Invalid EELF file: " << argv[1] << std::endl;
        return 1;
    }

    HINSTANCE instance = GetModuleHandle(nullptr);

    WNDCLASSA wc{};
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.lpszClassName = "EasyMCURuntime";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);

    if (!RegisterClassA(&wc))
        return 1;

    constexpr int width = 512;
    constexpr int height = 512;

    DWORD style = WS_OVERLAPPED | WS_CAPTION |
        WS_SYSMENU | WS_MINIMIZEBOX;

    RECT rect{ 0, 0, width, height };
    AdjustWindowRect(&rect, style, FALSE);

    HWND hwnd = CreateWindowExA(
        0,
        wc.lpszClassName,
        "EasyMCU Runtime",
        style,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        rect.right - rect.left,
        rect.bottom - rect.top,
        nullptr,
        nullptr,
        instance,
        nullptr
    );

    if (!hwnd)
        return 1;

    HDC hdc = GetDC(hwnd);

    PIXELFORMATDESCRIPTOR pfd{};
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW |
        PFD_SUPPORT_OPENGL |
        PFD_DOUBLEBUFFER;

    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.iLayerType = PFD_MAIN_PLANE;

    int pixelFormat = ChoosePixelFormat(hdc, &pfd);

    if (!pixelFormat || !SetPixelFormat(hdc, pixelFormat, &pfd))
    {
        ReleaseDC(hwnd, hdc);
        DestroyWindow(hwnd);
        return 1;
    }

    HGLRC context = wglCreateContext(hdc);

    if (!context || !wglMakeCurrent(hdc, context))
    {
        if (context)
            wglDeleteContext(context);

        ReleaseDC(hwnd, hdc);
        DestroyWindow(hwnd);
        return 1;
    }

    glViewport(0, 0, width, height);
    glClearColor(0.f, 0.f, 0.f, 1.f);

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    std::cout << "Loading " << executable.string() << std::endl;
    std::cout << "OpenGL: " << glGetString(GL_VERSION) << std::endl;

    emem_elf_hdr_t elf;
    emem_elf_hdr_t* elf_stats;
    
    elf_stats = reinterpret_cast<emem_elf_hdr_t*>(&elf);

    FILE* f = fopen(executable.string().c_str(), "rb");
    fread(elf_stats, 4, 4, f);

    elf.elf_size = elf_stats->elf_size;
    elf.data_size = elf_stats->data_size;
    elf.text_base = elf_stats->text_base;
    elf.data_base = elf_stats->data_base;
    uint32_t text_size = elf_stats->elf_size - elf_stats->data_size;

    std::cout << "ELF size "  << elf.elf_size  / 1024.0 << " KiB" << std::endl;
    std::cout << "Text size " << text_size     / 1024.0 << " KiB" << std::endl;
    std::cout << "Data size " << elf.data_size / 1024.0 << " KiB" << std::endl;
    
    char buf[256];
    sprintf(buf, "Text: [%08Xh - %08Xh]", elf.text_base, text_size - 1);
    std::cout << buf << std::endl;
    sprintf(buf, "Data: [%08Xh - %08Xh]", elf.data_base, elf.data_size - 1);
    std::cout << buf << std::endl;

    elf.text = new uint8_t[text_size];
    elf.data = new uint8_t[elf.data_size];

    memset(elf.text, 0x00, text_size);
    memset(elf.data, 0x00, elf.data_size);

    size_t read_res = fread(elf.text, 1, text_size, f);
    if (read_res != text_size)
    {
        std::cerr << "Cannot read text segment from eelf" << std::endl;
        return 1;
    }

    read_res = fread(elf.data, 1, elf.data_size, f);
    if (read_res != elf.data_size)
    {
        std::cerr << "Cannot read data segment from eelf" << std::endl;
        return 1;
    }

    cpu_thread_start();

    emem_prog_err_t err = mem_program(&elf);

    if (err == EMEM_PROG_NO_ERROR)
    {
        std::cout << "Successfully read eelf file" << std::endl;
    }
    else
    {
        std::cerr << "Cannot program memory" << std::endl;
        return 1;
    }

    MSG msg{};

    emem_map_t mem_map;
    while (running)
    {
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            if (msg.message == WM_QUIT)
                running = false;

            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }

        if (!running)
            break;

        mem_read_map(&mem_map);
        if (mem_map.vmem_flags.segment[0] & VMEM_FLAG_VSYNC)
        {
            /** Io sono il display che interagisce con easymcu memory mapped, posso scrivere in vmem_flags, è il MIO registro di controllo **/
            mem_map.vmem_flags.segment[0] ^= VMEM_FLAG_VSYNC;

            uint8_t* framebuffer = mem_map.vmem.segment;
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

            glRasterPos2f(-1.0f, 1.0f);
            glPixelZoom(2.0f, -2.0f);

            glDrawPixels(
                256,
                256,
                GL_RGB,
                GL_UNSIGNED_BYTE,
                framebuffer
            );

            SwapBuffers(hdc);
        }

        Sleep(1);
    }

    cpu_thread_stop();

    wglMakeCurrent(nullptr, nullptr);
    wglDeleteContext(context);
    ReleaseDC(hwnd, hdc);
    DestroyWindow(hwnd);

    return 0;
}