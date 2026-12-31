#include <GLFW/glfw3.h>

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "EMCU.h"
#include "joypad.h"
#include "bootloader.h"
#include "cputhread.h"

struct EelfImage
{
    emem_elf_hdr_t header{};
    std::vector<uint8_t> payload;
};

static bool parse_eelf(const std::string& path, EelfImage& image)
{
    if (path.size() < 5 || path.compare(path.size() - 5, 5, ".eelf") != 0)
        return false;

    std::cout << "Loading " << path << std::endl;
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file)
        return false;

    const std::streamoff length = file.tellg();
    file.seekg(0);
    uint8_t bytes[16];
    if (!file.read(reinterpret_cast<char*>(bytes), sizeof(bytes)))
        return false;

    auto read32 = [&](int i) -> uint32_t
    {
        return uint32_t(bytes[i]) | (uint32_t(bytes[i+1]) << 8) | (uint32_t(bytes[i+2]) << 16) | (uint32_t(bytes[i+3]) << 24);
    };

    auto& elf = image.header;
    elf.elf_size = read32(0);
    elf.data_size = read32(4);
    elf.text_base = read32(8);
    elf.data_base = read32(12);

    if (length != 16 + std::streamoff(elf.elf_size) || elf.data_size > elf.elf_size)
        return false;

    const uint32_t textSize = elf.elf_size - elf.data_size;
    image.payload.resize(elf.elf_size);
    if (elf.elf_size && !file.read(reinterpret_cast<char*>(image.payload.data()), elf.elf_size))
        return false;

    elf.text = textSize ? image.payload.data() : nullptr;
    elf.data = elf.data_size ? image.payload.data() + textSize : nullptr;

    auto printSegment = [](const char* name, uint32_t base, uint32_t size)
    {
        if (size)
            std::printf("%s: [%08Xh - %08Xh] (%.2f KiB)\n", name, unsigned(base), unsigned(base + size - 1), size / 1024.0);
        else
            std::printf("%s: empty\n", name);
    };

    std::cout << "ELF size " << elf.elf_size / 1024.0 << " KiB" << std::endl;
    printSegment("Text", elf.text_base, textSize);
    printSegment("Data", elf.data_base, elf.data_size);
    return true;
}

static void draw_frame()
{
    emem_map_t map{};
    mem_read_map(&map);
    const auto* indexes = map.vmem.segment;
    const auto* palette = map.palette.segment;
    static uint8_t framebuffer[320 * 240 * 3];

    for (uint32_t i = 0; i < 320 * 240; ++i)
    {
        const uint16_t offset = indexes[i] * 2;
        const uint8_t gb = palette[offset];
        const uint8_t r = palette[offset + 1] & 0x0F;

        framebuffer[i * 3] = r * 17;
        framebuffer[i * 3 + 1] = (gb >> 4) * 17;
        framebuffer[i * 3 + 2] = (gb & 0x0F) * 17;
    }

    glRasterPos2f(-1.0f, 1.0f);
    glDrawPixels(320, 240, GL_RGB, GL_UNSIGNED_BYTE, framebuffer);
}

static void framebuffer_size(GLFWwindow*, int width, int height)
{
    glViewport(0, 0, width, height);
    glPixelZoom(width / 320.0f, -height / 240.0f);
}

int main(int argc, char* argv[])
{
    if (argc != 2 && !(argc == 4 && std::string(argv[2]) == "-f"))
    {
        std::cerr << "Usage: emcu-run <file.eelf> [-f firmware.eelf]\n";
        return 1;
    }

    // Keep both payloads alive until the CPU worker has stopped.
    EelfImage fw, sw;
    if (argc == 4 && !parse_eelf(argv[3], fw))
    {
        std::cerr << "Cannot read firmware: " << argv[3] << '\n';
        return 1;
    }
    if (argc == 2)
        std::cerr << "No firmware provided: interrupts may not behave as expected\n";

    if (!parse_eelf(argv[1], sw))
    {
        std::cerr << "Cannot read executable: " << argv[1] << '\n';
        return 1;
    }

    glfwSetErrorCallback([](int code, const char* message) {
        std::cerr << "GLFW error " << code << ": " << message << '\n';
    });

    if (!glfwInit())
        return 1;

    // Legacy desktop OpenGL for glDrawPixels, glPixelZoom and glRasterPos2f.
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);

    GLFWwindow* window = glfwCreateWindow(640, 480, "EMCU Runtime", nullptr, nullptr);
    if (!window)
    {
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(0); // EMCU_GetTicks drives frame timing.
    glfwSetKeyCallback(window, [](GLFWwindow* win, int key, int, int action, int) {
        if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
            glfwSetWindowShouldClose(win, GLFW_TRUE);
    });

    int width, height;
    glfwGetFramebufferSize(window, &width, &height);
    framebuffer_size(window, width, height);
    glfwSetFramebufferSizeCallback(window, framebuffer_size);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glClearColor(0.f, 0.f, 0.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    glfwSwapBuffers(window);

    glfwSetCharCallback(window, [](GLFWwindow*, unsigned int codepoint)
    {
        if (codepoint <= 255)
            cpu_serial_send(static_cast<uint8_t>(codepoint));
    });

    glfwSetKeyCallback(window, [](GLFWwindow* window, int key, int, int action, int)
    {
        if (action != GLFW_PRESS && action != GLFW_REPEAT)
            return;

        switch (key)
        {
            case GLFW_KEY_ESCAPE:    glfwSetWindowShouldClose(window, GLFW_TRUE); break;
            case GLFW_KEY_ENTER:
            case GLFW_KEY_KP_ENTER:  cpu_serial_send('\r'); break;
            case GLFW_KEY_BACKSPACE: cpu_serial_send('\b'); break;
            case GLFW_KEY_TAB:       cpu_serial_send('\t'); break;
        }
    });

    emem_elf_hdr_t bootloader{};
    bootloader.elf_size = sizeof(bootloader_bin);
    bootloader.text = bootloader_bin;
    if (EMCU_init(&bootloader) != 0)
    {
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    joypad_start();
    cpu_thread_start(&fw.header, &sw.header);

    std::cout << "Starting " << argv[1] << "\nOpenGL: " << glGetString(GL_VERSION) << std::endl;

    constexpr uint32_t frameMicros = 16667;
    uint32_t ticks0 = EMCU_GetTicks();
    while (!glfwWindowShouldClose(window))
    {
        EMCU_SetVBlank(1);
        glfwPollEvents();
        joypad_poll(window);
        if (glfwWindowShouldClose(window))
            break;

        // Poll any GLFW-based keyboard fallback here, on the main thread.
        const uint32_t ticks = EMCU_GetTicks();
        const uint32_t elapsed = ticks - ticks0;
        
        if (elapsed >= frameMicros)
        {
            ticks0 += (elapsed / frameMicros) * frameMicros;
            EMCU_SetVBlank(0);
            draw_frame();
            glfwSwapBuffers(window);
        }

        EMCU_Sleep(1);
    }

    cpu_thread_stop();

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
