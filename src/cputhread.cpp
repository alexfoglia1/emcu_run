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

void cpu_thread_start(emem_elf_hdr_t* fw, emem_elf_hdr_t* sw)
{
	_isRunningCpu.store(true);

	_threadCpu = new std::thread([fw, sw]() {

		if (fw->text_base != 0)
		{
			mem_program(fw);
		}

		uint32_t ticks0 = EMCU_GetTicks();

		while (_isRunningCpu.load(std::memory_order_relaxed))
		{
			uint32_t ticks = EMCU_GetTicks();
			if (ticks - ticks0 >= 10)
			{
				EMCU_SetPadButtonsState(joypad_get());
				ticks0 = ticks;
			}

			fetch();
			decode();
			execute();

			while (EMCU_UartTxAvailable())
			{
				bool valid;
				uint8_t c = EMCU_TransmitSerialByte(&valid);

				if (valid)
					putchar(c);
			}

			ecpu_reg_file_t rf;
			cpu_read_reg_file(&rf);
			if (rf.pc == 0x00)
			{
				/** Sono tornato al bootloader **/
				mem_program(sw);
			}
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
