#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xft/Xft.h>

static void draw_spaced_text(Display *dpy, XftDraw *draw, XftColor *fg, XftFont *font, int x, int y, const char *str) {
    XGlyphInfo ext;
    XftTextExtentsUtf8(dpy, font, (FcChar8 *)"0", 1, &ext);
    int sp = ext.xOff;

    char tmp[128];
    strncpy(tmp, str, sizeof(tmp) - 1);
    tmp[sizeof(tmp) - 1] = '\0';

    char *p = tmp;
    while (*p) {
        if (*p == ' ') {
            x += sp;
            p++;
            continue;
        }
        char *end = strchr(p, ' ');
        int len = end ? (int)(end - p) : (int)strlen(p);
        XftDrawStringUtf8(draw, fg, font, x, y, (FcChar8 *)p, len);
        XftTextExtentsUtf8(dpy, font, (FcChar8 *)p, len, &ext);
        x += ext.xOff;
        p += len;
    }
}

int main(void) {
    Display *dpy = XOpenDisplay(NULL);
    if (!dpy) return 1;
    int scr = DefaultScreen(dpy);
    Window root = RootWindow(dpy, scr);

    XftFont *font = XftFontOpenName(dpy, scr, "Xony Fixed 12x24:pixelsize=20:antialias=false");
    if (!font) return 1;

    XGlyphInfo ext;
    const char *sample = "cpu00.000|0mem016384M0|000:000000.00";
    XftTextExtentsUtf8(dpy, font, (FcChar8 *)sample, strlen(sample), &ext);

    int w = ext.xOff + 24;
    int h = 28;
    int x = DisplayWidth(dpy, scr) - w - 16;
    int y = 16;

    XSetWindowAttributes wa = {0};
    wa.override_redirect = True;
    wa.background_pixel = 0xfff5ea;
    wa.border_pixel = 0x8b0000;

    Window win = XCreateWindow(dpy, root, x, y, w, h, 4,
        DefaultDepth(dpy, scr), CopyFromParent, DefaultVisual(dpy, scr),
        CWOverrideRedirect | CWBackPixel | CWBorderPixel, &wa);

    XSelectInput(dpy, win, ExposureMask);
    XMapRaised(dpy, win);

    XftDraw *draw = XftDrawCreate(dpy, win, DefaultVisual(dpy, scr), DefaultColormap(dpy, scr));
    XftColor fg;
    XftColorAllocName(dpy, DefaultVisual(dpy, scr), DefaultColormap(dpy, scr), "#8b0000", &fg);

    char buf[128] = {0};
    XEvent ev;

    for (;;) {
        while (XPending(dpy)) XNextEvent(dpy, &ev);

        double load = 0.0;
        FILE *f = fopen("/proc/loadavg", "r");
        if (f) {
            if (fscanf(f, "%lf", &load) != 1) load = 0.0;
            fclose(f);
        }

        long mt = 0, ma = 0;
        f = fopen("/proc/meminfo", "r");
        if (f) {
            char k[64]; long v;
            while (fscanf(f, "%63s %ld kB", k, &v) == 2) {
                if (!strcmp(k, "MemTotal:")) mt = v;
                else if (!strcmp(k, "MemAvailable:")) { ma = v; break; }
            }
            fclose(f);
        }

        time_t now = time(NULL);
        struct tm *tm = localtime(&now);
        snprintf(buf, sizeof(buf), "cpu %.2f | mem %ldM | %02d:%02d  %02d.%02d",
                 load, (mt - ma) / 1024, tm->tm_hour, tm->tm_min, tm->tm_mday, tm->tm_mon + 1);

        XClearWindow(dpy, win);

        int len = strlen(buf);
        XftTextExtentsUtf8(dpy, font, (FcChar8 *)"0", 1, &ext);
        int total_w = ext.xOff * len;
        int tx = (w - total_w) / 2;
        int ty = (h + font->ascent - font->descent) / 2;

        draw_spaced_text(dpy, draw, &fg, font, tx, ty, buf);

        XFlush(dpy);
        sleep(1);
    }
    return 0;
}
