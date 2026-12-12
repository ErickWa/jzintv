/*
 * ============================================================================
 *  Title:    MAIN
 *  Author:   J. Zbiciak
 * ============================================================================
 *  Main Simulator Driver File for Emscripten
 * ============================================================================
 */

#include "config.h"

#include <signal.h>
#include "plat/plat.h"
#include "lzoe/lzoe.h"
#include "file/file.h"
#include "periph/periph.h"
#include "cp1600/cp1600.h"
#include "mem/mem.h"
#include "ecs/ecs.h"
#include "icart/icart.h"
#include "bincfg/bincfg.h"
#include "bincfg/legacy.h"
#include "pads/pads.h"
#include "pads/pads_cgc.h"
#include "pads/pads_intv2pc.h"
#include "avi/avi.h"
#include "gfx/gfx.h"
#include "gfx/palette.h"
#include "snd/snd.h"
#include "ay8910/ay8910.h"
#include "demo/demo.h"
#include "stic/stic.h"
#include "speed/speed.h"
#include "debug/debug_.h"
#include "event/event.h"
#include "ivoice/ivoice.h"
#include "jlp/jlp.h"
#include "locutus/locutus_adapt.h"
#include "cheat/cheat.h"
#include "cfg/mapping.h"
#include "cfg/cfg.h"

#include <emscripten/html5.h>

cfg_t intv;

double elapsed(int);

/*
 * ============================================================================
 *  RELEASE      -- Program name / release
 * ============================================================================
 */
static char * release(void)
{
    static char buf[16];

    snprintf(buf, 16, "%d.%d", JZINTV_VERSION_MAJOR, JZINTV_VERSION_MINOR);

    return buf;
}

#if 1
/*
 * ============================================================================
 *  CART_NAME    -- Look for a game name in a cartridge image.
 * ============================================================================
 */
static const char * cart_name(void)
{
    static char *name_buf = NULL;
    static size_t name_buf_alloc = 0;
    const size_t max_header_name_len = 64;
    uint16_t title_addr, lo, hi, ch;
    int year = 0;
    int ps;
    size_t i = 0;
    const char *base_name;
    char *s1, *s2;

    if (name_buf)
        name_buf[0] = 0;

    if ((base_name = intv.cart_name) != NULL)
    {
        i = 0;
        year = intv.cart_year;
        goto got_name;
    }

    if ((base_name = strrchr(intv.fn_game, '/')) == NULL &&
        (base_name = strrchr(intv.fn_game, '\\')) == NULL)
        base_name = intv.fn_game;
    else
        base_name++;

    periph_t *const intv_periph = AS_PERIPH(intv.intv);

    lo = periph_peek(intv_periph, intv_periph, 0x500A, ~0U);
    hi = periph_peek(intv_periph, intv_periph, 0x500B, ~0U);

    if ((lo | hi) & 0xFF00)
        goto got_name;

    title_addr = ((hi << 8) | lo);

    year = 1900 + (int)periph_peek(intv_periph, intv_periph, title_addr, ~0U);

    if (year < 1977 || year > 2050)
        goto got_name;

    for (i = 0; i != max_header_name_len; i++)
    {
        ch = periph_peek(intv_periph, intv_periph,
                         title_addr + (uint32_t)i + 1, ~0U);


        /* Add 9 for room for date and NUL terminator */
        if (i + 9 >= name_buf_alloc)
        {
            name_buf_alloc = 2*name_buf_alloc > 256 ? 2*name_buf_alloc : 256;
            name_buf = REALLOC(name_buf, char, name_buf_alloc);
            if (!name_buf)
                return NULL;
        }

        name_buf[i] = ch;

        if (ch == 0)
            break;

        if (ch < 32 || ch > 126)
        {
            name_buf[i] = 0;
            goto got_name;
        }
    }
    name_buf[i] = 0;

    ps = 1;
    i  = 0;
    for (s1 = s2 = name_buf; *s1; s1++)
        if (!isspace(*s1) || !ps)
        {
            *s2++ = *s1;
            ps = isspace(*s1);
            if (!ps)
                i = s2 - name_buf;
        }
    name_buf[i] = 0;

got_name:
    if (i == 0)
    {
        const size_t base_len = strlen(base_name);

        if (base_len + 9 >= name_buf_alloc)
        {
            name_buf_alloc =
                2*name_buf_alloc > base_len + 9u ? 2*name_buf_alloc 
                                                 : base_len + 9u;

            name_buf = REALLOC(name_buf, char, name_buf_alloc);
            if (!name_buf)
                return NULL;
        }

        strcpy(name_buf, base_name);
    }

    strip_bad_utf8(name_buf, name_buf);
    i = strlen(name_buf);

    if (year >= 1977 && year <= 2050)
        snprintf(name_buf + i, 8, " (%4d)", year);

    return name_buf;
}
#endif

/*
 * ============================================================================
 *  ELAPSED      -- Returns amount of time that's elapsed since the program
 *                  started, in CP1610 clock cycles (895kHz)
 * ============================================================================
 */
double elapsed(int restart)
{
    static double start;
    static int init = 0;
    double now;

    if (!init || restart)
    {
        start = get_time();
        init = 1;
    }

    now = get_time();

    return (now - start) * (intv.pal_mode ? 1000000. : 894886.25);
}

LOCAL char *fixed_argv[] =
{
    "jzintv",
    "-z640x480x32",
    "-p", "/",  /* where the page writes the files, not config.h's $LZOE$ */
    "-e", "exec.bin",
    "-g", "grom.bin",
    "-r0",  /* Cannot use jzIntv's typical rate control */
    "-a44100",
    "game.bin",
    NULL
};

LOCAL int fixed_argc = sizeof(fixed_argv) / sizeof(fixed_argv[0]);

/* Files the page may write before the click, each turning on a flag:     */
/*   /save.jlp  --jlp-savegame=/save.jlp: JLP flash writes land in that   */
/*              file, where the page can read them back and keep them.    */
/*              The flag turns JLP on, so it is passed only when asked.   */
/*   /hack.kbd  --kbdhackfile=/hack.kbd: key bindings added to the        */
/*              defaults, such as keys for the ECS's controllers 3 and 4, */
/*              which jzIntv binds to nothing by default (web-v7).        */
LOCAL char *save_argv[sizeof(fixed_argv) / sizeof(fixed_argv[0]) + 2];
LOCAL int   save_argc;

LOCAL int exists(const char *name)
{
    FILE *f = fopen(name, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

LOCAL char **game_argv(int *argc)
{
    int i, n = 0;
    const int save = exists("/save.jlp"), hack = exists("/hack.kbd");

    if (!save && !hack) { *argc = fixed_argc; return fixed_argv; }

    /* The same arguments, with the asked-for flags just before game.bin. */
    for (i = 0; fixed_argv[i]; i++)
    {
        if (!fixed_argv[i + 1])
        {
            if (save) save_argv[n++] = "--jlp-savegame=/save.jlp";
            if (hack) save_argv[n++] = "--kbdhackfile=/hack.kbd";
        }
        save_argv[n++] = fixed_argv[i];
    }
    save_argv[n] = NULL;
    save_argc = n + 1;
    *argc = save_argc;
    return save_argv;
}

enum jzintv_state
{
    JZINTV_WAITCLICK,
    JZINTV_RELOAD,
    JZINTV_RESTART,
    JZINTV_RUNNING
};

LOCAL int saw_click = 0;
LOCAL enum jzintv_state jzintv_state = JZINTV_WAITCLICK;
LOCAL void jzintv_state_machine(void);
LOCAL EM_BOOL start_on_click_mouse(int eventType,
                                   const EmscriptenMouseEvent *mouseEvent,
                                   void *userData);
LOCAL EM_BOOL start_on_click_touch(int eventType,
                                   const EmscriptenTouchEvent *touchEvent,
                                   void *userData);

/*
 * ============================================================================
 *  In the beginning, there was a main....
 * ============================================================================
 */
int jzintv_entry_point(int argc, char *argv[])
{
    UNUSED(argc);
    UNUSED(argv);

    /* No embedded files: the page writes exec.bin, grom.bin and game.bin */
    /* (and game.cfg, if the game has one) into Emscripten's filesystem    */
    /* before the click that starts the emulator. See README.md.           */

    /* -------------------------------------------------------------------- */
    /*  Platform-specific initialization.                                   */
    /* -------------------------------------------------------------------- */
    if (plat_init())
    {
        fprintf(stderr, "Error initializing.\n");
        exit(1);
    }

    jzintv_state = JZINTV_WAITCLICK;
    saw_click = 0;
    /* A 0 target meant "the default" to the Emscripten of 2020; today's  */
    /* reads it as a CSS selector and throws before main finishes. The   */
    /* canvas is the target, so a click elsewhere on the page (a file    */
    /* picker, say) does not start the emulator.                        */
    emscripten_set_mousedown_callback("#canvas", 0, 0, start_on_click_mouse);
    emscripten_set_touchstart_callback("#canvas", 0, 0, start_on_click_touch);
    emscripten_set_main_loop(jzintv_state_machine, -60, 0);

    return 0;
}

void jzintv_state_machine(void)
{
    static int iter = 0;
    static double cycles = 0, rate, irate, then, now, icyc;
    static double next_cycles = 14934;
    static double clock_base = 0;   /* cycles forgiven after a stall */
    static double disp_time, curr_time;
    static uint32_t s_cnt = 0;
    static bool paused = 0;
    static char title[128];
    static int inited = 0;

    if (!inited)
    {
        jzp_printf("Click window to start.\n");
        jzp_flush();
        inited = 1;
    }

    /* -------------------------------------------------------------------- */
    /*  Parse our arguments and go get an Intellivision!                    */
    /* -------------------------------------------------------------------- */
    switch (jzintv_state)
    {
      case JZINTV_WAITCLICK:
      {
        if (saw_click)
          jzintv_state = JZINTV_RELOAD;
        return;
      }
      case JZINTV_RELOAD:
      {
        disp_time = get_time();

        memset(&intv, 0, sizeof(intv));

        {
            int argc;
            char **argv = game_argv(&argc);
            cfg_init(&intv, argc, argv);
        }
        init_disp_width(0);
        jzp_flush();

        /* ---------------------------------------------------------------- */
        /*  Set the window title. If we recognize a standard Intellivision  */
        /*  ROM header at 0x5000, then also include the cartridge name.     */
        /* ---------------------------------------------------------------- */
        #if 1
        snprintf(title, 128, "jzintv %.32s : %.64s", release(), cart_name());
        title[127] = 0;
        gfx_set_title(&intv.gfx,title);
        #endif

        /* ---------------------------------------------------------------- */
        /*  Run the simulator.                                              */
        /* ---------------------------------------------------------------- */
        if (intv.debugging)
            debug_tk(AS_PERIPH(&intv.debug),1);

        jzp_printf("Starting jzIntv...\n");
        jzp_flush();

        if (intv.start_dly > 0)
            plat_delay(intv.start_dly);

        jzintv_state = JZINTV_RESTART;
        return;
      }

      case JZINTV_RESTART:
      {
        iter = 1;
        now = elapsed(1);
        now = elapsed(0); 

        icyc   = 0;
        s_cnt  = 0;
        cycles = 0;
        next_cycles = 14934;    /* with cycles, or the first call runs to it */
        clock_base = 0;
        speed_resync(&(intv.speed));

        if (!intv.debugging)
            intv.debug.step_count = ~0U;

        paused = false;
        jzintv_state = JZINTV_RUNNING;
        return;
      }

      case JZINTV_RUNNING:
      {
        /* Paced by the clock, not the display. This loop is called once */
        /* per animation frame and runs one Intellivision frame, which  */
        /* was the console's speed only at 60 Hz: a 120 Hz display ran   */
        /* every game at double speed. So a refresh that finds the      */
        /* emulator more than half a frame ahead of real time runs      */
        /* nothing, and a stall (a hidden tab) is forgiven rather than  */
        /* raced through.                                               */
        {
            const double ahead = cycles - (elapsed(0) + clock_base);

            if (ahead > 14934 / 2)
                return;
            if (ahead < -4 * 14934)
                clock_base = cycles - elapsed(0);
        }

        if (cycles >= next_cycles && cycles - next_cycles > 5)
        {
            jzp_printf("cycles ahead: %lld %lld\n", (long long)cycles,
                        (long long)next_cycles);
        }
            
        while (cycles >= next_cycles)
            next_cycles += 14934;

        while (cycles < next_cycles) {
            uint64_t max_step = 5;
            int do_reset = intv.do_reset;

            if (intv.do_reload)
            {
                jzintv_state = JZINTV_RELOAD;
                return;
            }

            if (do_reset)
            {
                if (intv.do_reset == 2)
                    intv.do_reset = 0;
                max_step = 1000; /* arbitrary */
                intv.gfx.scrshot |= GFX_RESET;
                gfx_vid_enable(&(intv.gfx), 0);
                snd_play_silence(&(intv.snd));
                if (s_cnt == 40)
                    gfx_set_bord(&(intv.gfx), 0);
            } else
            {
                if (s_cnt > 140)
                {
                    break;
                } else if (s_cnt)
                {
                    s_cnt = 0;
                    periph_reset(intv.intv);
                }
                /* This is incredibly hackish, and is an outgrowth of my
                 * decoupled tick architecture.  */
                if (intv.cp1600.req_q.horizon > intv.cp1600.periph.now)
                    max_step =
                        (uint32_t)
                        (intv.cp1600.req_q.horizon - intv.cp1600.periph.now);
                else
                    max_step = 5;
                if (max_step > 20000) max_step = 20000;
                if (max_step < 5) max_step = 5;
            }
    #if 0
    jzp_printf("cpu.now = %-8d  stic.now = %-8d diff = %-8d step = %-8d\n", (int)intv.cp1600.periph.now, (int)intv.stic.stic_cr.now, (int)intv.cp1600.periph.now-(int)intv.stic.stic_cr.now, (int)max_step);
    #endif

            if (intv.do_pause != PAUSE_NOP)
            {
                const bool was_paused = paused;

                paused = intv.do_pause == PAUSE_TOG ? !paused
                       : intv.do_pause == PAUSE_OFF ? false : true;

                intv.do_pause = PAUSE_NOP;

                if (was_paused && !paused)
                    speed_resync(&(intv.speed));
                return;
            }

            if (intv.chg_evt_map)
            {
                event_change_active_map(&intv.event,
                                        (ev_map_change_req)intv.chg_evt_map);
                pad_reset_inputs(&intv.pad0);
                pad_reset_inputs(&intv.pad1);
                intv.chg_evt_map = 0;
            }

            if (paused)
            {
                intv.gfx.dirty = 1;
                gfx_stic_tick(&intv.gfx);
                intv.event.periph.tick(AS_PERIPH(&intv.event), 0);
                next_cycles = cycles + 14934;
                return;
            } else if (do_reset)
            {
                intv.gfx.dirty = 1;
                gfx_stic_tick(&intv.gfx);
                intv.event.periph.tick(AS_PERIPH(&intv.event), 10000);
                cycles += 10000;
                next_cycles = cycles + 14934;
                return;
            } else
            {
                intv.gfx.scrshot &= ~GFX_RESET;
                cycles += periph_tick(AS_PERIPH(intv.intv), max_step);
            }

            if (!intv.debugging && intv.debug.step_count == 0)
                intv.debug.step_count = ~0U;

            curr_time = get_time();

            if (!intv.debugging && !do_reset && (curr_time > disp_time + 1.0))
            {
                disp_time = curr_time;
                then  = now;
                now   = elapsed(0);
                rate  = (cycles / now);
                if (now - then > 0.01)
                {
                    irate = (cycles - icyc) / (now - then);
                    icyc  = cycles;

    #if 0
                    jzp_printf("Rate: [%6.2f%% %6.2f%%]  Drop Gfx:[%6.2f%% %6d] "
                           "Snd:[%6.2f%% %2d %6.3f]\n",
                            rate * 100., irate * 100.,
                            100. * intv.gfx.tot_dropped_frames / intv.gfx.tot_frames,
                            (int)intv.gfx.tot_dropped_frames,
                            100. * intv.snd.mixbuf.tot_drop / intv.snd.tot_frame,
                            (int)intv.snd.mixbuf.tot_drop,
                            (double)intv.snd.tot_dirty / intv.snd.tot_frame);
                    jzp_flush();
    #endif
                }

                /* Upstream reset cycles and the clock here every 60 s, to  */
                /* keep the rate above fresh, but not next_cycles: the next */
                /* call then ran a whole minute of console time at once.    */
                /* Players saw a frozen tab, and the game a minute ahead:   */
                /* the lamp "burning out at random". The rate is printed by */
                /* nobody here, so the reset is gone rather than fixed.     */
            }

            if (do_reset)
            {
                intv.cp1600.r[7] = 0x1000;
                gfx_vid_enable(&(intv.gfx), 0);
                s_cnt++;
            }
        }
        return;
      }
    }

    jzintv_state = JZINTV_RUNNING;
}


/* ------------------------------------------------------------------------ */
/*  START_ON_CLICK   -- Set a flag to allow emulator to start on a click.   */
/*                                                                          */
/*  In recent browsers, WebAudio can only be initialized from a direct      */
/*  interaction event.  Also, in general it seems nice to not start the     */
/*  until we get a click from the user.                                     */
/*                                                                          */
/*  See:  https://paulbakaus.com/tutorials/html5/web-audio-on-ios/          */
/* ------------------------------------------------------------------------ */
LOCAL void start_on_click(void)
{
    if (saw_click) return;

    /* Upstream unlocked WebAudio here through the SDL1 library's `SDL`  */
    /* object, which an SDL2 build does not define. SDL2's port resumes  */
    /* its own audio context on the first click or key by itself.       */

    saw_click = 1;

    return;
}

LOCAL EM_BOOL start_on_click_mouse(int eventType, 
                                   const EmscriptenMouseEvent *mouseEvent, 
                                   void *userData)
{
    UNUSED(eventType);
    UNUSED(mouseEvent);
    UNUSED(userData);
    start_on_click();
    return 0;
}
LOCAL EM_BOOL start_on_click_touch(int eventType, 
                                   const EmscriptenTouchEvent *touchEvent, 
                                   void *userData)
{
    UNUSED(eventType);
    UNUSED(touchEvent);
    UNUSED(userData);
    start_on_click();
    return 0;
}

/* "Needed" elsewhere... */
void dump_state(void)
{
    return;
}

/* ======================================================================== */
/*  This program is free software; you can redistribute it and/or modify    */
/*  it under the terms of the GNU General Public License as published by    */
/*  the Free Software Foundation; either version 2 of the License, or       */
/*  (at your option) any later version.                                     */
/*                                                                          */
/*  This program is distributed in the hope that it will be useful,         */
/*  but WITHOUT ANY WARRANTY; without even the implied warranty of          */
/*  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU       */
/*  General Public License for more details.                                */
/*                                                                          */
/*  You should have received a copy of the GNU General Public License along */
/*  with this program; if not, write to the Free Software Foundation, Inc., */
/*  51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.             */
/* ======================================================================== */
/*                 Copyright (c) 2018-+Inf, Joseph Zbiciak                  */
/* ======================================================================== */
