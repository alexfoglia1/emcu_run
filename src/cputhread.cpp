#include "cputhread.h"
#include "mem.h"
#include "cpu.h"
#include "joypad.h"
#include "EMCU.h"

#include <thread>
#include <atomic>
#include <conio.h>


static std::thread* _threadUartTx = NULL;
static std::thread* _threadCpu = NULL;
static std::atomic<bool> _isRunningCpu{ false };
static std::atomic<bool> _isRunningUart{ false };

void cpu_serial_tx_thread_start()
{
	_isRunningUart.store(true);

	_threadUartTx = new std::thread([&]()
		{
			while (_isRunningUart.load(std::memory_order_relaxed))
			{
				if (_kbhit())
				{
					uint8_t ch = _getch();
					EMCU_ReceiveSerialByte(ch);
				}
				std::this_thread::yield();
			}
		});
}

void cpu_thread_start()
{
	_isRunningCpu.store(true);

	_threadCpu = new std::thread([&]() {

		while (_isRunningCpu.load(std::memory_order_relaxed))
		{
			EMCU_SetPadButtonsState(joypad_get());
			fetch();
			decode();
			execute();
			
			ecpu_reg_file_t rf;
			cpu_read_reg_file(&rf);
			//printf("PC: 0x%X\n", rf.pc);

			while (EMCU_UartTxAvailable())
			{
				bool valid;
				uint8_t c = EMCU_TransmitSerialByte(&valid);

				if (valid)
					putchar(c);
			}

			std::this_thread::yield();
		}
	});
}

void cpu_thread_stop()
{
	_isRunningCpu.store(false, std::memory_order_relaxed);
	if (_threadCpu->joinable())
	{
		_threadCpu->join();
		delete _threadCpu;

		_threadCpu = NULL;
	}
}

void cpu_serial_tx_thread_stop()
{
	_isRunningUart.store(false, std::memory_order_relaxed);
	if (_threadUartTx->joinable())
	{
		_threadUartTx->join();
		delete _threadUartTx;

		_threadUartTx = NULL;
	}
}
