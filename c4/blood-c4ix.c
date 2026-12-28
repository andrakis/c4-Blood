// blood-c4ix.c -- on C4IX the display is the desktop's, which gives it way
// to the game until the game ends (include/display.h): blood-gui.c asks
// first. As Shadow Warrior's sw-c4ix.c.
// With -window, or when a program that does not give way has the display,
// the game plays in the Terminal window it was started from instead
// (window.h): 8-bit frames the desktop scales. A game asks to be served
// sooner and longer than the rest, and runs on CPU 0 unless it was pinned
// (the kernel's sched_softpin).
//
// Two buffers: the desktop reads the one it was given when it next draws,
// and says so (WIN_FRAME); until then a newer frame waits in the other, and
// only the newest is sent. The game never waits on the window.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "display.h"
#include "window.h"
#include <unistd.h>
#include "blood-plat.h"
#include <c4games.h>     // c4_gamedir: a user's saves in ~/.local/share/games (plan-nonroot NR9)

int unice (int id, int nice);		// libc4ix (c4ix_user.h)
enum { DK_NICE = -5 };

int dk_take (void) { unice (0, DK_NICE); return udisplay_take (0); }
void dk_give (void) { udisplay_give (); }

static char *fbuf[2];
static int fsize[2];
static int fw[2], fh[2];
static int *fpal[2];
static int sent, waiting, pending, closed;

int dk_win_open (void)
{
	int i;
	unice (0, DK_NICE);
	for (i = 0; i < 2; i++)
		if (!(fpal[i] = (int *)calloc (256, sizeof (int))))
			return 0;
	return win_open ("Blood");
}

static void send_frame (int b)
{
	win_fb (fbuf[b], fw[b], fh[b], fw[b], fpal[b]);
	win_present ();
	sent = b;
	waiting = 1;
}

void dk_win_draw (uint8_t *pixels, int w, int h, int *pal)
{
	int b;
	if (closed)
		return;
	// the buffer the desktop is not reading
	b = waiting ? 1 - sent : sent;
	if (fsize[b] < w * h)
	{
		free (fbuf[b]);
		if (!(fbuf[b] = (char *)malloc (w * h)))
		{
			fsize[b] = 0;
			return;
		}
		fsize[b] = w * h;
	}
	memcpy (fbuf[b], pixels, w * h);
	memcpy (fpal[b], pal, 256 * sizeof (int));
	fw[b] = w;
	fh[b] = h;
	if (waiting)
		pending = 1;
	else
		send_frame (b);
}

// the window's next key, as a browser keyCode and whether it went down:
// 1, 0 for none waiting, -1 once the window has closed
int dk_win_key (int *code, int *down)
{
	int ev[3], k;
	if (closed)
		return 0 - 1;
	while (1)
	{
		k = win_poll (ev);
		if (k == WIN_NONE)
			return 0;
		if (k < 0)
		{
			closed = 1;
			return 0 - 1;
		}
		if (k == WIN_FRAME)
		{
			// the desktop has drawn what it had: the newer frame, if any
			waiting = 0;
			if (pending)
			{
				pending = 0;
				send_frame (1 - sent);
			}
			continue;
		}
		if (k == WIN_KEY || k == WIN_KEYUP)
		{
			*code = ev[0];
			*down = k == WIN_KEY;
			return 1;
		}
	}
}

void dk_win_close (void)
{
	if (!closed)
	{
		win_close ();
		closed = 1;
	}
}

static int bp_found (const char *name)
{
	FILE *f;
	if ((f = fopen (name, "rb")) == 0)
		return 0;
	fclose (f);
	return 1;
}

#ifdef C4BLOOD_REG
// bloodreg, the registered game (Blood 1.11), plays the person's own
// files: where BLOOD.RFF is, here (a test's run directory) or else in
// /home/blood or /home, where the page's Uploads put them. Their files
// bring their own setup, or c4's is put beside them: the effects on the
// card, the music on its OPL (c4/BLOOD.CFG, /usr/games/blood's).
static void bp_setup (void)
{
	FILE *in, *out;
	char buf[1024];
	int n;
	if (bp_found ("BLOOD.CFG") || (in = fopen ("/usr/games/blood/BLOOD.CFG", "rb")) == 0)
		return;
	if ((out = fopen ("BLOOD.CFG", "wb")) != 0) {
		while ((n = fread (buf, 1, sizeof buf, in)) > 0)
			fwrite (buf, 1, n, out);
		fclose (out);
	}
	fclose (in);
}

void bp_chdir (void)
{
	if (bp_found ("BLOOD.RFF") || (chdir ("/home/blood") == 0 && bp_found ("BLOOD.RFF")) ||
	    (chdir ("/home") == 0 && bp_found ("BLOOD.RFF"))) {
		bp_setup ();
		return;
	}
	printf ("bloodreg plays your own Blood 1.11 (the registered game): put its files --\n"
		"BLOOD.RFF, GUI.RFF, SOUNDS.RFF, BLOOD.INI, SURFACE.DAT, TABLES.DAT, VOXEL.DAT\n"
		"and the TILES*.ART files -- in /home/blood (the page's Uploads, or FTP),\n"
		"then start it again. Blood 1.00 needs Monolith's 1.11 upgrade first (r0011.exe).\n");
	exit (1);
}
#else
// the game reads its files from the current directory: C4IX's Go menu
// starts it in a Terminal, wherever that is, so it goes to its own,
// /usr/games/blood, unless the directory it is in has the game
void bp_chdir (void)
{
	// (anyone but root: ~/.local/share/games/blood: c4_gamedir, plan-nonroot NR9)
	if (!bp_found ("BLOOD.RFF"))
		chdir (c4_gamedir ("blood"));
}
#endif
