#ifndef MANA_PROF_H
#define MANA_PROF_H

/* PPC-only frame profiler, taken over from JA2 PPC (ja2_prof.c). There is
   no original counterpart. Everything compiles to nothing unless
   MANA_PROFILE is defined (cmake -DMANA_PROFILE=ON, Mac build only), so
   the zone calls stay in the code. A frame is the time between two
   pictures shown (sdl.c Present). Zones are inclusive: a nested zone's
   time also counts in its caller. Results: MANAPROF.csv beside the app,
   read by tools/manaprof_report.py. */

#ifdef __cplusplus
extern "C" {
#endif

enum {
    MANA_PROF_EVENTS,   /* SDL event pump (sdl.c) */
    MANA_PROF_LOGIC,    /* free for game code */
    MANA_PROF_AUDIO,    /* movie sound fed to the Sound Manager */
    MANA_PROF_VIDEO,    /* movie YUV -> RGB565 */
    MANA_PROF_RENDER,   /* scaling the picture into the window surface */
    MANA_PROF_BLIT,     /* DirectDraw Blt/BltFast (ddraw.cpp) */
    MANA_PROF_PRESENT,  /* whole present: render + SDL update (CopyBits) */
    MANA_PROF_DECODE,   /* Indeo 4, JPEG, sprites */
    MANA_PROF_FILE,     /* data reads */
    MANA_PROF_IDLE,     /* waiting for the next movie frame / timers */
    MANA_PROF_MOVIE,    /* a whole movie frame (amstream.cpp) */
    MANA_PROF_BANDS,    /* Indeo 4: bitstream, blocks, transforms, motion */
    MANA_PROF_OUTPUT,   /* Indeo 4: frame buffer, recomposition, plane output */
    MANA_PROF_ZONE_COUNT
};

#if defined(MANA_PROFILE) && defined(macintosh)

void ManaProfBegin(int zone);
void ManaProfEnd(int zone);
void ManaProfInit(unsigned long frameLimit, const char *label);
void ManaProfShutdown(void);
void ManaProfFrame(void);
void ManaProfMark(const char *label);
int ManaProfShouldQuit(void);

#define MANA_PROF_BEGIN(zone) ManaProfBegin(zone)
#define MANA_PROF_END(zone) ManaProfEnd(zone)
#define MANA_PROF_MARK(label) ManaProfMark(label)

#else

#define ManaProfInit(frameLimit, label) ((void)0)
#define ManaProfShutdown() ((void)0)
#define ManaProfFrame() ((void)0)
#define ManaProfShouldQuit() 0
#define MANA_PROF_BEGIN(zone) ((void)0)
#define MANA_PROF_END(zone) ((void)0)
#define MANA_PROF_MARK(label) ((void)0)

#endif

#ifdef __cplusplus
}

/* C++: a zone for the rest of the scope. */
struct ManaProfScope {
    int m_nZone;
    explicit ManaProfScope(int zone) : m_nZone(zone) { MANA_PROF_BEGIN(zone); }
    ~ManaProfScope() { MANA_PROF_END(m_nZone); }
};
#endif

#endif
