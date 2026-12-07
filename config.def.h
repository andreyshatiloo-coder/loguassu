/* Appearance: Classic Plan 9 (rio / lola) palette */
#define BACKGROUND            0xeaffff
#define FRAME_BG_COLOR        0xeaffff
#define BORDER_FOCUS          0x558888
#define BORDER_NORMAL         0x99cccc
#define MENU_BORDER_COLOR     0x558888
#define MENU_BACKGROUND_COLOR 0xeaffff
#define SWIPE_BORDER_COLOR    0x558888
#define SWIPE_BACKGROUND      0xeaffff

/* Geometry (pixels) */
#define OUTER_BORDER          0   /* 1 = double lola border, 0 = single rio border */
#define CLOSE_BUTTON          1   /* 1 = show close cross, 0 = hide */
#define BORDER_WIDTH          4
#define GAP_WIDTH             3
#define TITLE_HEIGHT          18
#define MIN_WINDOW_SIZE       24

/* Font */
static const char *font[] = { "monospace:pixelsize=14" };

/* DRW color schemes: { Foreground, Background } */
static const char *title_color[2]   = { "#000000", "#99cccc" };
static const char *title_color_f[2] = { "#ffffff", "#558888" };
static const char *menu_color[2]    = { "#000000", "#eaffff" };
static const char *menu_color_f[2]  = { "#ffffff", "#558888" };

/* Menu settings: 0=Top-Left, 1=Top-Center (rio), 2=Center, 3=Top-Right, 4=Bottom-Left */
#define MENU_ANCHOR           1
#define MENU_SEPARATORS       1
#define MENU_LENGTH           "mmmmmmmm"

/* Keybindings */
#define MODMASK               Mod4Mask
#define FULLSCREEN_KEY        XK_f
#define RESHAPE_KEY           XK_r
#define REDRAW_KEY            XK_a

/* Default terminal */
#define TERMINAL              "st"

typedef struct {
const char *name;
const char *cmd;
} AppItem;

static const AppItem apps[] = {
{ "Term",  "st" },
{ "Clock", "xclock -bg '#eaffff' -fg '#405355' -hd '#558888' -hl '#405355' -padding 12 -update 60" },
{ "Shot",  "maim -s | xclip -selection clipboard -t image/png" },
};
