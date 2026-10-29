/* Mana PPC: the shell of the 32-bit Linux host build (tools/host_run.sh)
 * in place of sdl.c: no window, no input device, the log on stderr. A
 * debugging aid (gdb, fast turnaround); the Mac stays the reference.
 *
 * MANA_ROOT          bundle folder (the virtual root of all paths)
 * MANA_HOST_SECONDS  close the game window after this many seconds
 * MANA_MCI_DUMP      file that receives the CD audio played (mci_cdaudio.c)
 * MANA_HOST_SHOT     BMP of the primary surface, written when the window
 *                    is closed after MANA_HOST_SECONDS, or at
 * MANA_HOST_SHOT_AT  this many seconds
 * MANA_HOST_ESCAPE_AT  Escape is pressed (and released 0.2 s later)
 */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "win32.h"
#include "ddraw.h"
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

/* The primary surface as a 24-bit BMP (RGB565 expanded). */
static void WriteShot(const char *path)
{
    unsigned int width, height, pitch, x, y;
    const unsigned short *pixels = ManaDDrawPrimary(&width, &height, &pitch);
    unsigned char header[54] = {'B', 'M'};
    unsigned int row = (width * 3 + 3) & ~3u, size = 54 + row * height;
    unsigned char *line;
    FILE *file;

    if (pixels == NULL || (file = fopen(path, "wb")) == NULL)
        return;
    ManaWriteLE32(header + 2, size);
    ManaWriteLE32(header + 10, 54);
    ManaWriteLE32(header + 14, 40);
    ManaWriteLE32(header + 18, width);
    ManaWriteLE32(header + 22, height);
    ManaWriteLE16(header + 26, 1);
    ManaWriteLE16(header + 28, 24);
    fwrite(header, 1, sizeof(header), file);
    line = (unsigned char *)calloc(row, 1);
    for (y = height; y-- > 0;) {
        const unsigned short *from = (const unsigned short *)((const unsigned char *)pixels + y * pitch);
        for (x = 0; x < width; ++x) {
            unsigned p = from[x], r = (p >> 11) & 0x1F, g = (p >> 5) & 0x3F, b = p & 0x1F;
            line[x * 3] = (unsigned char)((b << 3) | (b >> 2));
            line[x * 3 + 1] = (unsigned char)((g << 2) | (g >> 4));
            line[x * 3 + 2] = (unsigned char)((r << 3) | (r >> 2));
        }
        fwrite(line, 1, row, file);
    }
    free(line);
    fclose(file);
    ManaLog("host: primary surface %ux%u written to %s", width, height, path);
}

static double EnvSeconds(const char *name)
{
    const char *value = getenv(name);
    return value && *value ? atof(value) : -1.0;
}

static void PumpEvents(BOOL wait)
{
    static int shotDone, escapeState;
    double now = (GetTickCount() - gStartTick) / 1000.0;
    double shotAt = EnvSeconds("MANA_HOST_SHOT_AT"), escapeAt = EnvSeconds("MANA_HOST_ESCAPE_AT");

    if (shotAt >= 0 && !shotDone && now >= shotAt && getenv("MANA_HOST_SHOT")) {
        WriteShot(getenv("MANA_HOST_SHOT"));
        shotDone = 1;
    }
    if (escapeAt >= 0 && escapeState == 0 && now >= escapeAt) {
        ManaLog("host: Escape pressed");
        ManaPostInput(WM_KEYDOWN, VK_ESCAPE, 0x00010001);
        escapeState = 1;
    } else if (escapeState == 1 && now >= escapeAt + 0.2) {
        ManaPostInput(WM_KEYUP, VK_ESCAPE, 0xC0010001);
        escapeState = 2;
    }
    if (gRunMilliseconds && !gCloseSent && GetTickCount() - gStartTick >= gRunMilliseconds &&
        ManaMainWindow()) {
        ManaLog("host: %lu ms elapsed, closing the window", (unsigned long)gRunMilliseconds);
        if (getenv("MANA_HOST_SHOT") && EnvSeconds("MANA_HOST_SHOT_AT") < 0)
            WriteShot(getenv("MANA_HOST_SHOT"));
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
