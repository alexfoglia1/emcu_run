from pathlib import Path

root = Path(__file__).resolve().parents[2]

data = (root / "../rtl/test_binaries/bootloader.bin").read_bytes()
out = root / "../runtime/src/include/bootloader.h"

with out.open("w") as f:
    f.write("#pragma once\n")
    f.write("#include <cstdint>\n\n")
    f.write("inline uint8_t bootloader_bin[] = {\n")

    for i in range(0, len(data), 13):
        row = data[i:i+13]
        f.write("    " + ", ".join(f"0x{x:02X}" for x in row) + ",\n")

    f.write("};\n")