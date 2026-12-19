/* hud.c — стильный HUD: скругления, прозрачность, свой шрифт */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <cairo.h>
#include <cairo-xlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <math.h>
#include <X11/Xutil.h>


double cpu_load(void);
double cpu_temp(void);
void   gpu_info(double *load, double *temp);
const char *weather_get(const char *city);

#define PANEL_W 360
#define PANEL_H 210
#define RADIUS  14.0

/* размеры текстовых буферов */
#define TBUF 16
#define DBUF 40
#define WBUF 64

/* точное имя семейства из fc-list */
#define FONT_NAME "Dihjauti Unicode"

#define COL_BG_A 0.82

void rounded_rect(cairo_t *cr, double x, double y, double w, double h, double r) {
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + r,     y + r,     r, M_PI, 1.5 * M_PI);
    cairo_arc(cr, x + w - r, y + r,     r, 1.5 * M_PI, 2 * M_PI);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, 0.5 * M_PI);
    cairo_arc(cr, x + r,     y + h - r, r, 0.5 * M_PI, M_PI);
    cairo_close_path(cr);
}

void styled_bar(cairo_t *cr, double x, double y, double w, double h,
                double pct, double fr, double fg, double fb) {
    double r = h / 2.0;
    /* фон бара */
    cairo_set_source_rgba(cr, 1, 1, 1, 0.12);
    rounded_rect(cr, x, y, w, h, r);
    cairo_fill(cr);
    /* заполнение */
    double fw = w * (pct / 100.0);
    if (fw > r * 2) {
        cairo_set_source_rgb(cr, fr, fg, fb);
        rounded_rect(cr, x, y, fw, h, r);
        cairo_fill(cr);
    } else if (fw > 0) {
        cairo_set_source_rgb(cr, fr, fg, fb);
        rounded_rect(cr, x, y, fw, h, fw / 2.0);
        cairo_fill(cr);
    }
}

void txt(cairo_t *cr, double x, double y, const char *s,
         double size, double r, double g, double b, int bold) {
    cairo_set_source_rgb(cr, r, g, b);
    cairo_select_font_face(cr, FONT_NAME, CAIRO_FONT_SLANT_NORMAL,
                           bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, size);
    cairo_move_to(cr, x, y);
    cairo_show_text(cr, s);
}

static unsigned long tcolor_out;

void render(cairo_t *cr) {
    /* фон: матовое стекло */
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgba(cr, 0, 0, 0, 0);
    cairo_paint(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);

    cairo_set_source_rgba(cr, 0.10, 0.11, 0.14, COL_BG_A);
    rounded_rect(cr, 0, 0, PANEL_W, PANEL_H, RADIUS);
    cairo_fill(cr);

    /* тонкая светлая рамка по контуру */
    cairo_set_source_rgba(cr, 1, 1, 1, 0.10);
    cairo_set_line_width(cr, 1.0);
    rounded_rect(cr, 0.5, 0.5, PANEL_W - 1, PANEL_H - 1, RADIUS);
    cairo_stroke(cr);

    /* мягкая подсветка сверху */
    cairo_pattern_t *glow = cairo_pattern_create_linear(0, 0, 0, 90);
    cairo_pattern_add_color_stop_rgba(glow, 0, 1, 1, 1, 0.08);
    cairo_pattern_add_color_stop_rgba(glow, 1, 1, 1, 1, 0.0);
    cairo_set_source(cr, glow);
    rounded_rect(cr, 0, 0, PANEL_W, PANEL_H, RADIUS);
    cairo_fill(cr);
    cairo_pattern_destroy(glow);

    /* время */
    char ts[TBUF], ds[DBUF];
    time_t now = time(NULL);
    struct tm *tm = localtime(&now);
    strftime(ts, TBUF, "%H:%M", tm);
    strftime(ds, DBUF, "%a, %d.%m.%Y", tm);

    txt(cr, 26, 56, ts, 40, 0.98, 0.98, 1.0, 1);
    txt(cr, 26, 80, ds, 14, 0.72, 0.74, 0.80, 0);

    /* данные */
    double cl = cpu_load(), ct = cpu_temp(), gl, gt;
    gpu_info(&gl, &gt);

    char v[TBUF];

    /* CPU */
    txt(cr, 26, 124, "CPU", 16, 0.65, 0.67, 0.74, 0);
    snprintf(v, TBUF, "%d%%", (int)(cl * 100.0 + 0.5));
    txt(cr, 78, 124, v, 17, 0.98, 0.98, 1.0, 1);
    if (ct > -100) {
        snprintf(v, TBUF, "%.0f C", ct);
        double r = ct < 60 ? 0.30 : ct < 78 ? 0.98 : 1.0;
        double g = ct < 60 ? 0.85 : ct < 78 ? 0.76 : 0.36;
        double b = ct < 60 ? 0.48 : ct < 78 ? 0.30 : 0.36;
        txt(cr, 128, 124, v, 14, r, g, b, 0);
    } else
        txt(cr, 128, 124, "n/a", 14, 0.5, 0.5, 0.55, 0);
    styled_bar(cr, 196, 110, 140, 12, cl * 100.0, 0.30, 0.85, 0.50);

    /* GPU */
    txt(cr, 26, 156, "GPU", 16, 0.65, 0.67, 0.74, 0);
    if (gl >= 0) {
        snprintf(v, TBUF, "%d%%", (int)(gl + 0.5));
        txt(cr, 78, 156, v, 17, 0.98, 0.98, 1.0, 1);
    } else
        txt(cr, 78, 156, "--", 17, 0.98, 0.98, 1.0, 1);
    if (gt > -100) {
        snprintf(v, TBUF, "%.0f C", gt);
        double r = gt < 60 ? 0.30 : gt < 78 ? 0.98 : 1.0;
        double g = gt < 60 ? 0.80 : gt < 78 ? 0.76 : 0.36;
        double b = gt < 60 ? 0.95 : gt < 78 ? 0.30 : 0.36;
        txt(cr, 128, 156, v, 14, r, g, b, 0);
    } else
        txt(cr, 128, 156, "n/a", 14, 0.5, 0.5, 0.55, 0);
    styled_bar(cr, 196, 142, 140, 12, gl < 0 ? 0 : gl, 0.30, 0.62, 0.95);

    /* погода */
    txt(cr, 26, 192, weather_get("Volgograd"), 14, 0.55, 0.75, 1.0, 0);
}

int main(void) {
    Display *d = XOpenDisplay(NULL);
    if (!d) { fprintf(stderr, "no X display\n"); return 1; }
    int scr = DefaultScreen(d);

    /* пробуем 32-битный визуал — без него прозрачность не заработает */
    XVisualInfo vi;
    Visual *vis = DefaultVisual(d, scr);
    Colormap cmap = DefaultColormap(d, scr);
    int depth = DefaultDepth(d, scr);
    if (XMatchVisualInfo(d, scr, 32, TrueColor, &vi)) {
        vis = vi.visual;
        depth = 32;
        cmap = XCreateColormap(d, RootWindow(d, scr), vis, AllocNone);
    }

    XSetWindowAttributes a;
    memset(&a, 0, sizeof a);
    a.colormap = cmap;
    a.background_pixel = 0;
    a.border_pixel = 0;
    a.event_mask = ExposureMask;

    Window w = XCreateWindow(d, RootWindow(d, scr), 0, 0, PANEL_W, PANEL_H, 0,
                             depth, InputOutput, vis,
                             CWBackPixel | CWBorderPixel | CWEventMask | CWColormap, &a);

    Atom at = XInternAtom(d, "_NET_WM_WINDOW_TYPE", False);
    Atom desk = XInternAtom(d, "_NET_WM_WINDOW_TYPE_DESKTOP", False);
    XChangeProperty(d, w, at, XA_ATOM, 32, PropModeReplace, (unsigned char *)&desk, 1);

    at = XInternAtom(d, "_NET_WM_STATE", False);
    Atom st[2] = { XInternAtom(d, "_NET_WM_STATE_BELOW", False),
                   XInternAtom(d, "_NET_WM_STATE_STICKY", False) };
    XChangeProperty(d, w, at, XA_ATOM, 32, PropModeReplace, (unsigned char *)st, 2);

    XMapWindow(d, w);
    int sw = DisplayWidth(d, scr), sh = DisplayHeight(d, scr);
    XMoveWindow(d, w, sw / 2 + 260, (sh - PANEL_H) / 2);


    cairo_surface_t *surf = cairo_xlib_surface_create(d, w, vis, PANEL_W, PANEL_H);
    cairo_t *cr = cairo_create(surf);

    for (;;) {
        while (XPending(d)) {
            XEvent ev;
            XNextEvent(d, &ev);
        }
        render(cr);
        cairo_surface_flush(surf);
        XFlush(d);
        sleep(1);
    }
}

