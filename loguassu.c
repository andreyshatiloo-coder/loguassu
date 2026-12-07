#include <assert.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <X11/X.h>
#include <X11/Xft/Xft.h>
#include <X11/Xlib-xcb.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <xcb/res.h>

#define DRW_IMPLEMENTATION
#include "drw.h"

typedef struct Client {
char *name;
Window id;
pid_t pid;
struct Client *next;
} Client;

typedef struct Container {
Window frame;
Drw *title_drw;
Client *clients;
short int allow_config_req;
short int hidden;
struct Container *next;
struct Container *prev;
} Container;

typedef struct Cursors {
Cursor left_ptr;
Cursor crosshair;
Cursor fleur;
Cursor sizing;
} Cursors;

typedef struct WM {
Container *containers;
Drw *menu_drw;
Clr *menu_color;
Clr *menu_color_f;
Clr *title_color;
Clr *title_color_f;
Fnt *menu_font;
Window menu_win;
Window swipe_win;
Display *dpy;
xcb_connection_t *xcb_con;
int screen;
int sw;
int sh;
Window root;
Cursors cursors;
KeyCode fkey;
KeyCode rkey;
KeyCode akey;
} WM;

#include "config.h"

#if OUTER_BORDER
#define FRAME_BORDER BORDER_WIDTH
#define FRAME_GAP    GAP_WIDTH
#else
#define FRAME_BORDER 0
#define FRAME_GAP    0
#endif

static const char *main_menu_items[] = {
"New",
"Shape",
"Move",
"Delete",
"Hide",
	"Exit",
};

enum { MENU_NEW, MENU_RESHAPE, MENU_MOVE, MENU_DELETE, MENU_HIDE, MENU_EXIT };

void handle_event(WM *wm, XEvent *ev);

int error_handler(Display *dpy, XErrorEvent *e)
{
(void)dpy;
(void)e;
return 0;
}

void child_handler(int sig)
{
(void)sig;
while (waitpid(-1, NULL, WNOHANG) > 0);
}

Client *find_window_in_container(Container *con, Window win)
{
for (Client *c = con->clients; c; c = c->next)
if (c->id == win)
return c;
return NULL;
}

Client *find_window(WM *wm, Window win)
{
Client *cli;
for (Container *c = wm->containers; c; c = c->next)
if ((cli = find_window_in_container(c, win)))
return cli;
return NULL;
}

Container *find_container(WM *wm, Window win)
{
for (Container *c = wm->containers; c; c = c->next) {
if (c->frame == win || find_window_in_container(c, win))
return c;
}
return NULL;
}

Container *get_current(WM *wm)
{
for (Container *c = wm->containers; c; c = c->next)
if (!c->hidden)
return c;
return NULL;
}

int n_hidden(WM *wm)
{
int n = 0;
for (Container *c = wm->containers; c; c = c->next)
if (c->hidden && c->clients && c->clients->id != None)
n++;
return n;
}

int n_cont(WM *wm)
{
int n = 0;
for (Container *c = wm->containers; c; c = c->next)
n++;
return n;
}

void draw_titlebar(WM *wm, Container *c, int focused)
{
Window _d;
int x, y;
unsigned int w, h, _u;
if (!c || c->frame == None) return;
if (!XGetGeometry(wm->dpy, c->frame, &_d, &x, &y, &w, &h, &_u, &_u)) return;
int tw = (int)w - FRAME_GAP * 2;
int th = TITLE_HEIGHT;
if (tw <= TITLE_HEIGHT) return;
if (c->title_drw) drw_free(c->title_drw);
c->title_drw = drw_create(wm->dpy, wm->screen, c->frame, tw, th);
if (!c->title_drw) return;
drw_setfontset(c->title_drw, wm->menu_font);
drw_setscheme(c->title_drw, focused ? wm->title_color_f : wm->title_color);
drw_rect(c->title_drw, 0, 0, tw, th, 1, 1);
const char *raw = (c->clients && c->clients->name) ? c->clients->name : "rc";
char title[256];
if (strstr(raw, "Firefox") || strstr(raw, "firefox")) {
strcpy(title, "Firefox");
} else {
int k = 0;
for (; raw[k] && k < 255; k++) {
unsigned char ch = (unsigned char)raw[k];
title[k] = (ch >= 32 && ch <= 126) ? raw[k] : ' ';
}
title[k] = 0;
}
#if CLOSE_BUTTON
drw_text(c->title_drw, 0, 2, tw - TITLE_HEIGHT, TITLE_HEIGHT - 2, 8, title, 0);
XSetForeground(wm->dpy, c->title_drw->gc, focused ? wm->title_color_f[ColFg].pixel : wm->title_color[ColFg].pixel);
XSetLineAttributes(wm->dpy, c->title_drw->gc, 2, LineSolid, CapProjecting, JoinMiter);
int p = 5;
XDrawLine(wm->dpy, c->title_drw->drawable, c->title_drw->gc, tw - TITLE_HEIGHT + p, p + 1, tw - p - 1, TITLE_HEIGHT - p);
XDrawLine(wm->dpy, c->title_drw->drawable, c->title_drw->gc, tw - TITLE_HEIGHT + p, TITLE_HEIGHT - p, tw - p - 1, p + 1);
#else
drw_text(c->title_drw, 0, 2, tw, TITLE_HEIGHT - 2, 8, title, 0);
#endif
drw_map(c->title_drw, c->frame, FRAME_GAP, FRAME_GAP, tw, th);
}

void layout_frame(WM *wm, Container *c, int x, int y, unsigned int w, unsigned int h)
{
if (!c || c->frame == None) return;
if (w < MIN_WINDOW_SIZE) w = MIN_WINDOW_SIZE;
if (h < MIN_WINDOW_SIZE) h = MIN_WINDOW_SIZE;

XMoveResizeWindow(wm->dpy, c->frame, x, y, w, h);

int cy = FRAME_GAP + TITLE_HEIGHT;
int cw = (int)w - (FRAME_GAP + BORDER_WIDTH) * 2;
int ch = (int)h - cy - FRAME_GAP - BORDER_WIDTH * 2;
if (cw < 1) cw = 1;
if (ch < 1) ch = 1;

for (Client *cli = c->clients; cli; cli = cli->next) {
if (cli->id != None) {
XMoveResizeWindow(wm->dpy, cli->id, FRAME_GAP, cy, cw, ch);
XConfigureEvent ce = {
.type = ConfigureNotify,
.display = wm->dpy,
.event = cli->id,
.window = cli->id,
.x = x + FRAME_GAP + BORDER_WIDTH,
.y = y + cy + BORDER_WIDTH,
.width = cw,
.height = ch,
.border_width = BORDER_WIDTH,
.above = None,
.override_redirect = False
};
XSendEvent(wm->dpy, cli->id, False, StructureNotifyMask, (XEvent *)&ce);
}
}
}

void restore_focus(WM *wm)
{
int first = 1;
for (Container *con = wm->containers; con; con = con->next) {
Client *c = con->clients;
if (!c || c->id == None || con->frame == None)
continue;

if (!con->hidden) {
XGrabButton(wm->dpy, AnyButton, AnyModifier, c->id, False,
ButtonPressMask, GrabModeAsync, GrabModeSync, None, None);
for (Client *sub = c->next; sub; sub = sub->next)
if (sub->id != None)
XUnmapWindow(wm->dpy, sub->id);

XMapWindow(wm->dpy, con->frame);
XMapWindow(wm->dpy, c->id);

if (first) {
XRaiseWindow(wm->dpy, con->frame);
XSetInputFocus(wm->dpy, c->id, RevertToPointerRoot, CurrentTime);
XUngrabButton(wm->dpy, AnyButton, AnyModifier, c->id);
XSetWindowBorder(wm->dpy, con->frame, BORDER_FOCUS);
XSetWindowBorder(wm->dpy, c->id, BORDER_FOCUS);
draw_titlebar(wm, con, 1);
first = 0;
} else {
XSetWindowBorder(wm->dpy, con->frame, BORDER_NORMAL);
XSetWindowBorder(wm->dpy, c->id, BORDER_NORMAL);
draw_titlebar(wm, con, 0);
}
} else {
XUnmapWindow(wm->dpy, con->frame);
}
}
if (first)
XSetInputFocus(wm->dpy, wm->root, RevertToPointerRoot, CurrentTime);
}

void focus_container(WM *wm, Container *c)
{
if (!c)
return;
c->hidden = 0;

if (wm->containers != c) {
if (c->prev) c->prev->next = c->next;
if (c->next) c->next->prev = c->prev;
c->prev = NULL;
c->next = wm->containers;
if (wm->containers) wm->containers->prev = c;
wm->containers = c;
}
restore_focus(wm);
}

void focus_by_idx(WM *wm, int n)
{
for (Container *c = wm->containers; c; c = c->next) {
if (!n--) {
focus_container(wm, c);
return;
}
}
}

Window select_win(WM *wm)
{
XEvent ev;
Window sel = None;

XGrabPointer(wm->dpy, wm->root, True, ButtonPressMask,
GrabModeAsync, GrabModeAsync, None, wm->cursors.crosshair, CurrentTime);

for (int done = 0; !done;) {
XSync(wm->dpy, False);
XNextEvent(wm->dpy, &ev);
if (ev.type == ButtonPress) {
if (ev.xbutton.button == Button3)
sel = ev.xbutton.subwindow;
done = 1;
} else {
handle_event(wm, &ev);
}
}

XUngrabPointer(wm->dpy, CurrentTime);
return sel;
}

void move_container(WM *wm, Container *c)
{
XEvent ev;
int x, y, dx, dy, _d;
unsigned int w, h, _u;
Window _w;

XGetGeometry(wm->dpy, c->frame, &_w, &x, &y, &w, &h, &_u, &_u);
XMoveResizeWindow(wm->dpy, wm->swipe_win, x, y, w, h);
XMapRaised(wm->dpy, wm->swipe_win);
XQueryPointer(wm->dpy, wm->swipe_win, &_w, &_w, &_d, &_d, &dx, &dy, &_u);

XGrabPointer(wm->dpy, wm->root, True,
PointerMotionMask | ButtonPressMask | ButtonReleaseMask,
GrabModeAsync, GrabModeAsync, None, wm->cursors.fleur, CurrentTime);

for (int done = 0; !done;) {
XSync(wm->dpy, False);
XNextEvent(wm->dpy, &ev);
switch (ev.type) {
case MotionNotify:
x = ev.xbutton.x_root - dx;
y = ev.xbutton.y_root - dy;
XMoveWindow(wm->dpy, wm->swipe_win, x, y);
break;
case ButtonPress:
goto clean;
case ButtonRelease:
done = 1;
break;
default:
handle_event(wm, &ev);
}
}

XMoveWindow(wm->dpy, c->frame, x, y);
focus_container(wm, c);

clean:
XUnmapWindow(wm->dpy, wm->swipe_win);
XUngrabPointer(wm->dpy, CurrentTime);
}

void reshape_container(WM *wm, Container *c)
{
XEvent ev;
int fx = 0, fy = 0, x = 0, y = 0, reshaping = 0;
int w = MIN_WINDOW_SIZE, h = MIN_WINDOW_SIZE;

XGrabPointer(wm->dpy, wm->root, True,
PointerMotionMask | ButtonPressMask | ButtonReleaseMask,
GrabModeAsync, GrabModeAsync, None, wm->cursors.sizing, CurrentTime);

for (int done = 0; !done;) {
XSync(wm->dpy, False);
XNextEvent(wm->dpy, &ev);
switch (ev.type) {
case MotionNotify:
if (reshaping) {
x = ev.xbutton.x_root < fx ? ev.xbutton.x_root : fx;
y = ev.xbutton.y_root < fy ? ev.xbutton.y_root : fy;
w = abs(ev.xbutton.x_root - fx) + 1;
h = abs(ev.xbutton.y_root - fy) + 1;
XMoveResizeWindow(wm->dpy, wm->swipe_win, x, y, w, h);
}
break;
case ButtonRelease:
if (reshaping)
done = 1;
break;
case ButtonPress:
if (ev.xbutton.button != Button3)
goto clean;
fx = x = ev.xbutton.x_root;
fy = y = ev.xbutton.y_root;
reshaping = 1;
XMoveResizeWindow(wm->dpy, wm->swipe_win, x, y, 1, 1);
XMapRaised(wm->dpy, wm->swipe_win);
break;
default:
handle_event(wm, &ev);
}
}

if (w < MIN_WINDOW_SIZE) w = MIN_WINDOW_SIZE;
if (h < MIN_WINDOW_SIZE) h = MIN_WINDOW_SIZE;

layout_frame(wm, c, x, y, w, h);
draw_titlebar(wm, c, c == get_current(wm));

clean:
XUnmapWindow(wm->dpy, wm->swipe_win);
XUngrabPointer(wm->dpy, CurrentTime);
}

void fullscreen_container(WM *wm, Container *c)
{
XEvent ev;
XSetWindowBorderWidth(wm->dpy, c->frame, 0);
XSetWindowBorderWidth(wm->dpy, c->clients->id, 0);
XMoveResizeWindow(wm->dpy, c->frame, 0, 0, wm->sw, wm->sh);
XMoveResizeWindow(wm->dpy, c->clients->id, 0, 0, wm->sw, wm->sh);

for (;;) {
XSync(wm->dpy, False);
XNextEvent(wm->dpy, &ev);
if (ev.type == KeyPress && ev.xkey.state == MODMASK && wm->fkey == ev.xkey.keycode) {
XSetWindowBorderWidth(wm->dpy, c->frame, FRAME_BORDER);
XSetWindowBorderWidth(wm->dpy, c->clients->id, BORDER_WIDTH);
reshape_container(wm, c);
restore_focus(wm);
return;
}
handle_event(wm, &ev);
}
}
void property_change(WM *wm, XEvent *ev)
{
XTextProperty prop;
Client *c = find_window(wm, ev->xproperty.window);
if (!c)
return;

free(c->name);
if (XGetWMName(wm->dpy, c->id, &prop) && prop.value) {
c->name = strndup((char *)prop.value, prop.nitems);
XFree(prop.value);
} else {
c->name = NULL;
}

Container *con = find_container(wm, ev->xproperty.window);
if (con)
draw_titlebar(wm, con, con == get_current(wm));
}

void redraw_client(WM *wm, Client *c)
{
Window _d;
int x, y;
unsigned int w, h, _u;

if (c && XGetGeometry(wm->dpy, c->id, &_d, &x, &y, &w, &h, &_u, &_u)) {
XMoveResizeWindow(wm->dpy, c->id, x, y, w > 1 ? w - 1 : 1, h);
XMoveResizeWindow(wm->dpy, c->id, x, y, w, h);
}
}

int managed(WM *wm, Window win)
{
return find_window(wm, win) != NULL;
}

void attach_frame(WM *wm, Container *c, Window win)
{
Window _d;
int x, y;
unsigned int w, h, _u;

if (!XGetGeometry(wm->dpy, win, &_d, &x, &y, &w, &h, &_u, &_u))
return;
if (w < MIN_WINDOW_SIZE) w = MIN_WINDOW_SIZE;
if (h < MIN_WINDOW_SIZE) h = MIN_WINDOW_SIZE;

unsigned int fw = w + (FRAME_GAP + BORDER_WIDTH) * 2;
unsigned int fh = h + TITLE_HEIGHT + FRAME_GAP * 2 + BORDER_WIDTH * 2;

c->frame = XCreateSimpleWindow(wm->dpy, wm->root, x, y, fw, fh,
FRAME_BORDER, BORDER_NORMAL, FRAME_BG_COLOR);
XSelectInput(wm->dpy, c->frame,
ButtonPressMask | ExposureMask | SubstructureRedirectMask | SubstructureNotifyMask);

XSetWindowBorderWidth(wm->dpy, win, BORDER_WIDTH);
XSetWindowBorder(wm->dpy, win, BORDER_NORMAL);
XReparentWindow(wm->dpy, win, c->frame, FRAME_GAP, FRAME_GAP + TITLE_HEIGHT);
layout_frame(wm, c, x, y, fw, fh);
}

void new_container(WM *wm, Window win, char *name, pid_t pid, short int allow_config_req, short int hidden)
{
Container *c = calloc(1, sizeof(Container));
Client *cli = calloc(1, sizeof(Client));
assert(c && cli);

c->frame = None;
c->next = wm->containers;
if (wm->containers)
wm->containers->prev = c;
wm->containers = c;

c->allow_config_req = allow_config_req;
c->hidden = hidden;
c->clients = cli;

cli->id = win;
cli->name = name;
cli->pid = pid;

if (win != None)
attach_frame(wm, c, win);
}

pid_t get_parent_pid(pid_t p)
{
unsigned int v = 0;
char buf[64];
snprintf(buf, sizeof(buf), "/proc/%u/stat", (unsigned)p);
FILE *f = fopen(buf, "r");
if (!f)
return 0;
if (fscanf(f, "%*u %*s %*c %u", &v) != 1)
v = 0;
fclose(f);
return (pid_t)v;
}

int is_desc_process(pid_t p, pid_t c)
{
while (p != c && c > 0)
c = get_parent_pid(c);
return c > 0;
}

pid_t get_window_pid(WM *wm, Window w)
{
int result = 0;
xcb_res_client_id_spec_t spec = { .client = w, .mask = XCB_RES_CLIENT_ID_MASK_LOCAL_CLIENT_PID };
xcb_res_query_client_ids_cookie_t cookie = xcb_res_query_client_ids(wm->xcb_con, 1, &spec);
xcb_res_query_client_ids_reply_t *reply = xcb_res_query_client_ids_reply(wm->xcb_con, cookie, NULL);

if (!reply)
return 0;

xcb_res_client_id_value_iterator_t it = xcb_res_query_client_ids_ids_iterator(reply);
for (; it.rem; xcb_res_client_id_value_next(&it)) {
if (it.data->spec.mask & XCB_RES_CLIENT_ID_MASK_LOCAL_CLIENT_PID) {
result = *(uint32_t *)xcb_res_client_id_value_value(it.data);
break;
}
}
free(reply);
return result > 0 ? result : 0;
}

int try_manage_from_new(WM *wm, Window win, pid_t pid, char *name)
{
if (pid == 0)
return 0;

for (Container *c = wm->containers; c; c = c->next) {
if (c->clients->id == None && (c->clients->pid == pid || is_desc_process(c->clients->pid, pid))) {
c->clients->id = win;
c->clients->name = name;
attach_frame(wm, c, win);
reshape_container(wm, c);
focus_container(wm, c);
return 1;
}
}
return 0;
}

void manage(WM *wm, Window win)
{
XTextProperty prop;
pid_t pid = get_window_pid(wm, win);
char *name = NULL;

if (XGetWMName(wm->dpy, win, &prop) && prop.value) {
name = strndup((char *)prop.value, prop.nitems);
XFree(prop.value);
}

XGrabButton(wm->dpy, AnyButton, AnyModifier, win, False,
ButtonPressMask, GrabModeAsync, GrabModeSync, None, None);
XSelectInput(wm->dpy, win, PointerMotionMask | PropertyChangeMask);
XSetWindowBorder(wm->dpy, win, BORDER_NORMAL);
XSetWindowBorderWidth(wm->dpy, win, BORDER_WIDTH);

if (try_manage_from_new(wm, win, pid, name))
return;

new_container(wm, win, name, pid, 1, 0);
restore_focus(wm);
}

void map_requested(WM *wm, XEvent *ev)
{
XWindowAttributes wa;
XMapRequestEvent *e = &ev->xmaprequest;
if (!XGetWindowAttributes(wm->dpy, e->window, &wa) || wa.override_redirect || managed(wm, e->window))
return;
manage(wm, e->window);
}

void remove_null_container(WM *wm, Container *c)
{
if (c->title_drw)
drw_free(c->title_drw);
if (c->frame != None)
XDestroyWindow(wm->dpy, c->frame);

if (c->prev) c->prev->next = c->next;
if (c->next) c->next->prev = c->prev;
if (wm->containers == c) wm->containers = c->next;
free(c);
}

void unmanage(WM *wm, Container *c, Window win)
{
Client *prev = NULL;
for (Client *cli = c->clients; cli; cli = cli->next) {
if (cli->id == win) {
if (prev) prev->next = cli->next;
else c->clients = cli->next;
free(cli->name);
free(cli);
break;
}
prev = cli;
}
if (!c->clients)
remove_null_container(wm, c);
restore_focus(wm);
}

void destroy_notify(WM *wm, XEvent *ev)
{
Container *c = find_container(wm, ev->xdestroywindow.window);
if (c)
unmanage(wm, c, ev->xdestroywindow.window);
}

void hide(WM *wm, Window win)
{
Container *c = find_container(wm, win);
if (c) {
XSetInputFocus(wm->dpy, wm->root, RevertToPointerRoot, CurrentTime);
c->hidden = 1;
restore_focus(wm);
}
}

void unhide_by_idx(WM *wm, int n)
{
for (Container *c = wm->containers; c; c = c->next) {
if (c->hidden && --n == 0) {
c->hidden = 0;
focus_container(wm, c);
return;
}
}
}
static void draw_menu_separators(WM *wm, unsigned int w, unsigned int h, int count)
{
#if MENU_SEPARATORS
XSetForeground(wm->dpy, wm->menu_drw->gc, MENU_BORDER_COLOR);
for (int k = 1; k < count; k++)
XDrawLine(wm->dpy, wm->menu_drw->drawable, wm->menu_drw->gc, 0, h * k, w, h * k);
#endif
}

int draw_main_menu(WM *wm, int cur_y, int cur_x, int w, int h, int n_hid)
{
int r = -1;
int total = 6 + n_hid;
int in_menu = cur_x >= 0 && cur_x < w && cur_y >= 0 && cur_y < h * total;

drw_setscheme(wm->menu_drw, wm->menu_color);
drw_rect(wm->menu_drw, 0, 0, w, h * total, 1, 1);

int j = 0;
for (; j < 6; j++) {
int hover = in_menu && cur_y >= h * j && cur_y < h * (j + 1);
drw_setscheme(wm->menu_drw, hover ? wm->menu_color_f : wm->menu_color);
if (hover) r = j;
drw_text(wm->menu_drw, 0, h * j, w, h, 8, main_menu_items[j], 0);
}

for (Container *c = wm->containers; c; c = c->next) {
if (c->hidden && c->clients && c->clients->id != None) {
int hover = in_menu && cur_y >= h * j && cur_y < h * (j + 1);
drw_setscheme(wm->menu_drw, hover ? wm->menu_color_f : wm->menu_color);
if (hover) r = j;
drw_text(wm->menu_drw, 0, h * j, w, h, 8, c->clients->name ? c->clients->name : "window", 0);
j++;
}
}

draw_menu_separators(wm, w, h, total);
drw_map(wm->menu_drw, wm->menu_win, 0, 0, w, h * total);
return r;
}

int draw_container_menu(WM *wm, int cur_y, int cur_x, int w, int h, int nc)
{
int r = -1;
int in_menu = cur_x >= 0 && cur_x < w && cur_y >= 0 && cur_y < h * nc;

drw_setscheme(wm->menu_drw, wm->menu_color);
drw_rect(wm->menu_drw, 0, 0, w, h * nc, 1, 1);

int j = 0;
for (Container *c = wm->containers; c; c = c->next) {
int hover = in_menu && cur_y >= h * j && cur_y < h * (j + 1);
drw_setscheme(wm->menu_drw, hover ? wm->menu_color_f : wm->menu_color);
if (hover) r = j;
const char *label = (c->clients && c->clients->name) ? c->clients->name : "window";
drw_text(wm->menu_drw, 0, h * j, w, h, 8, label, 0);
j++;
}

draw_menu_separators(wm, w, h, nc);
drw_map(wm->menu_drw, wm->menu_win, 0, 0, w, h * nc);
return r;
}

static void calc_menu_pos(WM *wm, int *x, int *y, unsigned int w, unsigned int mh)
{
#if MENU_ANCHOR == 1
*x -= (int)w / 2;
#elif MENU_ANCHOR == 2
*x -= (int)w / 2;
*y -= (int)mh / 2;
#elif MENU_ANCHOR == 3
*x -= (int)w;
#elif MENU_ANCHOR == 4
*y -= (int)mh;
#endif
if (*x + (int)w + BORDER_WIDTH * 2 > wm->sw) *x = wm->sw - (int)w - BORDER_WIDTH * 2;
if (*y + (int)mh + BORDER_WIDTH * 2 > wm->sh) *y = wm->sh - (int)mh - BORDER_WIDTH * 2;
if (*x < 0) *x = 0;
if (*y < 0) *y = 0;
}
void main_menu(WM *wm, int x, int y)
{
unsigned int w = 0, h = 0;
int sel = -1, n_hid = n_hidden(wm);
XEvent ev;

drw_font_getexts(wm->menu_font, MENU_LENGTH, sizeof(MENU_LENGTH) - 1, &w, &h);
h += 6;

calc_menu_pos(wm, &x, &y, w, h * (6 + n_hid));
XMoveResizeWindow(wm->dpy, wm->menu_win, x, y, w, h * (6 + n_hid));
XMapRaised(wm->dpy, wm->menu_win);
drw_resize(wm->menu_drw, w, h * (6 + n_hid));
draw_main_menu(wm, -1, -1, w, h, n_hid);

XGrabPointer(wm->dpy, wm->menu_win, False,
PointerMotionMask | ButtonPressMask | ButtonReleaseMask,
GrabModeAsync, GrabModeAsync, None, wm->cursors.left_ptr, CurrentTime);

for (int done = 0; !done;) {
XSync(wm->dpy, False);
XNextEvent(wm->dpy, &ev);
switch (ev.type) {
case ButtonPress:
case ButtonRelease:
done = 1;
break;
case MotionNotify:
n_hid = n_hidden(wm);
sel = draw_main_menu(wm, ev.xmotion.y, ev.xmotion.x, w, h, n_hid);
break;
default:
handle_event(wm, &ev);
}
}

XUnmapWindow(wm->dpy, wm->menu_win);
XUngrabPointer(wm->dpy, CurrentTime);

Window win;
Container *c;
switch (sel) {
case MENU_NEW: {
pid_t pid = fork();
if (pid == 0) {
setsid();
execlp(TERMINAL, TERMINAL, NULL);
exit(1);
}
if (pid > 0)
new_container(wm, None, NULL, pid, 0, 1);
break;
}
case MENU_RESHAPE:
if ((win = select_win(wm)) != None && (c = find_container(wm, win))) {
reshape_container(wm, c);
restore_focus(wm);
}
break;
case MENU_MOVE:
if ((win = select_win(wm)) != None && (c = find_container(wm, win)))
move_container(wm, c);
break;
case MENU_DELETE:
if ((win = select_win(wm)) != None && (c = find_container(wm, win)))
for (Client *cli = c->clients; cli; cli = cli->next)
XKillClient(wm->dpy, cli->id);
break;
case MENU_HIDE:
if ((win = select_win(wm)) != None)
hide(wm, win);
break;
case MENU_EXIT:
		XCloseDisplay(wm->dpy);
		exit(0);
	default:
		if (sel >= 6)
			unhide_by_idx(wm, sel - 5);
}
}

void container_menu(WM *wm, int x, int y)
{
int sel = -1, nc = n_cont(wm);
unsigned int w = 0, h = 0;
XEvent ev;

if (nc < 1)
return;

drw_font_getexts(wm->menu_font, MENU_LENGTH, sizeof(MENU_LENGTH) - 1, &w, &h);
h += 6;

calc_menu_pos(wm, &x, &y, w, h * nc);
XMoveResizeWindow(wm->dpy, wm->menu_win, x, y, w, h * nc);
XMapRaised(wm->dpy, wm->menu_win);
drw_resize(wm->menu_drw, w, h * nc);
draw_container_menu(wm, -1, -1, w, h, nc);

XGrabPointer(wm->dpy, wm->menu_win, False,
PointerMotionMask | ButtonPressMask | ButtonReleaseMask,
GrabModeAsync, GrabModeAsync, None, wm->cursors.left_ptr, CurrentTime);

for (int done = 0; !done;) {
XSync(wm->dpy, False);
XNextEvent(wm->dpy, &ev);
switch (ev.type) {
case ButtonPress:
case ButtonRelease:
done = 1;
break;
case MotionNotify:
nc = n_cont(wm);
if (nc < 1)
goto clean;
sel = draw_container_menu(wm, ev.xmotion.y, ev.xmotion.x, w, h, nc);
break;
default:
handle_event(wm, &ev);
}
}

clean:
XUnmapWindow(wm->dpy, wm->menu_win);
XUngrabPointer(wm->dpy, CurrentTime);

if (sel > -1)
focus_by_idx(wm, sel);
}

int draw_app_menu(WM *wm, int cur_y, int cur_x, int w, int h, int n_apps)
{
int r = -1;
int in_menu = cur_x >= 0 && cur_x < w && cur_y >= 0 && cur_y < h * n_apps;

drw_setscheme(wm->menu_drw, wm->menu_color);
drw_rect(wm->menu_drw, 0, 0, w, h * n_apps, 1, 1);

for (int j = 0; j < n_apps; j++) {
int hover = in_menu && cur_y >= h * j && cur_y < h * (j + 1);
drw_setscheme(wm->menu_drw, hover ? wm->menu_color_f : wm->menu_color);
if (hover) r = j;
drw_text(wm->menu_drw, 0, h * j, w, h, 8, apps[j].name, 0);
}

draw_menu_separators(wm, w, h, n_apps);
drw_map(wm->menu_drw, wm->menu_win, 0, 0, w, h * n_apps);
return r;
}

void app_menu(WM *wm, int x, int y)
{
int sel = -1;
int n_apps = sizeof(apps) / sizeof(apps[0]);
unsigned int w = 0, h = 0;
XEvent ev;

if (n_apps < 1)
return;

drw_font_getexts(wm->menu_font, MENU_LENGTH, sizeof(MENU_LENGTH) - 1, &w, &h);
h += 6;

calc_menu_pos(wm, &x, &y, w, h * n_apps);
XMoveResizeWindow(wm->dpy, wm->menu_win, x, y, w, h * n_apps);
XMapRaised(wm->dpy, wm->menu_win);
drw_resize(wm->menu_drw, w, h * n_apps);
draw_app_menu(wm, -1, -1, w, h, n_apps);

XGrabPointer(wm->dpy, wm->menu_win, False,
PointerMotionMask | ButtonPressMask | ButtonReleaseMask,
GrabModeAsync, GrabModeAsync, None, wm->cursors.left_ptr, CurrentTime);

for (int done = 0; !done;) {
XSync(wm->dpy, False);
XNextEvent(wm->dpy, &ev);
switch (ev.type) {
case ButtonPress:
case ButtonRelease:
done = 1;
break;
case MotionNotify:
sel = draw_app_menu(wm, ev.xmotion.y, ev.xmotion.x, w, h, n_apps);
break;
default:
handle_event(wm, &ev);
}
}

XUnmapWindow(wm->dpy, wm->menu_win);
XUngrabPointer(wm->dpy, CurrentTime);

if (sel >= 0 && sel < n_apps) {
pid_t pid = fork();
if (pid == 0) {
setsid();
execl("/bin/sh", "sh", "-c", apps[sel].cmd, NULL);
exit(1);
}
if (pid > 0 && !strstr(apps[sel].cmd, "maim"))
new_container(wm, None, NULL, pid, 0, 1);
}
}
void button_press(WM *wm, XEvent *e)
{
XButtonEvent ev = e->xbutton;

if (ev.window == wm->root) {
if (ev.button == Button3)
main_menu(wm, ev.x_root, ev.y_root);
else if (ev.button == Button1)
app_menu(wm, ev.x_root, ev.y_root);
else if (ev.button == Button2)
container_menu(wm, ev.x_root, ev.y_root);
return;
}

Container *c = find_container(wm, ev.window);
if (!c)
return;

focus_container(wm, c);
if (ev.window == c->frame && ev.button == Button1) {
Window _d;
int fx, fy;
unsigned int fw, fh, _u;
XGetGeometry(wm->dpy, c->frame, &_d, &fx, &fy, &fw, &fh, &_u, &_u);

int close_x = (int)fw - GAP_WIDTH - TITLE_HEIGHT;
if (ev.y >= GAP_WIDTH && ev.y <= GAP_WIDTH + TITLE_HEIGHT &&
    ev.x >= close_x && ev.x <= (int)fw - GAP_WIDTH) {
for (Client *cli = c->clients; cli; cli = cli->next)
XKillClient(wm->dpy, cli->id);
} else {
move_container(wm, c);
}
}
}

void key_press(WM *wm, XEvent *e)
{
XKeyEvent *ev = &e->xkey;
Container *c = get_current(wm);
if (!c || ev->state != MODMASK)
return;

if (wm->fkey == ev->keycode)
fullscreen_container(wm, c);
else if (wm->rkey == ev->keycode)
reshape_container(wm, c);
else if (wm->akey == ev->keycode)
redraw_client(wm, c->clients);
}

void configure_request(WM *wm, XEvent *ev)
{
Window _d;
int x, y;
unsigned int w, h, _u;
XConfigureRequestEvent *e = &ev->xconfigurerequest;
Container *c = find_container(wm, e->window);

if (!c || !c->allow_config_req)
return;

XGetGeometry(wm->dpy, c->frame, &_d, &x, &y, &w, &h, &_u, &_u);
if (e->value_mask & CWX) x = e->x;
if (e->value_mask & CWY) y = e->y;
if (e->value_mask & CWWidth) w = e->width + (FRAME_GAP + BORDER_WIDTH) * 2;
if (e->value_mask & CWHeight) h = e->height + TITLE_HEIGHT + FRAME_GAP * 2 + BORDER_WIDTH * 2;

layout_frame(wm, c, x, y, w, h);
}

void handle_event(WM *wm, XEvent *ev)
{
switch (ev->type) {
case ButtonPress:
button_press(wm, ev);
break;
case KeyPress:
key_press(wm, ev);
break;
case MapRequest:
map_requested(wm, ev);
break;
case DestroyNotify:
destroy_notify(wm, ev);
break;
case PropertyNotify:
property_change(wm, ev);
break;
case ConfigureRequest:
configure_request(wm, ev);
break;
case Expose:
if (ev->xexpose.count == 0) {
Container *c = find_container(wm, ev->xexpose.window);
if (c)
draw_titlebar(wm, c, c == get_current(wm));
}
break;
}
}

void scan(WM *wm)
{
unsigned int num;
Window d1, d2, *wins = NULL;
XWindowAttributes wa;

if (XQueryTree(wm->dpy, wm->root, &d1, &d2, &wins, &num)) {
for (unsigned int j = 0; j < num; j++) {
if (!XGetWindowAttributes(wm->dpy, wins[j], &wa))
continue;
if (wa.override_redirect || wa.map_state != IsViewable)
continue;
if (wins[j] == wm->menu_win || wins[j] == wm->swipe_win)
continue;
if (!managed(wm, wins[j]))
manage(wm, wins[j]);
}
if (wins)
XFree(wins);
}
}

int main(void)
{
WM wm = {0};

if (!(wm.dpy = XOpenDisplay(NULL)))
return 1;
if (!(wm.xcb_con = XGetXCBConnection(wm.dpy)))
return 1;

wm.screen = DefaultScreen(wm.dpy);
wm.sw = DisplayWidth(wm.dpy, wm.screen);
wm.sh = DisplayHeight(wm.dpy, wm.screen);
wm.root = RootWindow(wm.dpy, wm.screen);

long mask = SubstructureRedirectMask | SubstructureNotifyMask |
ButtonPressMask | ButtonReleaseMask |
StructureNotifyMask | PropertyChangeMask;
XSelectInput(wm.dpy, wm.root, mask);

wm.menu_drw = drw_create(wm.dpy, wm.screen, wm.root, 10, 10);
if (!wm.menu_drw)
return 1;
wm.menu_font = drw_fontset_create(wm.menu_drw, font, sizeof(font) / sizeof(font[0]));
if (!wm.menu_font)
return 1;

wm.menu_color = drw_scm_create(wm.menu_drw, menu_color, 2);
wm.menu_color_f = drw_scm_create(wm.menu_drw, menu_color_f, 2);
wm.title_color = drw_scm_create(wm.menu_drw, title_color, 2);
wm.title_color_f = drw_scm_create(wm.menu_drw, title_color_f, 2);
if (!wm.menu_color || !wm.menu_color_f || !wm.title_color || !wm.title_color_f)
return 1;

wm.menu_win = XCreateSimpleWindow(wm.dpy, wm.root, 0, 0, 10, 10,
BORDER_WIDTH, MENU_BORDER_COLOR, MENU_BACKGROUND_COLOR);
wm.swipe_win = XCreateSimpleWindow(wm.dpy, wm.root, 0, 0, 10, 10,
BORDER_WIDTH, SWIPE_BORDER_COLOR, SWIPE_BACKGROUND);

wm.cursors.left_ptr = XCreateFontCursor(wm.dpy, 68);
wm.cursors.crosshair = XCreateFontCursor(wm.dpy, 34);
wm.cursors.fleur = XCreateFontCursor(wm.dpy, 52);
wm.cursors.sizing = XCreateFontCursor(wm.dpy, 120);

XSetWindowBackground(wm.dpy, wm.root, BACKGROUND);
XClearWindow(wm.dpy, wm.root);
XDefineCursor(wm.dpy, wm.root, wm.cursors.left_ptr);

wm.fkey = XKeysymToKeycode(wm.dpy, FULLSCREEN_KEY);
wm.rkey = XKeysymToKeycode(wm.dpy, RESHAPE_KEY);
wm.akey = XKeysymToKeycode(wm.dpy, REDRAW_KEY);

XGrabKey(wm.dpy, wm.fkey, MODMASK, wm.root, True, GrabModeAsync, GrabModeAsync);
XGrabKey(wm.dpy, wm.rkey, MODMASK, wm.root, True, GrabModeAsync, GrabModeAsync);
XGrabKey(wm.dpy, wm.akey, MODMASK, wm.root, True, GrabModeAsync, GrabModeAsync);

XSetErrorHandler(error_handler);
signal(SIGCHLD, child_handler);

scan(&wm);

XEvent ev;
for (;;) {
XSync(wm.dpy, False);
XNextEvent(wm.dpy, &ev);
handle_event(&wm, &ev);
}

return 0;
}
