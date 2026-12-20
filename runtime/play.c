#ifdef PLAY
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define SDL_MAIN_HANDLED
#include "SDL.h"

#include "audio.h"
#include "boot.h"
#include "internal.h"
#include "play.h"
#include "s32/video.h"

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *picture;
static SDL_GameController *pads[4];
static uint16_t saved[S32_EEPROM_WORDS];
static SDL_AudioDeviceID speaker;
static SDL_Texture *smooth;      /* the picture blown up with sharp pixels first, for "smooth" scaling */
static SDL_Texture *lines;       /* the scanline overlay */

/* Picture options, kept in picture.txt: F9 window size, F10 scaling, F8 scanlines */
static const struct { int width, height; } sizes[] = {
    {640, 448}, {960, 672}, {1280, 720}, {1280, 896}, {1600, 900}, {1920, 1080},
    {2560, 1440}, {3200, 1800}, {3840, 2160}
};
#define SIZE_COUNT ((int)(sizeof(sizes) / sizeof(sizes[0])))
static const char *const mode_names[] = { "sharp, any size", "sharp, whole-number size", "smooth" };
static const char *const line_names[] = { "scanlines off", "light scanlines", "strong scanlines" };
static const Uint8 line_strength[] = { 0, 70, 150 };
static int size_choice = 1, mode_choice, line_choice;
static int wide_choice;           /* F11: 0 = the arcade's 4:3, 1 = 16:9 with blurred sides, 2 = 16:9 wider view */
/* 16:9 is 398x224. Choice 1 draws the arcade's 320x224 in the middle, undistorted, with a dim blurred copy of
   the picture behind it filling the sides. Choice 2 shows 48 more pixels of the game's own world on each side
   (416 wide) and trims 9 from each side: the arcade never drew that area, so some stages look out of place there. */
#define WIDE_VIEW 398
static const char *const wide_names[] = { "4:3 original", "16:9 blurred sides", "16:9 wider view (experimental)" };
static SDL_Texture *blur_big, *blur_small;   /* the picture shrunk twice, then enlarged smoothly: the blurred sides */
static int volume = 100;          /* 0-100, from controls.txt; F6 and F7 change it */
static void load_controls(void);
#define SMOOTH_FACTOR 4

/* what a player is pressing, as the board's bits (set = pressed) */
enum { BUTTON1 = 0x01, BUTTON2 = 0x02, DOWN = 0x10, UP = 0x20, RIGHT = 0x40, LEFT = 0x80 };

static void save_settings(void)
{
    FILE *file;
    if (!memcmp(saved, s32_board.eeprom.data, sizeof(saved)))
        return;
    file = fopen("eeprom.bin", "wb");
    if (file)
    {
        fwrite(s32_board.eeprom.data, 1, sizeof(saved), file);
        fclose(file);
        memcpy(saved, s32_board.eeprom.data, sizeof(saved));
    }
}

/* a problem here is not fatal: the game plays on in silence */
static void open_speaker(void)
{
    SDL_AudioSpec want;
    SDL_zero(want);
    want.freq = 48000;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 1024;
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
        speaker = SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0);
    if (speaker)
        SDL_PauseAudioDevice(speaker, 0);
    else
        printf("No sound device: %s\n", SDL_GetError());
}

/* hand this frame's sound to Windows, holding about a twentieth of a second in hand */
static void play_sound(void)
{
    static const int16_t silence[2400 * 2];
    int count;
    const int16_t *samples = audio_frame(s32_board.cycles, &count);
    Uint32 waiting;

    if (!speaker)
        return;
    waiting = SDL_GetQueuedAudioSize(speaker);
    if (!waiting)
        SDL_QueueAudio(speaker, silence, sizeof(silence));    /* start, or ran dry */
    if (waiting < 48000 * 4 / 5)                              /* never more than 0.2 s behind */
    {
        static int16_t quieter[AUDIO_MAX_SAMPLES * 2];
        const int gain = volume * volume;                     /* 0-10000: steps feel even to the ear */
        for (int i = 0; i < count * 2; i++)
            quieter[i] = (int16_t)(samples[i] * gain / 10000);
        SDL_QueueAudio(speaker, quieter, (Uint32)count * 4);
    }
}

static void show_choice(void)
{
    char title[160];
    snprintf(title, sizeof(title), "Arabian Fight - window %dx%d - %s - %s - %s - volume %d",
             sizes[size_choice].width, sizes[size_choice].height, wide_names[wide_choice],
             mode_names[mode_choice], line_names[line_choice], volume);
    SDL_SetWindowTitle(window, title);
    printf("%s\n", title + 16);
}

static void save_picture(void)
{
    FILE *file = fopen("picture.txt", "w");
    if (file)
    {
        fprintf(file, "%d %d %d %d\n", size_choice, mode_choice, line_choice, wide_choice);
        fclose(file);
    }
}

static void load_picture(void)
{
    FILE *file = fopen("picture.txt", "r");
    int size, mode, line, wide = 0;
    /* picture.txt from before widescreen existed has three numbers: it stays valid, with 4:3 */
    if (file && fscanf(file, "%d %d %d %d", &size, &mode, &line, &wide) >= 3 &&
        size >= 0 && size < SIZE_COUNT && mode >= 0 && mode < 3 && line >= 0 && line < 3 && wide >= 0 && wide <= 2)
    {
        size_choice = size;
        mode_choice = mode;
        line_choice = line;
        wide_choice = wide;
    }
    if (file)
        fclose(file);
}

/* does a window this size fit on the screen with its frame? */
static int fits(int choice)
{
    SDL_Rect usable;
    if (SDL_GetDisplayUsableBounds(0, &usable))
        return 1;
    return sizes[choice].width <= usable.w && sizes[choice].height <= usable.h - 40;
}

static void apply_size(void)
{
    if (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN)
        return;                               /* takes effect when you leave fullscreen */
    SDL_SetWindowSize(window, sizes[size_choice].width, sizes[size_choice].height);
    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
}

static int is_16_9(int choice)
{
    return sizes[choice].width * 9 == sizes[choice].height * 16;
}

/* Widescreen wants a 16:9 window, or the picture sits in a 4:3 box with black bars above and below:
   move to the 16:9 size nearest in height to the current one that fits this screen */
static void match_size_to_widescreen(void)
{
    int best = -1;
    for (int i = 0; i < SIZE_COUNT; i++)
    {
        if (!is_16_9(i) || !fits(i))
            continue;
        if (best < 0 || abs(sizes[i].height - sizes[size_choice].height) < abs(sizes[best].height - sizes[size_choice].height))
            best = i;
    }
    if (best >= 0)
        size_choice = best;
}

static void next_size(void)
{
    for (int tries = 0; tries < SIZE_COUNT; tries++)
    {
        size_choice = (size_choice + 1) % SIZE_COUNT;
        if (fits(size_choice) && (!wide_choice || is_16_9(size_choice)))   /* widescreen cycles the 16:9 sizes */
            break;
    }
    apply_size();
}

/* Alt+Enter: a borderless window the size of the screen, so Alt+Tab stays quick */
static void set_fullscreen(int on)
{
    if (SDL_SetWindowFullscreen(window, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0))
        printf("Could not change the window: %s\n", SDL_GetError());
    if (!on)
        apply_size();
    SDL_ShowCursor(on ? SDL_DISABLE : SDL_ENABLE);
}

/* the choice is remembered in fullscreen.txt: 1 or 0 */
static void toggle_fullscreen(void)
{
    const int on = !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN);
    FILE *file;
    set_fullscreen(on);
    file = fopen("fullscreen.txt", "w");
    if (file)
    {
        fputs(on ? "1\n" : "0\n", file);
        fclose(file);
    }
}

static void restore_fullscreen(void)
{
    FILE *file = fopen("fullscreen.txt", "r");
    if (!file)
        return;
    if (fgetc(file) == '1')
        set_fullscreen(1);
    fclose(file);
}

void play_init(void)
{
    FILE *file = fopen("eeprom.bin", "rb");
    if (file)
    {
        if (fread(saved, 1, sizeof(saved), file) == sizeof(saved))
            memcpy(s32_board.eeprom.data, saved, sizeof(saved));
        fclose(file);
    }
    atexit(save_settings);

    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER))
        boot_stop("SDL could not start: %s", SDL_GetError());
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
    load_picture();
    s32_video_set_wide(wide_choice == 2);
    while (!fits(size_choice) && size_choice > 0)
        size_choice--;                        /* a saved size this screen can't hold */
    if (wide_choice && !is_16_9(size_choice))
        match_size_to_widescreen();
    window = SDL_CreateWindow("Arabian Fight", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                              sizes[size_choice].width, sizes[size_choice].height, SDL_WINDOW_RESIZABLE);
    renderer = window ? SDL_CreateRenderer(window, -1, 0) : NULL;
    picture = renderer ? SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                           S32_VIDEO_MAX_WIDTH, S32_VIDEO_HEIGHT) : NULL;
    if (!picture)
        boot_stop("SDL could not open a window: %s", SDL_GetError());
    /* the two textures that are stretched smoothly are made while the hint says "linear" */
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    smooth = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET,
                               S32_VIDEO_MAX_WIDTH * SMOOTH_FACTOR, S32_VIDEO_HEIGHT * SMOOTH_FACTOR);
    blur_big = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 80, 56);
    blur_small = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 20, 14);
    lines = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 1, S32_VIDEO_HEIGHT * 2);
    if (lines)
    {
        uint32_t rows[S32_VIDEO_HEIGHT * 2];
        for (int i = 0; i < S32_VIDEO_HEIGHT * 2; i++)
            rows[i] = i & 1 ? 0xff000000u : 0u;       /* each game line: one clear half, one dark half */
        SDL_UpdateTexture(lines, NULL, rows, 4);
        SDL_SetTextureBlendMode(lines, SDL_BLENDMODE_BLEND);
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    load_controls();
    show_choice();
    open_speaker();
    restore_fullscreen();
}

static void open_pads(void)
{
    int player = 0;
    for (int i = 0; i < SDL_NumJoysticks() && player < 4; i++)
        if (SDL_IsGameController(i))
        {
            if (!pads[player])
                pads[player] = SDL_GameControllerOpen(i);
            player++;
        }
}

/* ---- controls.txt: which keys and buttons do what ---- */

#define MAX_BIND 6
typedef struct
{
    const char *name, *fallback;
    int count, value[MAX_BIND];
} binding;

/* keyboard: six per player (up, down, left, right, button 1, button 2) for players 1-4, then the rest */
static binding keys[] = {
    {"p1_up", "Up"}, {"p1_down", "Down"}, {"p1_left", "Left"}, {"p1_right", "Right"}, {"p1_button1", "Z"}, {"p1_button2", "X"},
    {"p2_up", "I"}, {"p2_down", "K"}, {"p2_left", "J"}, {"p2_right", "L"}, {"p2_button1", "N"}, {"p2_button2", "M"},
    {"p3_up", ""}, {"p3_down", ""}, {"p3_left", ""}, {"p3_right", ""}, {"p3_button1", ""}, {"p3_button2", ""},
    {"p4_up", ""}, {"p4_down", ""}, {"p4_left", ""}, {"p4_right", ""}, {"p4_button1", ""}, {"p4_button2", ""},
    {"service", "9"}, {"test", "F2"}, {"coin1", "5"}, {"coin2", "6"},
    {"start1", "1"}, {"start2", "2"}, {"start3", "3"}, {"start4", "4"}
};
#define KEY_COUNT ((int)(sizeof(keys) / sizeof(keys[0])))
enum { KEY_SERVICE = 24, KEY_TEST, KEY_COIN1, KEY_COIN2, KEY_START1 };

/* controller buttons, the same for every controller (the left stick always steers too) */
static binding buttons[] = {
    {"pad_up", "DPUp"}, {"pad_down", "DPDown"}, {"pad_left", "DPLeft"}, {"pad_right", "DPRight"},
    {"pad_button1", "X, Y"}, {"pad_button2", "A, B"}, {"pad_coin", "Back"}, {"pad_start", "Start"}
};
#define BUTTON_COUNT ((int)(sizeof(buttons) / sizeof(buttons[0])))
enum { PAD_UP, PAD_DOWN, PAD_LEFT, PAD_RIGHT, PAD_BUTTON1, PAD_BUTTON2, PAD_COIN, PAD_START };

static int same_name(const char *a, const char *b)
{
    for (; *a && *b; a++, b++)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return 0;
    return *a == *b;
}

/* "Z, X" -> the keys or buttons it names */
static void parse_list(binding *bind, const char *text, int is_button)
{
    char item[64];
    bind->count = 0;
    while (*text)
    {
        int length = 0;
        while (*text == ' ' || *text == '\t' || *text == ',')
            text++;
        while (*text && *text != ',' && length < (int)sizeof(item) - 1)
            item[length++] = *text++;
        while (length && (item[length - 1] == ' ' || item[length - 1] == '\t' || item[length - 1] == '\r' || item[length - 1] == '\n'))
            length--;
        item[length] = 0;
        if (!length)
            continue;
        const int code = is_button ? (int)SDL_GameControllerGetButtonFromString(item) : (int)SDL_GetScancodeFromName(item);
        if (code == (is_button ? (int)SDL_CONTROLLER_BUTTON_INVALID : (int)SDL_SCANCODE_UNKNOWN))
            printf("controls.txt: I don't know the %s \"%s\" (for %s)\n", is_button ? "button" : "key", item, bind->name);
        else if (bind->count < MAX_BIND)
            bind->value[bind->count++] = code;
    }
}

static void write_default_controls(void)
{
    FILE *file = fopen("controls.txt", "w");
    if (!file)
        return;
    fputs("# Arabian Fight controls. Change what is after the = sign, save, and press F5 in the game.\n"
          "# Several keys or buttons can be listed, separated by commas. Leave it empty for none.\n"
          "# Key names: letters and digits (Z, 5), Up, Down, Left, Right, Space, Return, Left Shift,\n"
          "#   Right Ctrl, Keypad 4, F1 ... (the names SDL uses: libsdl.org/wiki/SDL_Scancode)\n"
          "# Controller buttons: A, B, X, Y, Back, Start, LeftShoulder, RightShoulder, LeftStick,\n"
          "#   RightStick, DPUp, DPDown, DPLeft, DPRight\n"
          "# F6 and F7 turn the volume down and up and keep the volume line below up to date.\n\n"
          "volume = 100\n\n# Keyboard (button1 is Attack, button2 is Jump)\n", file);
    for (int i = 0; i < KEY_COUNT; i++)
    {
        if (i % 6 == 0 && i < 24)
            fputc('\n', file);
        if (i == 24)
            fputs("\n# Coins, starts, service and the test menu\n", file);
        fprintf(file, "%s = %s\n", keys[i].name, keys[i].fallback);
    }
    fputs("\n# Controllers (all of them the same)\n", file);
    for (int i = 0; i < BUTTON_COUNT; i++)
        fprintf(file, "%s = %s\n", buttons[i].name, buttons[i].fallback);
    fclose(file);
}

static void load_controls(void)
{
    char line[256];
    FILE *file;

    for (int i = 0; i < KEY_COUNT; i++)
        parse_list(&keys[i], keys[i].fallback, 0);
    for (int i = 0; i < BUTTON_COUNT; i++)
        parse_list(&buttons[i], buttons[i].fallback, 1);
    file = fopen("controls.txt", "r");
    if (!file)
    {
        write_default_controls();
        return;
    }
    while (fgets(line, sizeof(line), file))
    {
        char *equals, *name = line, *end;
        if ((end = strchr(line, '#')) != NULL)
            *end = 0;
        equals = strchr(line, '=');
        if (!equals)
            continue;
        *equals = 0;
        while (*name == ' ' || *name == '\t')
            name++;
        end = name + strlen(name);
        while (end > name && (end[-1] == ' ' || end[-1] == '\t'))
            *--end = 0;
        if (same_name(name, "volume"))
        {
            volume = atoi(equals + 1);
            volume = volume < 0 ? 0 : volume > 100 ? 100 : volume;
            continue;
        }
        for (int i = 0; i < KEY_COUNT; i++)
            if (same_name(name, keys[i].name))
                goto found_key;
        for (int i = 0; i < BUTTON_COUNT; i++)
            if (same_name(name, buttons[i].name))
            {
                parse_list(&buttons[i], equals + 1, 1);
                goto next_line;
            }
        if (*name)
            printf("controls.txt: I don't know what \"%s\" is\n", name);
        continue;
    found_key:
        for (int i = 0; i < KEY_COUNT; i++)
            if (same_name(name, keys[i].name))
                parse_list(&keys[i], equals + 1, 0);
    next_line:;
    }
    fclose(file);
}

static int strncasecmp_ascii(const char *a, const char *b)    /* does a start with b, any case? */
{
    for (; *b; a++, b++)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return 1;
    return 0;
}

/* keep the volume line of controls.txt up to date, changing nothing else */
static void save_volume(void)
{
    static char lines[300][256];
    int count = 0, done = 0;
    FILE *file = fopen("controls.txt", "r");
    if (!file)
        return;
    while (count < 300 && fgets(lines[count], sizeof(lines[0]), file))
        count++;
    fclose(file);
    file = fopen("controls.txt", "w");
    if (!file)
        return;
    for (int i = 0; i < count; i++)
    {
        const char *at = lines[i];
        while (*at == ' ' || *at == '\t')
            at++;
        if (!done && tolower((unsigned char)at[0]) == 'v' &&
            (at[6] == ' ' || at[6] == '=' || at[6] == '\t') && !strncasecmp_ascii(at, "volume"))
        {
            fprintf(file, "volume = %d\n", volume);
            done = 1;
        }
        else
            fputs(lines[i], file);
    }
    if (!done)
        fprintf(file, "volume = %d\n", volume);
    fclose(file);
}

static int key_down(const Uint8 *state, const binding *bind)
{
    for (int i = 0; i < bind->count; i++)
        if (state[bind->value[i]])
            return 1;
    return 0;
}

static int button_down(SDL_GameController *pad, const binding *bind)
{
    for (int i = 0; i < bind->count; i++)
        if (SDL_GameControllerGetButton(pad, (SDL_GameControllerButton)bind->value[i]))
            return 1;
    return 0;
}

static unsigned from_pad(SDL_GameController *pad)
{
    unsigned bits = 0;
    int x, y;

    if (!pad)
        return 0;
    x = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX);
    y = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY);
    if (x < -12000 || button_down(pad, &buttons[PAD_LEFT])) bits |= LEFT;
    if (x > 12000 || button_down(pad, &buttons[PAD_RIGHT])) bits |= RIGHT;
    if (y < -12000 || button_down(pad, &buttons[PAD_UP])) bits |= UP;
    if (y > 12000 || button_down(pad, &buttons[PAD_DOWN])) bits |= DOWN;
    if (button_down(pad, &buttons[PAD_BUTTON1])) bits |= BUTTON1;
    if (button_down(pad, &buttons[PAD_BUTTON2])) bits |= BUTTON2;
    return bits;
}

static void read_controls(void)
{
    const Uint8 *key = SDL_GetKeyboardState(NULL);
    unsigned player[4] = {0, 0, 0, 0};
    unsigned service = 0, start34 = 0;

    for (int i = 0; i < 4; i++)
    {
        const binding *mine = &keys[i * 6];
        if (key_down(key, &mine[0])) player[i] |= UP;
        if (key_down(key, &mine[1])) player[i] |= DOWN;
        if (key_down(key, &mine[2])) player[i] |= LEFT;
        if (key_down(key, &mine[3])) player[i] |= RIGHT;
        if (key_down(key, &mine[4])) player[i] |= BUTTON1;
        if (key_down(key, &mine[5])) player[i] |= BUTTON2;
    }
    if (key_down(key, &keys[KEY_SERVICE])) service |= 0x01;
    if (key_down(key, &keys[KEY_TEST])) service |= 0x02;
    if (key_down(key, &keys[KEY_COIN1])) service |= 0x04;
    if (key_down(key, &keys[KEY_COIN2])) service |= 0x08;
    if (key_down(key, &keys[KEY_START1])) service |= 0x10;
    if (key_down(key, &keys[KEY_START1 + 1])) service |= 0x20;
    if (key_down(key, &keys[KEY_START1 + 2])) start34 |= 0x01;
    if (key_down(key, &keys[KEY_START1 + 3])) start34 |= 0x02;

    open_pads();
    for (int i = 0; i < 4; i++)
    {
        player[i] |= from_pad(pads[i]);
        if (!pads[i])
            continue;
        if (button_down(pads[i], &buttons[PAD_COIN]))
            service |= i == 1 || i == 3 ? 0x08 : 0x04;
        if (button_down(pads[i], &buttons[PAD_START]))
        {
            if (i < 2) service |= 0x10u << i;
            else start34 |= 1u << (i - 2);
        }
    }

    /* the board's inputs are 0 when pressed */
    s32_board.input.port_a = (uint8_t)~player[0];
    s32_board.input.port_b = (uint8_t)~player[1];
    s32_board.input.port_e = (uint8_t)~service;
    s32_extra[0] = (uint8_t)~player[2];
    s32_extra[1] = (uint8_t)~player[3];
    s32_extra[2] = (uint8_t)~start34;
}

/* the picture, in the biggest box of its own shape that fits the window (10:7, or 16:9 in widescreen), in
   whole multiples of its size if asked. Nothing is ever stretched out of shape: spare room stays black. */
static void draw_picture(const SDL_Rect *seen, int shape_width, int inner_width)
{
    int width, height;
    SDL_Rect box, outer;

    SDL_GetRendererOutputSize(renderer, &width, &height);
    if (mode_choice == 1 && width >= shape_width && height >= S32_VIDEO_HEIGHT)
    {
        const int times = width / shape_width < height / S32_VIDEO_HEIGHT ? width / shape_width : height / S32_VIDEO_HEIGHT;
        box.w = shape_width * times;
        box.h = S32_VIDEO_HEIGHT * times;
    }
    else if ((long long)width * S32_VIDEO_HEIGHT > (long long)height * shape_width)
    {
        box.h = height;
        box.w = (int)((long long)height * shape_width / S32_VIDEO_HEIGHT);
    }
    else
    {
        box.w = width;
        box.h = (int)((long long)width * S32_VIDEO_HEIGHT / shape_width);
    }
    box.x = (width - box.w) / 2;
    box.y = (height - box.h) / 2;
    outer = box;

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    if (inner_width && blur_big && blur_small)
    {
        /* the sides: this frame shrunk twice, then stretched over the whole 16:9 box and dimmed */
        SDL_SetRenderTarget(renderer, blur_big);
        SDL_RenderCopy(renderer, picture, seen, NULL);
        SDL_SetRenderTarget(renderer, blur_small);
        SDL_RenderCopy(renderer, blur_big, NULL, NULL);
        SDL_SetRenderTarget(renderer, NULL);
        SDL_SetTextureColorMod(blur_small, 100, 100, 100);
        SDL_RenderCopy(renderer, blur_small, NULL, &outer);
        box.w = (int)((long long)outer.w * inner_width / shape_width);     /* the real picture, in the middle */
        box.x = outer.x + (outer.w - box.w) / 2;
    }
    if (mode_choice == 2 && smooth)
    {
        /* sharp pixels at four times the size first, then smooth: no blur across the pixels' middles */
        const SDL_Rect big = { 0, 0, seen->w * SMOOTH_FACTOR, S32_VIDEO_HEIGHT * SMOOTH_FACTOR };
        SDL_SetRenderTarget(renderer, smooth);
        SDL_RenderCopy(renderer, picture, seen, &big);
        SDL_SetRenderTarget(renderer, NULL);
        SDL_RenderCopy(renderer, smooth, &big, &box);
    }
    else
        SDL_RenderCopy(renderer, picture, seen, &box);
    if (line_choice && lines)
    {
        SDL_SetTextureAlphaMod(lines, line_strength[line_choice]);
        SDL_RenderCopy(renderer, lines, NULL, &outer);
    }
}

void play_frame(void)
{
    static Uint64 due;
    const Uint64 second = SDL_GetPerformanceFrequency();
    const uint32_t *pixels;
    SDL_Rect seen = {0, 0, 0, S32_VIDEO_HEIGHT};
    SDL_Event event;
    int width, shape, inner;

    while (SDL_PollEvent(&event))
    {
        if (event.type == SDL_QUIT || (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE))
            boot_stop("you closed the game");
        if (event.type == SDL_KEYDOWN && !event.key.repeat && (event.key.keysym.mod & KMOD_ALT) &&
            (event.key.keysym.sym == SDLK_RETURN || event.key.keysym.sym == SDLK_KP_ENTER))
            toggle_fullscreen();
        if (event.type == SDL_KEYDOWN && !event.key.repeat && event.key.keysym.sym == SDLK_F5)
        {
            load_controls();
            printf("controls.txt read again\n");
        }
        if (event.type == SDL_KEYDOWN && (event.key.keysym.sym == SDLK_F6 || event.key.keysym.sym == SDLK_F7))
        {
            volume += event.key.keysym.sym == SDLK_F7 ? 5 : -5;
            volume = volume < 0 ? 0 : volume > 100 ? 100 : volume;
            show_choice();
            save_volume();
        }
        if (event.type == SDL_KEYDOWN && !event.key.repeat)
        {
            if (event.key.keysym.sym == SDLK_F8) line_choice = (line_choice + 1) % 3;
            else if (event.key.keysym.sym == SDLK_F9) next_size();
            else if (event.key.keysym.sym == SDLK_F10) mode_choice = (mode_choice + 1) % 3;
            else if (event.key.keysym.sym == SDLK_F11)
            {
                wide_choice = (wide_choice + 1) % 3;
                s32_video_set_wide(wide_choice == 2);
                if (wide_choice && !is_16_9(size_choice))
                {
                    match_size_to_widescreen();
                    apply_size();
                }
            }
            else continue;
            show_choice();
            save_picture();
        }
    }
    read_controls();
    play_sound();

    pixels = s32_video_frame(&width);
    seen.w = width;
    shape = 320;
    inner = 0;
    if (wide_choice == 1 && width == 320)
    {
        shape = WIDE_VIEW;
        inner = 320;
    }
    else if (wide_choice == 2 && s32_video_side() && width >= WIDE_VIEW)
    {
        seen.x = (width - WIDE_VIEW) / 2;     /* the middle 398 of the 416 */
        seen.w = WIDE_VIEW;
        shape = WIDE_VIEW;
    }
    SDL_UpdateTexture(picture, NULL, pixels, S32_VIDEO_MAX_WIDTH * 4);
    draw_picture(&seen, shape, inner);
    SDL_RenderPresent(renderer);

    due += second / S32_FRAME_RATE;
    if (SDL_GetPerformanceCounter() > due + second / 10)
        due = SDL_GetPerformanceCounter();        /* fell behind: don't rush to catch up */
    while (SDL_GetPerformanceCounter() < due)
        SDL_Delay(1);
}
#else
typedef int play_is_only_built_with_PLAY;
#endif
