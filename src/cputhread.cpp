#include "cputhread.h"
#include "mem.h"
#include "cpu.h"
#include "EMCU.h"

#include <thread>
#include <atomic>

static std::thread* _thread = NULL;
static std::atomic<bool> _isRunning{ false };

void cpu_thread_start()
{
	_isRunning.store(true);

	_thread = new std::thread([&]() {

		while (_isRunning.load(std::memory_order_relaxed))
		{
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

			std::this_thread::yield();
		}
	});
}

void cpu_thread_stop()
{
	_isRunning.store(false, std::memory_order_relaxed);
	if (_thread->joinable())
	{
		_thread->join();
		delete _thread;

		_thread = NULL;
	}
}
