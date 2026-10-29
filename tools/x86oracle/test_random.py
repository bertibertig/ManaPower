"""Checks retro68/Chaos/Random.cpp against Chaos.exe's R250 generator.

    uv run --with unicorn==2.1.1 python tools/x86oracle/test_random.py

For several seeds: the table after R250_Seed (0x00538770) and 10,000 values
of R250_Next (0x00538800) must be identical; the successor table at
0x005C8594 must be i + 1 (wrapping), as Random.cpp computes it.
"""

import os
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from oracle import Oracle  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SEED, NEXT, SUCCESSOR = 0x00538770, 0x00538800, 0x005C8594
SEEDS = [0, 1, 0x3039, 0xDEADBEEF, 0xFFFFFFFF, 123456789]
COUNT = 10_000

DRIVER = r"""
#include <stdio.h>
#include <stdlib.h>
#include "Random.h"
int main(int argc, char **argv)
{
    R250 rng;
    R250_Seed(&rng, (uint32_t)strtoul(argv[1], 0, 0));
    for (int i = 0; i < R250_SIZE; i++) printf("%08x\n", rng.table[i]);
    for (int i = 0; i < atoi(argv[2]); i++) printf("%08x\n", R250_Next(&rng));
    return 0;
}
"""


def exe_path():
    env = os.path.join(ROOT, "local.env")
    for line in open(env):
        if line.startswith("MANA_INSTALL_DIR="):
            return os.path.join(line.split("=", 1)[1].strip().strip('"'), "Chaos.exe")
    sys.exit("MANA_INSTALL_DIR missing in local.env")


def build_host():
    tmp = tempfile.mkdtemp()
    driver = os.path.join(tmp, "driver.cpp")
    with open(driver, "w") as handle:
        handle.write(DRIVER)
    binary = os.path.join(tmp, "random_host")
    src = os.path.join(ROOT, "retro68", "Chaos")
    subprocess.run(["g++", "-std=gnu++98", "-O2", "-Wall", "-I", src, "-o", binary,
                    driver, os.path.join(src, "Random.cpp")], check=True)
    return binary


def main():
    oracle = Oracle(exe_path())
    successors = oracle.read_u32(SUCCESSOR, 250)
    assert successors == [(i + 1) % 250 for i in range(250)], "successor table differs"
    host = build_host()
    for seed in SEEDS:
        rng = oracle.alloc(8 + 4 * 250)
        oracle.call(SEED, ecx=rng, stack=[seed])
        expected = oracle.read_u32(rng + 8, 250)
        for _ in range(COUNT):
            expected.append(oracle.call(NEXT, ecx=rng)[0])
        out = subprocess.run([host, str(seed), str(COUNT)], capture_output=True,
                             text=True, check=True).stdout.split()
        got = [int(x, 16) for x in out]
        if got != expected:
            first = next(i for i, (a, b) in enumerate(zip(got, expected)) if a != b)
            sys.exit(f"seed {seed:#x}: differs at value {first}: "
                     f"{got[first]:#010x} != {expected[first]:#010x}")
        print(f"seed {seed:#010x}: table + {COUNT} values identical")
    print("R250: pass")


if __name__ == "__main__":
    main()
