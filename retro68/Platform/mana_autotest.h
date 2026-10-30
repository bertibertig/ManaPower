#ifndef MANA_AUTOTEST_H
#define MANA_AUTOTEST_H

/* PPC-only scripted input for unattended tests on the real Mac and in
   emulators, taken over from JA2 PPC (ja2_autotest.c). There is no
   original counterpart. When options.cfg names a script (autotest=<file>),
   the shell runs it from its event pump: it pushes SDL input events,
   saves the game picture as BMP files and logs results to
   MANAAUTOTEST.log beside the app (tools/machw.py autotest collects them).
   Without a script every entry point returns at once. */

#ifdef __cplusplus
extern "C" {
#endif

void ManaAutotestInit(const char *script);
/* From the shell's event pump, before it takes the SDL events. */
void ManaAutotestStep(void);
/* After every picture shown (counts frames, takes pending shots). */
void ManaAutotestPresented(void);
void ManaAutotestShutdown(void);
int ManaAutotestActive(void);
int ManaAutotestShouldQuit(void);

#ifdef __cplusplus
}
#endif

#endif
