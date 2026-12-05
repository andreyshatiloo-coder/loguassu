#define GAP_WIDTH          3
#define INNER_BORDER_WIDTH 2
#define TITLE_HEIGHT       20
#define FRAME_BG_COLOR     0xeaffff
static const char *title_color[2]   = { "#000000", "#99cccc" };
static const char *title_color_f[2] = { "#ffffff", "#558888" };
static const char *font[] = { "PP Right Serif Mono:pixelsize=16" };

/* DRW colors, so hex strings. (Текст, Фон) */
static const char *menu_color[2]   = { "#000000", "#eaffff" };
static const char *menu_color_f[2] = { "#ffffff", "#558888" };

/* Hex numbers (RGB). */
#define BORDER_FOCUS          0x558888
#define BORDER_NORMAL         0x99cccc
#define MENU_BORDER_COLOR     0x558888
#define SWIPE_BORDER_COLOR    0x558888
#define SWIPE_BACKGROUND      0xeaffff

// #define BACKGROUND         0x405355

/* Probably doesn't matter, just put the same as the DRW. */
#define MENU_BACKGROUND_COLOR 0xeaffff

/* Pixels. */
#define BORDER_WIDTH          2


/* Reshape will use this width and/or height (pixels) if trying to resize to
 * less than it, thus preventing resizing to dumb window sizes. */
#define MIN_WINDOW_SIZE 20

/* Program to spawn on "new". */
#define TERMINAL "st"

/* This sets the actual menu length. 'm' is usually a quite wide character
 * even for variable fonts so you don't need much to get your desired
 * length. */
/* Menu anchor position relative to cursor:
 * 0 = Top-Left (Openbox style)
 * 1 = Top-Center (Plan 9 / rio style)
 * 2 = Center
 * 3 = Top-Right
 * 4 = Bottom-Left
 */
#define MENU_ANCHOR 0
#define MENU_SEPARATORS 1

#define MENU_LENGTH "mmmmmmm"

/* There are two keybinds and both need the modmask. */
#define MODMASK (Mod4Mask)

#define FULLSCREEN_KEY XK_f
#define RESHAPE_KEY XK_r

/* This key resizes the window to 1 pixel less width and them to it's own
 * size again. This fixes a window that thinks it has a different size. */
#define REDRAW_KEY XK_a

/* These are the only needed keybinds because:
 * 1- Fullscreen is very desirable nowadays and you need a keybind for that
 * (it's impossible to access the menu when a window is fullscreen)
 * 2- Sometimes windows may accidentally hide the entire root and you need
 * to reshape them to access the menu. */

typedef struct {
    const char *name;
    const char *cmd;
} AppItem;

static const AppItem apps[] = {
    { "Term", 	    "st" },
    { "Brow",       "firefox-bin" },
    { "Tele",       "telegram-desktop-bin" },
    { "File",       "st -e nnn" },
    { "Logo",       "feh --auto-zoom --scale-down /home/haruke/Pictures/wow2.webp" },
    { "Time", "exec xclock -bg '#eaffff' -fg '#405355' -hd '#558888' -hl '#405355' -padding 12 -update 60" },

    { "Shot",       "maim -s | xclip -selection clipboard -t image/png" },
};

