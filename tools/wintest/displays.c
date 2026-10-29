/* Lists the monitors and display modes Wine reports (which one is primary,
 * whether 640x480/800x600 at 16 bpp exist), and tries the game's mode
 * switch without applying it.
 *   i686-w64-mingw32-gcc -O2 -o displays.exe displays.c                 */
#include <windows.h>
#include <stdio.h>

int main(void)
{
    DISPLAY_DEVICEA dev = { sizeof dev };
    DEVMODEA mode = { 0 };
    DWORD i, m;

    for (i = 0; EnumDisplayDevicesA(NULL, i, &dev, 0); i++) {
        if (!(dev.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP)) continue;
        mode.dmSize = sizeof mode;
        EnumDisplaySettingsA(dev.DeviceName, ENUM_CURRENT_SETTINGS, &mode);
        printf("%s%s %lux%lu %lu bpp at %ld,%ld\n", dev.DeviceName,
               dev.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE ? " (primary)" : "",
               mode.dmPelsWidth, mode.dmPelsHeight, mode.dmBitsPerPel,
               mode.dmPosition.x, mode.dmPosition.y);
        for (m = 0; EnumDisplaySettingsA(dev.DeviceName, m, &mode); m++)
            if ((mode.dmPelsWidth == 800 && mode.dmPelsHeight == 600) ||
                (mode.dmPelsWidth == 640 && mode.dmPelsHeight == 480))
                printf("    mode %lux%lu %lu bpp\n", mode.dmPelsWidth, mode.dmPelsHeight, mode.dmBitsPerPel);
    }
    mode.dmSize = sizeof mode;
    mode.dmPelsWidth = 800; mode.dmPelsHeight = 600; mode.dmBitsPerPel = 16;
    mode.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT | DM_BITSPERPEL;
    printf("ChangeDisplaySettings(800x600x16, CDS_TEST) = %ld\n",
           ChangeDisplaySettingsA(&mode, CDS_TEST));
    return 0;
}
