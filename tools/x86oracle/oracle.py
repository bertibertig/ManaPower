"""x86 oracle: runs single functions of the original Chaos.exe in Unicorn.

Loads the PE sections at their virtual addresses (BSS zero-filled), gives the
function a stack and a return address that stops emulation, and returns
EAX/EDX plus access to memory. Imports are not resolved: only call pure
functions (no Win32/DirectX calls), or stub the import slots first.

    from oracle import Oracle
    o = Oracle("/path/to/Chaos.exe")
    o.call(0x00538770, ecx=obj, stack=[seed])     # __thiscall, 1 argument
    o.read_u32(obj + 8, 250)

Run through uv so nothing is installed system-wide:
    uv run --with unicorn==2.1.1 python tools/x86oracle/test_random.py
"""

import struct

from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE, UcError
from unicorn.x86_const import (UC_X86_REG_EAX, UC_X86_REG_ECX, UC_X86_REG_EDX,
                               UC_X86_REG_ESP, UC_X86_REG_EBP, UC_X86_REG_EIP,
                               UC_X86_REG_FPCW)

PAGE = 0x1000
STACK_TOP = 0x0F000000
STACK_SIZE = 0x00100000
HEAP_BASE = 0x10000000
HEAP_SIZE = 0x01000000
RETURN_MAGIC = 0x0E000000   # mapped, never executed: emulation stops here


def _align(n):
    return (n + PAGE - 1) & ~(PAGE - 1)


class Oracle:
    def __init__(self, exe_path):
        exe = open(exe_path, "rb").read()
        pe = struct.unpack_from("<I", exe, 0x3C)[0]
        count = struct.unpack_from("<H", exe, pe + 6)[0]
        opt = struct.unpack_from("<H", exe, pe + 20)[0]
        self.image_base = struct.unpack_from("<I", exe, pe + 24 + 28)[0]
        image_size = struct.unpack_from("<I", exe, pe + 24 + 56)[0]
        self.uc = Uc(UC_ARCH_X86, UC_MODE_32)
        self.uc.mem_map(self.image_base, _align(image_size))
        for i in range(count):
            name, vsize, va, rsize, raw = struct.unpack_from("<8sIIII", exe, pe + 24 + opt + 40 * i)
            data = exe[raw:raw + min(rsize, vsize or rsize)]
            self.uc.mem_write(self.image_base + va, data)
        self.uc.mem_map(STACK_TOP - STACK_SIZE, STACK_SIZE)
        self.uc.mem_map(RETURN_MAGIC, PAGE)
        self.uc.mem_map(HEAP_BASE, HEAP_SIZE)
        self._heap_next = HEAP_BASE

    def alloc(self, size, fill=b"\0"):
        addr = self._heap_next
        self._heap_next += (size + 15) & ~15
        self.uc.mem_write(addr, fill * size)
        return addr

    def stub(self, addr, func, pop=0):
        """Replaces the function at addr: func(oracle, args) gets the stack
        arguments (a list of 8 words) and returns EAX; the stub returns to
        the caller and pops `pop` bytes of arguments (stdcall)."""
        def hook(uc, address, size, _):
            esp = uc.reg_read(UC_X86_REG_ESP)
            words = struct.unpack("<9I", uc.mem_read(esp, 36))
            uc.reg_write(UC_X86_REG_EAX, func(self, list(words[1:])) & 0xFFFFFFFF)
            uc.reg_write(UC_X86_REG_ESP, esp + 4 + pop)
            uc.reg_write(UC_X86_REG_EIP, words[0])
        self.uc.hook_add(UC_HOOK_CODE, hook, begin=addr, end=addr)

    def stub_malloc(self, addr=0x00579670):
        """The CRT malloc (cdecl) as a bump allocator on the oracle heap."""
        self.stub(addr, lambda o, args: o.alloc(args[0]))

    def call(self, addr, ecx=0, edx=0, stack=(), max_insns=50_000_000):
        """Calls addr; `stack` are the pushed arguments, first argument first.
        Works for cdecl, stdcall, thiscall (ecx) and fastcall (ecx, edx)."""
        esp = STACK_TOP - 0x100
        words = [RETURN_MAGIC] + list(stack)
        esp -= 4 * len(words)
        self.uc.mem_write(esp, struct.pack("<%dI" % len(words), *[w & 0xFFFFFFFF for w in words]))
        self.uc.reg_write(UC_X86_REG_ESP, esp)
        self.uc.reg_write(UC_X86_REG_EBP, 0)
        self.uc.reg_write(UC_X86_REG_ECX, ecx & 0xFFFFFFFF)
        self.uc.reg_write(UC_X86_REG_EDX, edx & 0xFFFFFFFF)
        self.uc.reg_write(UC_X86_REG_EAX, 0)
        # Windows starts threads with the x87 in 53-bit precision (control
        # word 0x27F); Unicorn's default is 64 bits.
        self.uc.reg_write(UC_X86_REG_FPCW, 0x27F)
        try:
            self.uc.emu_start(addr, RETURN_MAGIC, count=max_insns)
        except UcError as err:
            raise RuntimeError(f"emulation of {addr:#x} failed: {err}") from err
        return (self.uc.reg_read(UC_X86_REG_EAX), self.uc.reg_read(UC_X86_REG_EDX))

    def read_u32(self, addr, count=1):
        data = self.uc.mem_read(addr, 4 * count)
        values = list(struct.unpack("<%dI" % count, data))
        return values[0] if count == 1 else values

    def write_u32(self, addr, values):
        if isinstance(values, int):
            values = [values]
        self.uc.mem_write(addr, struct.pack("<%dI" % len(values), *[v & 0xFFFFFFFF for v in values]))
