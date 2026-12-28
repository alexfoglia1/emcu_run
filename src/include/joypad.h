#pragma once
#include <GLFW/glfw3.h>
#ifdef WIN32
#include <Windows.h>
#include <mmsystem.h>
#else
#include <stdint.h>
#define UINT uint32_t
#define DWORD uint32_t

#include <linux/joystick.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <errno.h>

#define __MSABI_LONG(x)((uint32_t)(x))

#define JOY_RETURNX __MSABI_LONG(0x00000001)
#define JOY_RETURNY __MSABI_LONG(0x00000002)
#define JOY_RETURNZ __MSABI_LONG(0x00000004)
#define JOY_RETURNR __MSABI_LONG(0x00000008)
#define JOY_RETURNU __MSABI_LONG(0x00000010)
#define JOY_RETURNV __MSABI_LONG(0x00000020)
#define JOY_RETURNPOV __MSABI_LONG(0x00000040)
#define JOY_RETURNBUTTONS __MSABI_LONG(0x00000080)
#define JOY_RETURNRAWDATA __MSABI_LONG(0x00000100)
#define JOY_RETURNPOVCTS __MSABI_LONG(0x00000200)
#define JOY_RETURNCENTERED __MSABI_LONG(0x00000400)
#define JOY_USEDEADZONE __MSABI_LONG(0x00000800)
#define JOY_RETURNALL (JOY_RETURNX | JOY_RETURNY | JOY_RETURNZ | JOY_RETURNR | JOY_RETURNU | JOY_RETURNV | JOY_RETURNPOV | JOY_RETURNBUTTONS)
#define JOYERR_NOERROR (0)
#define JOYERR_UNPLUGGED (1)
#define JOYMAX_DEVICES 32

#define VK_UP    GLFW_KEY_UP
#define VK_DOWN  GLFW_KEY_DOWN
#define VK_LEFT  GLFW_KEY_LEFT
#define VK_RIGHT GLFW_KEY_RIGHT

typedef struct joyinfoex_tag {
  DWORD dwSize;
  DWORD dwFlags;
  DWORD dwXpos;
  DWORD dwYpos;
  DWORD dwZpos;
  DWORD dwRpos;
  DWORD dwUpos;
  DWORD dwVpos;
  DWORD dwButtons;
  DWORD dwButtonNumber;
  DWORD dwPOV;
  DWORD dwReserved1;
  DWORD dwReserved2;
} JOYINFOEX;

struct JoystickState
{
    UINT buttons = 0;
    int x = 0;
    int y = 0;
    uint8_t axisMap[ABS_CNT]{};
};

extern JoystickState _jsState[16];
extern int _jsFileDescriptors[32];
extern int _jsDevices;

inline int joyGetNumDevs()
{
    const char* jsDevicePath =  "/dev/input/js%d";
    int jsDevice = 0;

    char openArg[256];
    int fd = 0;
    while (fd >= 0 && jsDevice < JOYMAX_DEVICES)
    {
        sprintf(openArg, jsDevicePath, jsDevice);
        fd = open(openArg, O_RDONLY | O_NONBLOCK);
        if (fd >= 0)
        {
            uint16_t buttonMap[KEY_MAX - BTN_MISC + 1]{};
            uint8_t buttonCount = 0;

            ioctl(fd, JSIOCGBUTTONS, &buttonCount);
            ioctl(fd, JSIOCGBTNMAP, buttonMap);

            bool isGamepad = false;

            for (int i = 0; i < buttonCount; ++i)
            {
                if (buttonMap[i] >= BTN_JOYSTICK && buttonMap[i] < BTN_DIGI)
                {
                    isGamepad = true;
                    break;
                }
            }

            if (!isGamepad)
            {
                close(fd);
            }
            else
            {
                _jsFileDescriptors[_jsDevices] = fd;
                _jsDevices += 1;
            }

            jsDevice += 1;
        }
        else
        {
            break;
        }
    }

    return jsDevice;
}

inline int joyGetPosEx(UINT joypadId, JOYINFOEX* joy)
{
    if (joypadId >= _jsDevices || joypadId >= 16)
        return JOYERR_UNPLUGGED;

    auto& state = _jsState[joypadId];
    const int fd = _jsFileDescriptors[joypadId];

    js_event event;
    ssize_t result;

    while ((result = read(fd, &event, sizeof(event))) == sizeof(event))
    {
        switch (event.type & ~JS_EVENT_INIT)
        {
            case JS_EVENT_BUTTON:
            {
                if (event.number >= 32)
                    break;

                const UINT mask = 1u << event.number;

                if (event.value)
                    state.buttons |= mask;
                else
                    state.buttons &= ~mask;

                break;
            }

            case JS_EVENT_AXIS:
            {
                if (event.number >= ABS_CNT)
                    break;

                const int direction = (event.value > 0) - (event.value < 0);

                switch (state.axisMap[event.number])
                {
                    case ABS_HAT0X: state.x = direction; break;
                    case ABS_HAT0Y: state.y = direction; break;
                }

                break;
            }
        }
    }

    if (result == 0 || (result < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR))
        return JOYERR_UNPLUGGED;

    static constexpr UINT pov[3][3] =
    {
        { 31500,     0,  4500 },
        { 27000, 65535,  9000 },
        { 22500, 18000, 13500 }
    };

    joy->dwButtons = state.buttons;
    joy->dwPOV = pov[state.y + 1][state.x + 1];

    return JOYERR_NOERROR;
}

#endif
#include "EMCU.h"

void joypad_start();
void joypad_poll(GLFWwindow* window);
psx_pad_buttons_t joypad_get();
