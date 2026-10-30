// Cpu.cpp - CPU detection and the choice of the asm blitters.
// Reconstructed from Chaos.exe; module name inferred (0x0047D270-
// 0x0047D470, in the gap between artifact.cpp and effects.cpp).

#include "Chaos.h"
#include "Sprite.h"

CpuInfo g_Cpu; // 0x006815A8

extern int g_bUseCSpritePrinter; // 0x006BEBE0 (chaos.cfg [DEBUG] UseCSpritePrinter)

// Chaos.exe 0x0047D270 (__fastcall): the original tests whether the
// EFLAGS ID bit can be toggled and, if so, runs CPUID (0x0047D390 fills
// the feature flags and family/model/stepping). A PowerPC has no CPUID:
// the object keeps family 5 with no features, as a CPU without CPUID did
// on Windows, so the Pentium (not the Pentium Pro) blitters are chosen.
void Cpu_Detect(CpuInfo *cpu)
{
    cpu->m_nFamily = 5;
    cpu->m_bMMX = 0;
    cpu->m_bCMOV = 0;
    cpu->m_bFPU = 0;
    cpu->m_bCX8 = 0;
    cpu->m_bTSC = 0;
    if (cpu->m_nFamily == 6) {
        g_pfnBlit8 = Sprite_Blit8Asm; // 0x005772EA, same pixels
        g_pfnBlit16 = Sprite_Blit16;  // 0x00578D88, same pixels
    } else {
        g_pfnBlit8 = Sprite_Blit8Asm; // 0x00576882
        g_pfnBlit16 = Sprite_Blit16;  // 0x00579156
    }
    // Not reconstructed yet: the pointers 0x0066671C/0x00666718
    // (0x00577C17/0x00578974, Pentium Pro 0x0057810E/0x00578560).
    if (g_bUseCSpritePrinter == 1)
        g_pfnBlit8 = Sprite_Blit8;
}
