
/*
 * ykwm-read-xresource-colors.c
 *
 * Native C implementation of the YKWM XRDB color reader.
 *
 * Uses libyekara for visual-aware color parsing, allocation
 * and quantization.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <errno.h>
#include <pwd.h>

#include <X11/Xlib.h>
#include <X11/Xresource.h>

#include <yk/color.h>


/* ==========================================================
   Configuration
   ========================================================== */

#define MAX_RESOURCE 4096
#define MAX_FONT     512

typedef struct {
    const char *fg_resource;
    const char *bg_resource;
} YkColorset;


static const YkColorset YkColorsets[] = {
    { "*foreground", "*background" },

    {
        "Ykwm*InactWinColorsetFG",
        "Ykwm*InactWinColorsetBG"
    },

    {
        "Ykwm*ActiveWinColorsetFG",
        "Ykwm*ActiveWinColorsetBG"
    },

    {
        "Ykwm*InactWinBorderColorsetFG",
        "Ykwm*InactWinBorderColorsetBG"
    },

    {
        "Ykwm*ActiveWinBorderColorsetFG",
        "Ykwm*ActiveWinBorderColorsetBG"
    },

    {
        "Ykwm*MenuInactItemColorsetFG",
        "Ykwm*MenuInactItemColorsetBG"
    },

    {
        "Ykwm*MenuActItemColorsetFG",
        "Ykwm*MenuActItemColorsetBG"
    },

    {
        "Ykwm*MenuGrayedItemColorsetFG",
        "Ykwm*MenuGrayedItemColorsetBG"
    },

    {
        "Ykwm*MenuTitleColorsetFG",
        "Ykwm*MenuTitleColorsetBG"
    }
};


#define YK_COLORSET_COUNT \
    (sizeof(YkColorsets) / sizeof(YkColorsets[0]))


/* ==========================================================
   XRDB command execution
   ========================================================== */

static int YkRunCommand(char *const argv[])
{
    pid_t pid;
    int status;

    pid = fork();

    if (pid < 0) {
        perror("[YKWM] fork");
        return 0;
    }

    if (pid == 0) {
        execvp(argv[0], argv);

        perror("[YKWM] execvp");
        _exit(127);
    }

    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) {
            perror("[YKWM] waitpid");
            return 0;
        }
    }

    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        fprintf(
            stderr,
            "[YKWM] command failed: %s\n",
            argv[0]
        );

        return 0;
    }

    return 1;
}


/* ==========================================================
   Path helpers
   ========================================================== */

static int YkGetPaths(
    char *default_path,
    size_t default_size,
    char *user_path,
    size_t user_size)
{
    const char *data_dir;
    const char *home;

    struct passwd *pw;

    data_dir = getenv("FVWM_DATADIR");

    if (!data_dir)
        data_dir = "/usr/local/share/ykwm";

    home = getenv("HOME");

    if (!home || !home[0]) {
        pw = getpwuid(getuid());

        if (!pw || !pw->pw_dir) {
            fprintf(
                stderr,
                "[YKWM] Could not determine home directory\n"
            );

            return 0;
        }

        home = pw->pw_dir;
    }

    if (
        snprintf(
            default_path,
            default_size,
            "%s/default-config/colors",
            data_dir
        ) >= (int)default_size
    ) {
        fprintf(
            stderr,
            "[YKWM] Default colors path is too long\n"
        );

        return 0;
    }

    if (
        snprintf(
            user_path,
            user_size,
            "%s/.yekara/colors",
            home
        ) >= (int)user_size
    ) {
        fprintf(
            stderr,
            "[YKWM] User colors path is too long\n"
        );

        return 0;
    }

    return 1;
}


/* ==========================================================
   XRDB loading
   ========================================================== */

static int YkLoadResources(
    const char *default_path,
    const char *user_path)
{
    struct stat st;

    char *remove_args[] = {
        "xrdb",
        "-remove",
        "all",
        NULL
    };

    char *default_args[] = {
        "xrdb",
        "-merge",
        (char *)default_path,
        NULL
    };

    char *user_args[] = {
        "xrdb",
        "-merge",
        (char *)user_path,
        NULL
    };


    /* Clear existing resources. */
    if (!YkRunCommand(remove_args))
        return 0;


    /* Required system defaults. */
    if (
        stat(default_path, &st) != 0 ||
        !S_ISREG(st.st_mode)
    ) {
        fprintf(
            stderr,
            "[YKWM] Missing default colors file: %s\n",
            default_path
        );

        return 0;
    }

    if (!YkRunCommand(default_args))
        return 0;


    /* Optional user overrides. */
    if (
        stat(user_path, &st) == 0 &&
        S_ISREG(st.st_mode)
    ) {
        if (!YkRunCommand(user_args))
            return 0;
    }
    else {
        printf(
            "[YKWM] No user colors file found; "
            "using defaults.\n"
        );
    }

    return 1;
}


/* ==========================================================
   Xrm helpers
   ========================================================== */

static int YkGetResource(
    XrmDatabase db,
    const char *name,
    const char *class_name,
    char *output,
    size_t output_size)
{
    XrmValue value;
    char *type;

    if (!db || !name || !output || output_size == 0)
        return 0;

    output[0] = '\0';

    if (!XrmGetResource(
            db,
            name,
            class_name ? class_name : name,
            &type,
            &value))
    {
        return 0;
    }

    if (!value.addr)
        return 0;

    snprintf(
        output,
        output_size,
        "%s",
        value.addr
    );

    return 1;
}


/* ==========================================================
   Color handling
   ========================================================== */

static int YkQueryRGB(
    YkColorContext *ctx,
    Pixel pixel,
    int *r,
    int *g,
    int *b)
{
    XColor color;

    if (!YkColorQuery(ctx, pixel, &color))
        return 0;

    *r = color.red >> 8;
    *g = color.green >> 8;
    *b = color.blue >> 8;

    return 1;
}


/*
 * Parse and allocate a color through libyekara.
 */
static int YkAllocColorName(
    YkColorContext *ctx,
    const char *name,
    Pixel *pixel)
{
    XColor color;

    if (!YkColorParseAllocate(
            ctx,
            name,
            &color))
    {
        fprintf(
            stderr,
            "[YKWM] Could not allocate color '%s'\n",
            name
        );

        return 0;
    }

    *pixel = color.pixel;

    return 1;
}


/*
 * Allocate an RGB color through libyekara.
 */
static int YkAllocRGB(
    YkColorContext *ctx,
    int r,
    int g,
    int b,
    Pixel *pixel)
{
    XColor color;

    if (r < 0) r = 0;
    if (r > 255) r = 255;

    if (g < 0) g = 0;
    if (g > 255) g = 255;

    if (b < 0) b = 0;
    if (b > 255) b = 255;

    memset(&color, 0, sizeof(color));

    color.red   = (unsigned short)(r * 257);
    color.green = (unsigned short)(g * 257);
    color.blue  = (unsigned short)(b * 257);

    color.flags = DoRed | DoGreen | DoBlue;

    if (!YkColorAllocate(ctx, &color)) {
        fprintf(
            stderr,
            "[YKWM] RGB allocation failed\n"
        );

        return 0;
    }

    *pixel = color.pixel;

    return 1;
}


/* ==========================================================
   Bevel calculation
   ========================================================== */

static int YkComputeBevels(
    YkColorContext *ctx,
    const char *background,
    char *highlight_hex,
    size_t highlight_size,
    char *shadow_hex,
    size_t shadow_size)
{
    Pixel bg;
    Pixel hi;
    Pixel sh;

    int r, g, b;
    int hr, hg, hb;
    int sr, sg, sb;

    int brightness;

    int hi_r, hi_g, hi_b;
    int sh_r, sh_g, sh_b;


    /*
     * Parse and allocate the original background.
     */
    if (!YkAllocColorName(ctx, background, &bg))
        return 0;


    /*
     * Query the actual allocated background RGB.
     */
    if (!YkQueryRGB(ctx, bg, &r, &g, &b))
        return 0;


    brightness =
        (r * 299 +
         g * 587 +
         b * 114) / 10000;


    /*
     * Calculate highlight and shadow.
     *
     * These formulas intentionally match style.c.
     */
    if (brightness >= 85) {

        hr = r * 0.80;
        hg = g * 0.80;
        hb = b * 0.80;

        sr = r * 0.60;
        sg = g * 0.60;
        sb = b * 0.60;
    }
    else {

        float highlight_strength = 0.59;
        float shadow_strength = 0.4375;

        hr =
            r +
            (255 - r) *
            highlight_strength;

        hg =
            g +
            (255 - g) *
            highlight_strength;

        hb =
            b +
            (255 - b) *
            highlight_strength;

        sr =
            r *
            (1 - shadow_strength);

        sg =
            g *
            (1 - shadow_strength);

        sb =
            b *
            (1 - shadow_strength);
    }


    /*
     * Allocate both colors through libyekara.
     */
    if (!YkAllocRGB(ctx, hr, hg, hb, &hi))
        return 0;

    if (!YkAllocRGB(ctx, sr, sg, sb, &sh))
        return 0;


    /*
     * Query the actual representable RGB values.
     */
    if (!YkQueryRGB(ctx, hi, &hi_r, &hi_g, &hi_b))
        return 0;

    if (!YkQueryRGB(ctx, sh, &sh_r, &sh_g, &sh_b))
        return 0;


    snprintf(
        highlight_hex,
        highlight_size,
        "#%02X%02X%02X",
        hi_r,
        hi_g,
        hi_b
    );

    snprintf(
        shadow_hex,
        shadow_size,
        "#%02X%02X%02X",
        sh_r,
        sh_g,
        sh_b
    );

    return 1;
}


/* ==========================================================
   Font configuration
   ========================================================== */

static void YkTrim(char *str)
{
    char *start;
    char *end;

    if (!str)
        return;

    start = str;

    while (*start == ' ' || *start == '\t')
        start++;

    if (start != str)
        memmove(str, start, strlen(start) + 1);

    end = str + strlen(str);

    while (
        end > str &&
        (
            end[-1] == ' ' ||
            end[-1] == '\t' ||
            end[-1] == '\n' ||
            end[-1] == '\r'
        )
    ) {
        end--;
    }

    *end = '\0';
}


/*
 * Python-style floating point formatting:
 * keep at least one digit after the decimal point.
 */
static void YkFormatFontScale(
    int font_size,
    char *output,
    size_t output_size)
{
    double size;
    char buffer[64];

    size = font_size + ((font_size / 2.0) / 2.0);

    snprintf(buffer, sizeof(buffer), "%.2f", size);

    {
        size_t len = strlen(buffer);

        while (
            len > 0 &&
            buffer[len - 1] == '0'
        ) {
            buffer[--len] = '\0';
        }

        if (len > 0 && buffer[len - 1] == '.')
            buffer[len] = '0', buffer[len + 1] = '\0';
    }

    snprintf(output, output_size, "%s", buffer);
}


static void YkBuildFonts(
    XrmDatabase db,
    char *default_font,
    size_t default_font_size,
    char *toolbox_font,
    size_t toolbox_font_size,
    char *title_font,
    size_t title_font_size)
{
    char preference[MAX_FONT];
    char font_name[MAX_FONT];
    char size_string[64];

    char *comma;

    int font_size = 12;

    char title_size[64];


    if (!YkGetResource(
            db,
            "Yekara*Font",
            "Yekara.Font",
            preference,
            sizeof(preference)))
    {
        snprintf(
            preference,
            sizeof(preference),
            "helvetica, 12"
        );
    }


    comma = strchr(preference, ',');

    if (comma) {
        *comma = '\0';

        snprintf(
            size_string,
            sizeof(size_string),
            "%s",
            comma + 1
        );

        YkTrim(preference);
        YkTrim(size_string);

        font_size = atoi(size_string);

        if (font_size <= 0)
            font_size = 12;
    }
    else {
        YkTrim(preference);
    }


    snprintf(
        font_name,
        sizeof(font_name),
        "%s",
        preference
    );

    if (!font_name[0])
        snprintf(font_name, sizeof(font_name), "helvetica");


    YkFormatFontScale(
        font_size,
        title_size,
        sizeof(title_size)
    );


    snprintf(
        default_font,
        default_font_size,
        "DefaultFont \"xft:%s:size=%d:antialias=false*\"",
        font_name,
        font_size
    );

    snprintf(
        toolbox_font,
        toolbox_font_size,
        "*ToolBox: Font \"xft:%s:size=%d:antialias=false\"",
        font_name,
        font_size
    );

    snprintf(
        title_font,
        title_font_size,
        "Style * Font \"xft:%s:Bold:Oblique:size=%s:antialias=false\"",
        font_name,
        title_size
    );
}


/* ==========================================================
   Main
   ========================================================== */

int main(void)
{
    char default_path[4096];
    char user_path[4096];

    Display *display;

    Visual *visual;
    Colormap colormap;
    int depth;

    YkColorContext colors;

    XrmDatabase db;
    char *resource_string;

    char fg[MAX_RESOURCE];
    char bg[MAX_RESOURCE];

    char highlight[32];
    char shadow[32];

    char default_font[MAX_FONT];
    char toolbox_font[MAX_FONT];
    char title_font[MAX_FONT];

    size_t i;


    XrmInitialize();


    /* ------------------------------------------------------
       Resolve configuration paths
       ------------------------------------------------------ */

    if (!YkGetPaths(
            default_path,
            sizeof(default_path),
            user_path,
            sizeof(user_path)))
    {
        return 1;
    }


    /* ------------------------------------------------------
       Load XRDB defaults and optional overrides
       ------------------------------------------------------ */

    if (!YkLoadResources(
            default_path,
            user_path))
    {
        return 1;
    }


    /* ------------------------------------------------------
       Open X display
       ------------------------------------------------------ */

    display = XOpenDisplay(NULL);

    if (!display) {
        fprintf(
            stderr,
            "[YKWM] Could not open X display\n"
        );

        return 1;
    }


    /* ------------------------------------------------------
       Initialize libyekara color context
       ------------------------------------------------------ */

    visual = DefaultVisual(
        display,
        DefaultScreen(display)
    );

    colormap = DefaultColormap(
        display,
        DefaultScreen(display)
    );

    depth = DefaultDepth(
        display,
        DefaultScreen(display)
    );

    if (!YkColorInit(
            &colors,
            display,
            visual,
            colormap,
            depth))
    {
        fprintf(
            stderr,
            "[YKWM] Failed to initialize libyekara color context\n"
        );

        XCloseDisplay(display);
        return 1;
    }

    printf(
        "[YKWM] Color context initialized: "
        "depth=%d visual=%d\n",
        depth,
        visual->class
    );


    /* ------------------------------------------------------
       Read XRDB database
       ------------------------------------------------------ */

    resource_string = XResourceManagerString(display);

    if (!resource_string) {
        fprintf(
            stderr,
            "[YKWM] XRDB resource database is empty\n"
        );

        XCloseDisplay(display);
        return 1;
    }

    db = XrmGetStringDatabase(resource_string);

    if (!db) {
        fprintf(
            stderr,
            "[YKWM] Could not parse XRDB database\n"
        );

        XCloseDisplay(display);
        return 1;
    }


    /* ------------------------------------------------------
       Display background resource
       ------------------------------------------------------ */

    if (YkGetResource(
            db,
            "*background",
            "*Background",
            bg,
            sizeof(bg)))
    {
        printf(
            "[YKWM] XRDB background: '%s'\n",
            bg
        );
    }
    else {
        printf(
            "[YKWM] XRDB background: (missing)\n"
        );
    }


    /* ------------------------------------------------------
       Colorsets
       ------------------------------------------------------ */

    for (i = 0; i < YK_COLORSET_COUNT; i++) {

        snprintf(fg, sizeof(fg), "MISSING");
        snprintf(bg, sizeof(bg), "MISSING");

        snprintf(highlight, sizeof(highlight), "MISSING");
        snprintf(shadow, sizeof(shadow), "MISSING");


        YkGetResource(
            db,
            YkColorsets[i].fg_resource,
            YkColorsets[i].fg_resource,
            fg,
            sizeof(fg)
        );

        YkGetResource(
            db,
            YkColorsets[i].bg_resource,
            YkColorsets[i].bg_resource,
            bg,
            sizeof(bg)
        );


        if (strcmp(bg, "MISSING") != 0) {

            if (!YkComputeBevels(
                    &colors,
                    bg,
                    highlight,
                    sizeof(highlight),
                    shadow,
                    sizeof(shadow)))
            {
                fprintf(
                    stderr,
                    "[YKWM] Colorset %zu: "
                    "could not calculate bevel colors\n",
                    i
                );
            }
        }


        printf(
            "Colorset %zu "
            "fg %s, "
            "bg %s, "
            "hi %s, "
            "sh %s\n",
            i,
            fg,
            bg,
            highlight,
            shadow
        );
    }


    /* ------------------------------------------------------
       Font configuration
       ------------------------------------------------------ */

    YkBuildFonts(
        db,
        default_font,
        sizeof(default_font),
        toolbox_font,
        sizeof(toolbox_font),
        title_font,
        sizeof(title_font)
    );


    /* ------------------------------------------------------
       Output
       ------------------------------------------------------ */

    printf("\n%s\n", default_font);
    printf("%s\n", toolbox_font);
    printf("%s\n", title_font);


    XrmDestroyDatabase(db);

    XCloseDisplay(display);

    return 0;
}
