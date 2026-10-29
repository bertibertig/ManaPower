/* Mana PPC: the shell of the 32-bit Linux host build (tools/host_run.sh)
 * in place of sdl.c: no window, no input device, the log on stderr. A
 * debugging aid (gdb, fast turnaround); the Mac stays the reference.
 *
 * MANA_ROOT          bundle folder (the virtual root of all paths)
 * MANA_HOST_SECONDS  close the game window after this many seconds
 * MANA_MCI_DUMP      file that receives the CD audio played (mci_cdaudio.c)
 */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "win32.h"
#include "mana_platform.h"

static DWORD gStartTick;
static DWORD gRunMilliseconds;
static int gCloseSent;

static void WriteLog(const char *format, va_list arguments)
{
    fprintf(stderr, "%7lu ", (unsigned long)(GetTickCount() - gStartTick));
    vfprintf(stderr, format, arguments);
    fputc('\n', stderr);
}

void ManaLog(const char *format, ...)
{
#if defined(MANA_DEBUG_BUILD)
    va_list arguments;

    va_start(arguments, format);
    WriteLog(format, arguments);
    va_end(arguments);
#else
    (void)format;
#endif
}

void ManaLogAlways(const char *format, ...)
{
    va_list arguments;

    va_start(arguments, format);
    WriteLog(format, arguments);
    va_end(arguments);
}

static void PumpEvents(BOOL wait)
{
    if (gRunMilliseconds && !gCloseSent && GetTickCount() - gStartTick >= gRunMilliseconds &&
        ManaMainWindow()) {
        ManaLog("host: %lu ms elapsed, closing the window", (unsigned long)gRunMilliseconds);
        PostMessageA(ManaMainWindow(), WM_CLOSE, 0, 0);
        gCloseSent = 1;
    }
    if (wait) {
        /* GetMessage with an empty queue: let the clock move on. */
        struct timespec pause = {0, 1000000};
        nanosleep(&pause, NULL);
    }
}

int ManaPlatformInitialize(void)
{
    const char *seconds = getenv("MANA_HOST_SECONDS");

    gStartTick = GetTickCount();
    if (seconds && *seconds)
        gRunMilliseconds = (DWORD)(atof(seconds) * 1000.0);
    gpManaPumpEvents = PumpEvents;
    ManaLog("Mana host build startup (root %s)", getenv("MANA_ROOT") ? getenv("MANA_ROOT") : ".");
    return 1;
}

void ManaPlatformShutdown(void)
{
}

int main(void)
{
    int result;

    if (!ManaPlatformInitialize())
        return 1;
    result = WinMain((HINSTANCE)1, NULL, GetCommandLineA(), SW_SHOWNORMAL);
    ManaLog("host: WinMain returned %d", result);
    ManaPlatformShutdown();
    return result;
}
