/* Measures the step size of GetTickCount and timeGetTime as the game sees
 * them (Chaos.exe paces its frames by polling the clock).
 *   i686-w64-mingw32-gcc -O2 -o tickcheck.exe tickcheck.c -lwinmm       */
#include <windows.h>
#include <stdio.h>

static void measure(const char *name, DWORD (WINAPI *clock)(void))
{
    DWORD start = clock(), last = start, now, steps = 0, maxstep = 0;
    while ((now = clock()) - start < 1000) {
        if (now != last) {
            if (now - last > maxstep) maxstep = now - last;
            steps++;
            last = now;
        }
    }
    printf("%-12s %4lu changes/s, largest step %lu ms\n", name, steps, maxstep);
}

int main(void)
{
    measure("GetTickCount", GetTickCount);
    measure("timeGetTime", timeGetTime);
    timeBeginPeriod(1);
    measure("timeGetTime/1ms", timeGetTime);
    timeEndPeriod(1);
    return 0;
}
