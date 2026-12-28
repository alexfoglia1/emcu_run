#pragma once
#include "mem.h"
#include <stdint.h>

void cpu_thread_start(emem_elf_hdr_t* fw, emem_elf_hdr_t* sw);
void cpu_thread_stop();
void cpu_serial_send(uint8_t byte);
