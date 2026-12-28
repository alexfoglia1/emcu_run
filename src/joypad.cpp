#include "joypad.h"

#include <thread>
#include <atomic>
#ifdef WIN32
#include <Windows.h>
#else
JoystickState _jsState[16];
int _jsFileDescriptors[32];
int _jsDevices;
#endif

#define JOYSTICK_SQUARE 0x0001
#define JOYSTICK_CROSS  0x0002
#define JOYSTICK_CIRCLE 0x0004
#define JOYSTICK_TRIAG  0x0008
#define JOYSTICK_L1     0x0010
#define JOYSTICK_R1     0x0020
#define JOYSTICK_L2     0x0040
#define JOYSTICK_R2     0x0080
#define JOYSTICK_SELECT 0x0100
#define JOYSTICK_START  0x0200
#define JOYSTICK_L3     0x0400
#define JOYSTICK_R3     0x0800
#define JOYSTICK_UP     0x0000
#define JOYSTICK_RIGHT  0x2328
#define JOYSTICK_DOWN   0x4650
#define JOYSTICK_LEFT   0x6978

static UINT joystick_id;
static std::atomic<bool> _isRunning{ false };
static std::thread* _thread = NULL;
static bool _jsPresent;

static std::atomic<psx_pad_buttons_t> _buttons;

static bool joypad_init()
{
    JOYINFOEX joy{};
    joy.dwSize = sizeof(JOYINFOEX);
    joy.dwFlags = JOY_RETURNALL;

    for (UINT i = 0; i < joyGetNumDevs(); ++i)
    {
        if (joyGetPosEx(i, &joy) == JOYERR_NOERROR)
        {
            joystick_id = i;
            return true;
        }
    }

    return false;
}

static bool joypad_read(JOYINFOEX& joy)
{
    joy.dwSize = sizeof(JOYINFOEX);
    joy.dwFlags = JOY_RETURNALL;

    return joyGetPosEx(joystick_id, &joy) == JOYERR_NOERROR;
}

static bool checkKeyPress(GLFWwindow* window, int key)
{
    return glfwGetKey(window, key) == GLFW_PRESS;
}

void joypad_start(GLFWwindow* window)
{
    _buttons.store(0);
	_isRunning.store(true);
	_jsPresent = joypad_init();

	_thread = new std::thread([&]()
		{
			while (_isRunning.load(std::memory_order_relaxed))
			{
				if (!_jsPresent)
				{
                    // Fallback a tastiera
                    bool up    = checkKeyPress(window, VK_UP);
                    bool down  = checkKeyPress(window, VK_DOWN);
                    bool left  = checkKeyPress(window, VK_LEFT);
                    bool right = checkKeyPress(window, VK_RIGHT);

                    bool w = checkKeyPress(window, 'W') || checkKeyPress(window, 'w');
                    bool a = checkKeyPress(window, 'A') || checkKeyPress(window, 'a');
                    bool d = checkKeyPress(window, 'D') || checkKeyPress(window, 'd');
                    bool x = checkKeyPress(window, 'X') || checkKeyPress(window, 'x');

                    psx_pad_buttons_t temp_btn = 0x0000;
                    if (a) temp_btn |= psx_pad_buttons::PAD_SQUARE;
                    if (x) temp_btn |= psx_pad_buttons::PAD_CROSS;
                    if (d) temp_btn |= psx_pad_buttons::PAD_CIRCLE;
                    if (w) temp_btn |= psx_pad_buttons::PAD_TRIANGLE;
                    if (up) temp_btn |= psx_pad_buttons::PAD_UP;
                    if (down) temp_btn |= psx_pad_buttons::PAD_DOWN;
                    if (left) temp_btn |= psx_pad_buttons::PAD_LEFT;
                    if (right) temp_btn |= psx_pad_buttons::PAD_RIGHT;

                    _buttons.store(temp_btn);

					_jsPresent = joypad_init();
				}
				else
				{
					JOYINFOEX joy;
					joypad_read(joy);

					psx_pad_buttons_t temp_btn = 0x0000;

					if (joy.dwButtons & JOYSTICK_SQUARE) temp_btn |= psx_pad_buttons::PAD_SQUARE;
					if (joy.dwButtons & JOYSTICK_CROSS)  temp_btn |= psx_pad_buttons::PAD_CROSS;
					if (joy.dwButtons & JOYSTICK_CIRCLE) temp_btn |= psx_pad_buttons::PAD_CIRCLE;
					if (joy.dwButtons & JOYSTICK_TRIAG)  temp_btn |= psx_pad_buttons::PAD_TRIANGLE;
					if (joy.dwButtons & JOYSTICK_L1)     temp_btn |= psx_pad_buttons::PAD_L1;
					if (joy.dwButtons & JOYSTICK_R1)     temp_btn |= psx_pad_buttons::PAD_R1;
					if (joy.dwButtons & JOYSTICK_L2)     temp_btn |= psx_pad_buttons::PAD_L2;
					if (joy.dwButtons & JOYSTICK_R2)     temp_btn |= psx_pad_buttons::PAD_R2;
					if (joy.dwButtons & JOYSTICK_SELECT) temp_btn |= psx_pad_buttons::PAD_SELECT;
					if (joy.dwButtons & JOYSTICK_START)  temp_btn |= psx_pad_buttons::PAD_START;
					if (joy.dwButtons & JOYSTICK_L3)     temp_btn |= psx_pad_buttons::PAD_L3;
					if (joy.dwButtons & JOYSTICK_R3)     temp_btn |= psx_pad_buttons::PAD_R3;

					switch (joy.dwPOV)
					{
						case JOYSTICK_UP:	 temp_btn |= psx_pad_buttons::PAD_UP;    break;
						case JOYSTICK_DOWN:	 temp_btn |= psx_pad_buttons::PAD_DOWN;  break;
						case JOYSTICK_LEFT:  temp_btn |= psx_pad_buttons::PAD_LEFT;  break;
						case JOYSTICK_RIGHT: temp_btn |= psx_pad_buttons::PAD_RIGHT; break;
					}

					_buttons.store(temp_btn);

					//printf("psx_pad_buttons(0x%04X)\n", temp_btn);
				}
				//Sleep(10);
			}
		});
}

void joypad_stop()
{
	_isRunning.store(false, std::memory_order_relaxed);
	if (_thread->joinable())
	{
		_thread->join();
		delete _thread;

		_thread = NULL;
	}
}

psx_pad_buttons_t joypad_get()
{
	return static_cast<psx_pad_buttons_t>(_buttons.load());
}
