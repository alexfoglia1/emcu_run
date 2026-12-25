#pragma once
#include "mem.h"

void cpu_thread_start(emem_elf_hdr_t* fw, emem_elf_hdr_t* sw);
void cpu_thread_stop();
void cpu_serial_tx_thread_start();
void cpu_serial_tx_thread_stop();