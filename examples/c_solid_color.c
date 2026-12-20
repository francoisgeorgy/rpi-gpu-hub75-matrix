/*
 * Fill every pixel of the display with a single colour.
 * Defaults to 64x64 --gpio, white.
 *
 *   taskset -c 0-2 ./c_solid_color --color 123,2,44
 *   taskset -c 0-2 ./c_solid_color --color 0x7B,0x02,0x2C
 *   taskset -c 0-2 ./c_solid_color --color 0x7b022c
 *   taskset -c 0-2 ./c_solid_color --color DarkOrange
 *   ./c_solid_color --offscreen --color 255,0,0
 *
 * Colour formats (hex digits and the 0x prefix are case-insensitive):
 *   R,G,B      each component 0..255, decimal or 0x-prefixed hex (0x00..0xFF),
 *              e.g. 123,2,44 or 0x7B,0x02,0x2C or 0x7b,2,44
 *   0xRRGGBB   whole colour as one hex value, e.g. 0x7B022C
 *   NAME       one of the 148 HTML/CSS colour names, case-insensitive,
 *              e.g. red, DarkOrange, rebeccapurple
 */
#define _POSIX_C_SOURCE 200809L
#include <hub75_runtime.h>
#include <ctype.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

static volatile sig_atomic_t g_stop = 0;
static void on_sigint(int sig) { (void)sig; g_stop = 1; }

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static bool has_hex_prefix(const char *s) {
    return s[0] == '0' && (s[1] == 'x' || s[1] == 'X');
}

/*
 * Parse an unsigned number at s: decimal, or hex with a 0x/0X prefix.
 * A leading 0 is not octal. Hand-rolled because strtoul accepts signs,
 * spaces and a second 0x prefix. *end points after the last digit.
 */
static bool parse_number(const char *s, unsigned long max, unsigned long *out, const char **end) {
    const bool hex = has_hex_prefix(s);
    if (hex) s += 2;
    unsigned long v = 0;
    const char *p = s;
    for (;; ++p) {
        int c = (unsigned char)*p, d;
        if (isdigit(c)) d = c - '0';
        else if (hex && isxdigit(c)) d = tolower(c) - 'a' + 10;
        else break;
        v = v * (hex ? 16u : 10u) + (unsigned long)d;
        if (v > max) return false;
    }
    if (p == s) return false;                    /* no digits */
    *out = v;
    *end = p;
    return true;
}

/* CSS/HTML named colours, generated from CSS Color Module Level 4, section 6.1. */
static const struct { const char *name; uint32_t rgb; } k_named_colors[] = {
    {"aliceblue", 0xF0F8FF},
    {"antiquewhite", 0xFAEBD7},
    {"aqua", 0x00FFFF},
    {"aquamarine", 0x7FFFD4},
    {"azure", 0xF0FFFF},
    {"beige", 0xF5F5DC},
    {"bisque", 0xFFE4C4},
    {"black", 0x000000},
    {"blanchedalmond", 0xFFEBCD},
    {"blue", 0x0000FF},
    {"blueviolet", 0x8A2BE2},
    {"brown", 0xA52A2A},
    {"burlywood", 0xDEB887},
    {"cadetblue", 0x5F9EA0},
    {"chartreuse", 0x7FFF00},
    {"chocolate", 0xD2691E},
    {"coral", 0xFF7F50},
    {"cornflowerblue", 0x6495ED},
    {"cornsilk", 0xFFF8DC},
    {"crimson", 0xDC143C},
    {"cyan", 0x00FFFF},
    {"darkblue", 0x00008B},
    {"darkcyan", 0x008B8B},
    {"darkgoldenrod", 0xB8860B},
    {"darkgray", 0xA9A9A9},
    {"darkgreen", 0x006400},
    {"darkgrey", 0xA9A9A9},
    {"darkkhaki", 0xBDB76B},
    {"darkmagenta", 0x8B008B},
    {"darkolivegreen", 0x556B2F},
    {"darkorange", 0xFF8C00},
    {"darkorchid", 0x9932CC},
    {"darkred", 0x8B0000},
    {"darksalmon", 0xE9967A},
    {"darkseagreen", 0x8FBC8F},
    {"darkslateblue", 0x483D8B},
    {"darkslategray", 0x2F4F4F},
    {"darkslategrey", 0x2F4F4F},
    {"darkturquoise", 0x00CED1},
    {"darkviolet", 0x9400D3},
    {"deeppink", 0xFF1493},
    {"deepskyblue", 0x00BFFF},
    {"dimgray", 0x696969},
    {"dimgrey", 0x696969},
    {"dodgerblue", 0x1E90FF},
    {"firebrick", 0xB22222},
    {"floralwhite", 0xFFFAF0},
    {"forestgreen", 0x228B22},
    {"fuchsia", 0xFF00FF},
    {"gainsboro", 0xDCDCDC},
    {"ghostwhite", 0xF8F8FF},
    {"gold", 0xFFD700},
    {"goldenrod", 0xDAA520},
    {"gray", 0x808080},
    {"green", 0x008000},
    {"greenyellow", 0xADFF2F},
    {"grey", 0x808080},
    {"honeydew", 0xF0FFF0},
    {"hotpink", 0xFF69B4},
    {"indianred", 0xCD5C5C},
    {"indigo", 0x4B0082},
    {"ivory", 0xFFFFF0},
    {"khaki", 0xF0E68C},
    {"lavender", 0xE6E6FA},
    {"lavenderblush", 0xFFF0F5},
    {"lawngreen", 0x7CFC00},
    {"lemonchiffon", 0xFFFACD},
    {"lightblue", 0xADD8E6},
    {"lightcoral", 0xF08080},
    {"lightcyan", 0xE0FFFF},
    {"lightgoldenrodyellow", 0xFAFAD2},
    {"lightgray", 0xD3D3D3},
    {"lightgreen", 0x90EE90},
    {"lightgrey", 0xD3D3D3},
    {"lightpink", 0xFFB6C1},
    {"lightsalmon", 0xFFA07A},
    {"lightseagreen", 0x20B2AA},
    {"lightskyblue", 0x87CEFA},
    {"lightslategray", 0x778899},
    {"lightslategrey", 0x778899},
    {"lightsteelblue", 0xB0C4DE},
    {"lightyellow", 0xFFFFE0},
    {"lime", 0x00FF00},
    {"limegreen", 0x32CD32},
    {"linen", 0xFAF0E6},
    {"magenta", 0xFF00FF},
    {"maroon", 0x800000},
    {"mediumaquamarine", 0x66CDAA},
    {"mediumblue", 0x0000CD},
    {"mediumorchid", 0xBA55D3},
    {"mediumpurple", 0x9370DB},
    {"mediumseagreen", 0x3CB371},
    {"mediumslateblue", 0x7B68EE},
    {"mediumspringgreen", 0x00FA9A},
    {"mediumturquoise", 0x48D1CC},
    {"mediumvioletred", 0xC71585},
    {"midnightblue", 0x191970},
    {"mintcream", 0xF5FFFA},
    {"mistyrose", 0xFFE4E1},
    {"moccasin", 0xFFE4B5},
    {"navajowhite", 0xFFDEAD},
    {"navy", 0x000080},
    {"oldlace", 0xFDF5E6},
    {"olive", 0x808000},
    {"olivedrab", 0x6B8E23},
    {"orange", 0xFFA500},
    {"orangered", 0xFF4500},
    {"orchid", 0xDA70D6},
    {"palegoldenrod", 0xEEE8AA},
    {"palegreen", 0x98FB98},
    {"paleturquoise", 0xAFEEEE},
    {"palevioletred", 0xDB7093},
    {"papayawhip", 0xFFEFD5},
    {"peachpuff", 0xFFDAB9},
    {"peru", 0xCD853F},
    {"pink", 0xFFC0CB},
    {"plum", 0xDDA0DD},
    {"powderblue", 0xB0E0E6},
    {"purple", 0x800080},
    {"rebeccapurple", 0x663399},
    {"red", 0xFF0000},
    {"rosybrown", 0xBC8F8F},
    {"royalblue", 0x4169E1},
    {"saddlebrown", 0x8B4513},
    {"salmon", 0xFA8072},
    {"sandybrown", 0xF4A460},
    {"seagreen", 0x2E8B57},
    {"seashell", 0xFFF5EE},
    {"sienna", 0xA0522D},
    {"silver", 0xC0C0C0},
    {"skyblue", 0x87CEEB},
    {"slateblue", 0x6A5ACD},
    {"slategray", 0x708090},
    {"slategrey", 0x708090},
    {"snow", 0xFFFAFA},
    {"springgreen", 0x00FF7F},
    {"steelblue", 0x4682B4},
    {"tan", 0xD2B48C},
    {"teal", 0x008080},
    {"thistle", 0xD8BFD8},
    {"tomato", 0xFF6347},
    {"turquoise", 0x40E0D0},
    {"violet", 0xEE82EE},
    {"wheat", 0xF5DEB3},
    {"white", 0xFFFFFF},
    {"whitesmoke", 0xF5F5F5},
    {"yellow", 0xFFFF00},
    {"yellowgreen", 0x9ACD32},
};

static bool parse_color(const char *s, uint8_t rgb[3]) {
    unsigned long v = 0;
    const char *p = s;

    if (isalpha((unsigned char)*s)) {            /* HTML colour name */
        for (size_t i = 0; i < sizeof k_named_colors / sizeof k_named_colors[0]; ++i) {
            if (!strcasecmp(s, k_named_colors[i].name)) {
                rgb[0] = (uint8_t)(k_named_colors[i].rgb >> 16);
                rgb[1] = (uint8_t)(k_named_colors[i].rgb >> 8);
                rgb[2] = (uint8_t)k_named_colors[i].rgb;
                return true;
            }
        }
        return false;
    }
    if (!strchr(s, ',')) {                       /* 0xRRGGBB */
        if (!has_hex_prefix(s) || !parse_number(s, 0xFFFFFFul, &v, &p) || *p) return false;
        rgb[0] = (uint8_t)(v >> 16);
        rgb[1] = (uint8_t)(v >> 8);
        rgb[2] = (uint8_t)v;
        return true;
    }
    for (int i = 0; i < 3; ++i) {                /* R,G,B */
        if (!parse_number(p, 255ul, &v, &p)) return false;
        rgb[i] = (uint8_t)v;
        if (*p != (i < 2 ? ',' : '\0')) return false;
        ++p;
    }
    return true;
}

static bool parse_output_mode(const char *s, uint32_t *out) {
    if (!strcmp(s, "plane-major")) { *out = H75_OUTPUT_WEIGHTED_BCM_PLANE_MAJOR; return true; }
    if (!strcmp(s, "row-major"))   { *out = H75_OUTPUT_WEIGHTED_BCM; return true; }
    if (!strcmp(s, "equal-slot"))  { *out = H75_OUTPUT_EQUAL_SLOT; return true; }
    return false;
}

static bool parse_panel_order(const char *s, uint32_t *out) {
    static const char *names[] = {"rgb", "rbg", "grb", "gbr", "brg", "bgr"};
    for (uint32_t i = 0; i < 6u; ++i)
        if (!strcmp(s, names[i])) { *out = i; return true; }
    return false;
}

static bool parse_mapping(const char *s, uint32_t *out) {
    static const char *names[] = {"none", "flip", "mirror", "mirror-flip"};
    for (uint32_t i = 0; i < 4u; ++i)
        if (!strcmp(s, names[i])) { *out = i; return true; }
    return false;
}

static void print_usage(const char *prog) {
    fprintf(stderr,
        "Usage: %s [--color R,G,B | 0xRRGGBB | NAME] [options]\n"
        "  --color COLOR          Colour of every pixel (default: 255,255,255)\n"
        "                         R,G,B: each 0..255, decimal or 0x hex (123,2,44 or 0x7B,0x02,0x2C)\n"
        "                         0xRRGGBB: whole colour in hex (0x7B022C); hex is case-insensitive\n"
        "                         NAME: HTML colour name, case-insensitive (red, DarkOrange)\n"
        "Hardware & output options (default: -W 64 -H 64 --gpio):\n"
        "  -W, --width N          Total display width in pixels (default: 64)\n"
        "  -H, --height N         Total display height in pixels (default: 64)\n"
        "  --panel-width N        Single panel width (default: inferred, 64)\n"
        "  --panel-height N       Single panel height (default: inferred, 64/32)\n"
        "  -c, --chains N         Chained panels per port (default: width/panel-width)\n"
        "  -p, --ports N          Parallel HUB75 ports 1..3 (default: height/panel-height)\n"
        "  -f, --fps N            Target frame rate 1..200 (default: 60)\n"
        "  -b, --brightness N     LED brightness 0..254 (default: 120)\n"
        "  --output-mode MODE     plane-major | row-major | equal-slot (default: plane-major)\n"
        "  --panel-order ORDER    rgb | rbg | grb | gbr | brg | bgr (default: rgb)\n"
        "  --mapping MAP          none | flip | mirror | mirror-flip (default: none)\n"
        "  --gpio                 Drive physical panels (default; Pi 5: taskset -c 0-2)\n"
        "  --offscreen            Render without GPIO\n"
        "  --seconds N            Duration in seconds (default: Ctrl+C on GPIO, 3s offscreen)\n",
        prog);
}

int main(int argc, char **argv) {
    uint32_t width = 64, height = 64, panel_w = 0, panel_h = 0, chains = 0, ports = 0;
    uint32_t fps = 60, brightness = 120, output_mode = H75_OUTPUT_WEIGHTED_BCM_PLANE_MAJOR;
    uint32_t panel_order = 0, mapping = 0;
    uint8_t rgb[3] = {255u, 255u, 255u};
    bool offscreen = false;
    double seconds = -1.0;

    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--color") && i + 1 < argc) {
            if (!parse_color(argv[++i], rgb)) {
                fprintf(stderr, "invalid --color '%s' (expected R,G,B, 0xRRGGBB or an HTML colour name)\n", argv[i]);
                return 2;
            }
        }
        else if ((!strcmp(argv[i], "-W") || !strcmp(argv[i], "--width")) && i + 1 < argc)
            width = (uint32_t)strtoul(argv[++i], NULL, 10);
        else if ((!strcmp(argv[i], "-H") || !strcmp(argv[i], "--height")) && i + 1 < argc)
            height = (uint32_t)strtoul(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--panel-width") && i + 1 < argc)
            panel_w = (uint32_t)strtoul(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--panel-height") && i + 1 < argc)
            panel_h = (uint32_t)strtoul(argv[++i], NULL, 10);
        else if ((!strcmp(argv[i], "-c") || !strcmp(argv[i], "--chains")) && i + 1 < argc)
            chains = (uint32_t)strtoul(argv[++i], NULL, 10);
        else if ((!strcmp(argv[i], "-p") || !strcmp(argv[i], "--ports")) && i + 1 < argc)
            ports = (uint32_t)strtoul(argv[++i], NULL, 10);
        else if ((!strcmp(argv[i], "-f") || !strcmp(argv[i], "--fps")) && i + 1 < argc)
            fps = (uint32_t)strtoul(argv[++i], NULL, 10);
        else if ((!strcmp(argv[i], "-b") || !strcmp(argv[i], "--brightness")) && i + 1 < argc)
            brightness = (uint32_t)strtoul(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--output-mode") && i + 1 < argc &&
                 parse_output_mode(argv[i + 1], &output_mode))
            ++i;
        else if (!strcmp(argv[i], "--panel-order") && i + 1 < argc &&
                 parse_panel_order(argv[i + 1], &panel_order))
            ++i;
        else if (!strcmp(argv[i], "--mapping") && i + 1 < argc &&
                 parse_mapping(argv[i + 1], &mapping))
            ++i;
        else if (!strcmp(argv[i], "--seconds") && i + 1 < argc)
            seconds = strtod(argv[++i], NULL);
        else if (!strcmp(argv[i], "--offscreen")) offscreen = true;
        else if (!strcmp(argv[i], "--gpio")) offscreen = false;
        else {
            print_usage(argv[0]);
            return (!strcmp(argv[i], "-h") || !strcmp(argv[i], "--help")) ? 0 : 2;
        }
    }
    if (seconds < 0.0) seconds = offscreen ? 3.0 : 0.0;

    h75_config cfg;
    h75_config_default(&cfg);
    cfg.width = width;
    cfg.height = height;
    cfg.panel_width = panel_w ? panel_w : ((width >= 64u && width % 64u == 0u) ? 64u : width);
    cfg.panel_height = panel_h ? panel_h : ((height % 64u == 0u) ? 64u : ((height % 32u == 0u) ? 32u : height));
    cfg.chains = chains ? chains : (cfg.panel_width ? width / cfg.panel_width : 1u);
    cfg.ports = ports ? ports : (cfg.panel_height ? height / cfg.panel_height : 1u);
    cfg.output_mode = output_mode;
    cfg.panel_order = panel_order;
    cfg.mapping = mapping;
    cfg.fps = fps;
    cfg.brightness = brightness;
    cfg.offscreen = offscreen;

    printf("Display: %ux%u | %s | brightness=%u/254 | color=%u,%u,%u (0x%02X%02X%02X)\n",
           cfg.width, cfg.height, offscreen ? "offscreen" : "gpio", cfg.brightness,
           rgb[0], rgb[1], rgb[2], rgb[0], rgb[1], rgb[2]);
    fflush(stdout);

    h75_runtime *rt = NULL;
    h75_error err = {0};
    if (h75_runtime_create(&cfg, &rt, &err) || h75_runtime_start(rt, &err)) {
        fprintf(stderr, "hub75 error: %s\n", err.message);
        h75_runtime_destroy(rt);
        return 1;
    }

    size_t pixels = (size_t)width * height;
    uint8_t *rgba = malloc(pixels * 4u);
    if (!rgba) {
        h75_runtime_close(rt, 5000, &err);
        h75_runtime_destroy(rt);
        return 1;
    }
    for (size_t i = 0; i < pixels; ++i) {
        rgba[i * 4u + 0] = rgb[0];
        rgba[i * 4u + 1] = rgb[1];
        rgba[i * 4u + 2] = rgb[2];
        rgba[i * 4u + 3] = 255u;
    }

    /* The frame never changes; resubmitting it keeps the same pacing as the other starters. */
    signal(SIGINT, on_sigint);
    double start = now_sec();
    struct timespec frame_delay = {.tv_sec = 0, .tv_nsec = 1000000000L / (long)(cfg.fps ? cfg.fps : 60u)};
    int rc = 0;
    while (!g_stop && (seconds <= 0.0 || now_sec() - start < seconds)) {
        if (h75_runtime_upload_frame(rt, rgba, pixels * 4u, width * 4u, 4, 1000, &err) != H75_OK) {
            fprintf(stderr, "upload error: %s\n", err.message);
            rc = 1;
            break;
        }
        nanosleep(&frame_delay, NULL);
    }

    free(rgba);
    h75_runtime_close(rt, 5000, &err);
    h75_runtime_destroy(rt);
    return rc;
}
