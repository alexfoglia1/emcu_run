#include <Windows.h>
#include <GL/gl.h>

#include <iostream>
#include <filesystem>

#include "EMCU.h"
#include "joypad.h"
#include "bootloader.h"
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

static int parse_eelf(std::filesystem::path executable, emem_elf_hdr_t* elf_parsed)
{
    std::cout << "Loading " << executable.string() << std::endl;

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

    std::cout << "ELF size " << elf.elf_size / 1024.0 << " KiB" << std::endl;
    std::cout << "Text size " << text_size / 1024.0 << " KiB" << std::endl;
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

    elf_parsed->data = elf.data;
    elf_parsed->text = elf.text;
    elf_parsed->text_base = elf.text_base;
    elf_parsed->elf_size = elf.elf_size;
    elf_parsed->data_base = elf.data_base;
    elf_parsed->data_size = elf.data_size;

    return 0;
}

static int program_eelf(emem_elf_hdr_t* elf)
{
    emem_prog_err_t err = mem_program(elf);

    if (err == EMEM_PROG_NO_ERROR)
    {
        std::cout << "Successfully read eelf file" << std::endl;
        return 0;
    }
    else
    {
        std::cerr << "Cannot program memory" << std::endl;
        return 1;
    }
}

int main(int argc, char* argv[])
{
    if (argc < 2)
    {
        std::cerr << "Usage: emcu-run <file.eelf> [-f firmware.eelf]" << std::endl;
        return 1;
    }

    bool have_fw = false;
    if (argc > 3)
    {
        if (argv[2][0] == '-' && argv[2][1] == 'f')
        {
            have_fw = true;
        }
        else
        {
            std::cout << "Unexpected argument " << argv[2] << std::endl;
        }
    }

    std::filesystem::path executable(argv[1]);
    std::filesystem::path firmware;

    if (executable.extension() != ".eelf" ||
        !std::filesystem::is_regular_file(executable))
    {
        std::cerr << "Invalid EXE EELF file: " << argv[1] << std::endl;
        return 1;
    }

    if (have_fw)
    {
        firmware = std::filesystem::path(argv[3]);

        if (firmware.extension() != ".eelf" ||
            !std::filesystem::is_regular_file(firmware))
        {
            std::cerr << "Invalid FW EELF file: " << argv[3] << std::endl;
            have_fw = false;
        }
    }

    HINSTANCE instance = GetModuleHandle(nullptr);

    WNDCLASSA wc{};
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.lpszClassName = "EMCURuntime";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);

    if (!RegisterClassA(&wc))
        return 1;

    constexpr int width = 640;
    constexpr int height = 480;

    DWORD style = WS_OVERLAPPED | WS_CAPTION |
        WS_SYSMENU | WS_MINIMIZEBOX;

    RECT rect{ 0, 0, width, height };
    AdjustWindowRect(&rect, style, FALSE);

    HWND hwnd = CreateWindowExA(
        0,
        wc.lpszClassName,
        "EMCU Runtime",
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

    emem_elf_hdr_t bootloader{};

    bootloader.elf_size = sizeof(bootloader_bin);
    bootloader.data_size = 0;
    bootloader.text_base = 0;
    bootloader.data_base = 0;
    bootloader.text = bootloader_bin;
    bootloader.data = nullptr;

    EMCU_init(&bootloader);

    if (have_fw)
    {
        emem_elf_hdr_t fw_elf;
        int result = parse_eelf(firmware, &fw_elf);

        if (result == 0)
        {
            program_eelf(&fw_elf);
            have_fw = true;
        }

        ecpu_reg_file_t cur_reg_file;
        cpu_read_reg_file(&cur_reg_file);

        do
        {
            fetch();
            decode();
            execute();
            cpu_read_reg_file(&cur_reg_file);
        } while (cur_reg_file.pc != 0x00);
    }

    if (!have_fw)
    {
        std::cerr << "No firmware provided : interrupts may not behave as expected" << std::endl;
    }

    emem_elf_hdr_t sw_elf;
    if (parse_eelf(executable, &sw_elf) != 0)
    {
        std::cerr << "Cannot read executable : abort" << std::endl;
        return 1;
    }

    if (program_eelf(&sw_elf) != 0)
    {
        std::cerr << "Cannot program executable : abort" << std::endl;
        return 1;
    }

    joypad_start();
    cpu_thread_start();
    cpu_serial_tx_thread_start();

    std::cout << "Starting " << executable.string() << std::endl << "OpenGL: " << glGetString(GL_VERSION) << std::endl;

    MSG msg{};
    emem_map_t mem_map;

    uint8_t framebuffer[320 * 240 * 3];

    uint32_t ticks0 = EMCU_GetTicks();
    while (running)
    {
        uint32_t ticks = EMCU_GetTicks();
        uint32_t delta_ticks = ticks - ticks0;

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
        if (delta_ticks >= 16) // 60HZ VGA
        {
            ticks0 = ticks;

            uint8_t* palette_indexes = mem_map.vmem.segment;
            uint8_t* palette_colors = mem_map.palette.segment;

            for (uint32_t i = 0; i < 320 * 240; i++)
            {
                const uint16_t offset = palette_indexes[i] * 2;

                const uint8_t gb = palette_colors[offset];
                const uint8_t r = palette_colors[offset + 1] & 0x0F;

                framebuffer[i * 3] = r * 17;
                framebuffer[i * 3 + 1] = (gb >> 4) * 17;
                framebuffer[i * 3 + 2] = (gb & 0x0F) * 17;
            }

            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

            glRasterPos2f(-1.0f, 1.0f);
            glPixelZoom(2.0f, -2.0f);

            glDrawPixels(
                320,
                240,
                GL_RGB,
                GL_UNSIGNED_BYTE,
                framebuffer
            );

            SwapBuffers(hdc);
        }

        Sleep(1);
    }

    cpu_thread_stop();
    cpu_serial_tx_thread_stop();
    joypad_stop();

    wglMakeCurrent(nullptr, nullptr);
    wglDeleteContext(context);
    ReleaseDC(hwnd, hdc);
    DestroyWindow(hwnd);

    return 0;
}
