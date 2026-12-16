#pragma once

#include <raylib.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define RECT(x, y, w, h) ((Rectangle){x, y, w, h})
#define WIDTH 580

static const Color ink = {30, 40, 54, 255}, muted = {81, 95, 113, 255}, blue = {32, 93, 188, 255};
static const Color border = {192, 201, 213, 255}, pale = {232, 240, 253, 255}, paper = {247, 249, 251, 255};
static const Color danger = {171, 47, 38, 255};
static Font regular, bold;

static Font load_font(const char *name) {
    const char *path = TextFormat("%sfonts/%s", GetApplicationDirectory(), name);
    if (!FileExists(path)) path = TextFormat("%s../Resources/fonts/%s", GetApplicationDirectory(), name);
    int glyphs[1024], n = 0;
    for (int c = 32; c <= 591; ++c)
        glyphs[n++] = c;
    for (int c = 0x370; c <= 0x4ff; ++c)
        glyphs[n++] = c;
    glyphs[n++] = 0x2026;
    glyphs[n++] = 0x2019;
    Font font = LoadFontEx(path, 40, glyphs, n);
    SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
    return font;
}

static float width(Font font, const char *s, int size) { return MeasureTextEx(font, s, size, 0).x; }

static void text(Font font, const char *s, float x, float y, int size, Color color) {
    DrawTextEx(font, s, (Vector2){roundf(x), roundf(y)}, size, 0, color);
}

static void centered(Rectangle r, const char *s, Color color) {
    text(bold, s, r.x + (r.width - width(bold, s, 19)) / 2, r.y + (r.height - 19) / 2, 19, color);
}

static void box(Rectangle r, Color fill, Color line) {
    DrawRectangleRounded(r, 12 / fminf(r.width, r.height), 8, line);
    r.x++;
    r.y++;
    r.width -= 2;
    r.height -= 2;
    DrawRectangleRounded(r, 10 / fminf(r.width, r.height), 8, fill);
}

typedef enum {
    NONE,
    LINK,
    PASTE,
    VIDEO,
    AUDIO,
    FORMAT,
    FOLDER,
    CHOOSE,
    ADVANCED,
    QUALITY,
    BROWSER,
    METADATA,
    THUMB,
    PLAYLIST,
    IGNORE,
    SUBS,
    TEMPLATE,
    DETAILS,
    OPEN,
    DOWNLOAD,
    BACK,
    COPY,
    STAY,
    QUIT,
    CONTROL_COUNT
} Control;

typedef struct {
    Control focus, pressed, menu, last_focus;
    bool enabled[CONTROL_COUNT];
    bool blocked, tabbed, changed;
    int cursor, anchor, scroll;
    Vector2 mouse;
    bool down, held, up, enter, space, escape;
    int move;
    Rectangle popup;
    const char **items;
    int count, highlight, *selected;
    const char *error;
} UI;

// A quick shortcut can begin and end between two frames.
#ifdef __APPLE__
void init_shortcuts(void);
bool take_command_flag(void);
#endif
static bool queued[KEY_KB_MENU + 1];
static bool pressed(int key) { return queued[key] || IsKeyPressed(key); }

static bool shortcut(void) {
    if (pressed(KEY_LEFT_SUPER) || pressed(KEY_RIGHT_SUPER) || pressed(KEY_LEFT_CONTROL) ||
        pressed(KEY_RIGHT_CONTROL))
        return true;
    return IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL) || IsKeyDown(KEY_LEFT_SUPER) ||
           IsKeyDown(KEY_RIGHT_SUPER);
}

static bool shift(void) { return IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT); }
static bool repeat(int key) { return pressed(key) || IsKeyPressedRepeat(key); }

static void focus(UI *ui, Control id) {
    ui->focus = id;
    ui->cursor = ui->anchor = ui->scroll = 0;
}

static void begin_input(UI *ui) {
    memset(queued, 0, sizeof queued);
    for (int key; (key = GetKeyPressed()) > 0;) {
        if (key < COUNT(queued)) queued[key] = true;
    }
#ifdef __APPLE__
    if (take_command_flag()) queued[KEY_LEFT_SUPER] = true;
#endif
    ui->mouse = GetMousePosition();
    ui->down = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    ui->up = IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
    ui->held = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    ui->enter = pressed(KEY_ENTER) || pressed(KEY_KP_ENTER);
    ui->space = pressed(KEY_SPACE);
    ui->escape = pressed(KEY_ESCAPE);
    ui->move = repeat(KEY_DOWN) - repeat(KEY_UP);
    ui->changed = false;
    ui->blocked = ui->menu != NONE;
    if (ui->down) {
        ui->pressed = NONE;
        ui->tabbed = false;
        if (!ui->menu) {
            ui->last_focus = ui->focus;
            ui->focus = NONE;
            ui->error = NULL;
        }
    }
    if (pressed(KEY_TAB)) {
        ui->menu = NONE;
        int step = shift() ? CONTROL_COUNT - 1 : 1;
        for (int i = 1; i <= CONTROL_COUNT; ++i) {
            Control id = (ui->focus + i * step) % CONTROL_COUNT;
            if (ui->enabled[id]) {
                focus(ui, id);
                ui->tabbed = true;
                break;
            }
        }
    }
    memset(ui->enabled, 0, sizeof ui->enabled);
    SetMouseCursor(MOUSE_CURSOR_DEFAULT);
}

static bool hot(UI *ui, Rectangle r) { return !ui->blocked && CheckCollisionPointRec(ui->mouse, r); }

static bool activate(UI *ui, Control id, Rectangle r, bool enabled) {
    if (!enabled || ui->blocked) return false;
    ui->enabled[id] = true;
    if (ui->tabbed && ui->focus == id)
        DrawRectangleRounded(RECT(r.x - 3, r.y - 3, r.width + 6, r.height + 6), 0.32f, 8,
                             (Color){157, 191, 242, 255});
    if (hot(ui, r)) {
        SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
        if (ui->down) {
            focus(ui, id);
            ui->pressed = id;
        }
        if (ui->up && ui->pressed == id) return true;
    }
    return ui->focus == id && (ui->enter || ui->space);
}

static bool button(UI *ui, Control id, Rectangle r, const char *title, bool enabled, bool primary) {
    bool clicked = activate(ui, id, r, enabled);
    bool hover = enabled && hot(ui, r);
    Color fill = primary ? (hover ? (Color){22, 74, 157, 255} : blue) : (hover ? pale : WHITE);
    if (!enabled) fill = (Color){228, 233, 239, 255};
    box(r, fill, primary ? fill : border);
    centered(r, title, !enabled ? muted : primary ? WHITE : (id == QUIT ? danger : ink));
    return clicked;
}

static void check(UI *ui, Control id, float x, float y, const char *title, bool *value, bool enabled) {
    if (activate(ui, id, RECT(x - 3, y - 4, 251, 26), enabled)) {
        *value = !*value;
        ui->changed = true;
    }
    Color mark = enabled ? blue : muted;
    box(RECT(x, y, 18, 18), *value ? mark : WHITE, *value ? mark : border);
    if (*value) {
        DrawLineEx((Vector2){x + 4, y + 9}, (Vector2){x + 8, y + 13}, 2, WHITE);
        DrawLineEx((Vector2){x + 7, y + 13}, (Vector2){x + 14, y + 5}, 2, WHITE);
    }
    text(regular, title, x + 26, y - 1, 18, enabled ? ink : muted);
}

static void dropdown(UI *ui, Control id, Rectangle r, const char **items, int count, int *index, bool enabled) {
    if (activate(ui, id, r, enabled) || (!ui->blocked && enabled && ui->focus == id && ui->move)) {
        ui->menu = id;
        ui->highlight = *index;
        ui->blocked = true;
        ui->enter = ui->space = ui->up = false;
    }
    box(r, enabled ? WHITE : paper, ui->menu == id || (enabled && hot(ui, r)) ? blue : border);
    text(regular, items[*index], r.x + 12, r.y + 9, 19, enabled ? ink : muted);
    float x = r.x + r.width - 20, y = r.y + r.height / 2;
    DrawLineEx((Vector2){x - 5, y - 2}, (Vector2){x, y + 3}, 2, muted);
    DrawLineEx((Vector2){x, y + 3}, (Vector2){x + 5, y - 2}, 2, muted);
    if (ui->menu == id) {
        ui->items = items;
        ui->count = count;
        ui->selected = index;
        ui->popup =
            RECT(r.x, fminf(r.y + r.height + 3, GetScreenHeight() - count * 32 - 12), r.width, count * 32 + 8);
    }
}

static void draw_menu(UI *ui) {
    Rectangle r = ui->popup;
    box(r, WHITE, border);
    if (ui->move) ui->highlight = (ui->highlight + ui->move + ui->count) % ui->count;
    bool choose = ui->enter || ui->space;
    for (int i = 0; i < ui->count; i++) {
        Rectangle row = RECT(r.x + 4, r.y + 4 + 32 * i, r.width - 8, 32);
        if (CheckCollisionPointRec(ui->mouse, row) &&
            (GetMouseDelta().x || GetMouseDelta().y || ui->down || ui->up)) {
            ui->highlight = i;
            if (ui->up && ui->pressed == ui->menu) choose = true;
            if (ui->down) ui->pressed = ui->menu;
        }
        if (i == ui->highlight) DrawRectangleRounded(row, 0.25f, 6, pale);
        text(i == *ui->selected ? bold : regular, ui->items[i], row.x + 8, row.y + 6, 19,
             i == *ui->selected ? blue : ink);
    }
    if (choose) {
        *ui->selected = ui->highlight;
        ui->changed = true;
    }
    if (choose || ui->escape || (ui->down && !CheckCollisionPointRec(ui->mouse, r))) ui->menu = NONE;
}

// Cursor and selection are UTF-8 byte offsets, always at character boundaries.
static int previous(const char *s, int pos) {
    if (pos > 0) do {
            pos--;
        } while (pos && (s[pos] & 0xc0) == 0x80);
    return pos;
}
static int next(const char *s, int pos) {
    if (s[pos]) do {
            pos++;
        } while ((s[pos] & 0xc0) == 0x80);
    return pos;
}
static float prefix_width(char *s, int pos) {
    char saved = s[pos];
    s[pos] = 0;
    float w = width(regular, s, 19);
    s[pos] = saved;
    return w;
}

static void replace(UI *ui, char *s, int capacity, const char *value) {
    int first = ui->anchor < ui->cursor ? ui->anchor : ui->cursor;
    int last = ui->anchor > ui->cursor ? ui->anchor : ui->cursor;
    size_t n = strlen(value);
    if (n + strlen(s) - (last - first) >= (size_t)capacity || strpbrk(value, "\n\r\t")) {
        ui->error = "Use a shorter value on a single line.";
        return;
    }
    memmove(s + first + n, s + last, strlen(s + last) + 1);
    memcpy(s + first, value, n);
    ui->cursor = ui->anchor = first + (int)n;
    ui->changed = true;
    ui->error = NULL;
}

static void paste(UI *ui, char *s, int capacity) {
    const char *clip = GetClipboardText();
    if (!clip) {
        ui->error = "Copy some text first, then paste.";
        return;
    }
    clip += strspn(clip, " \t\r\n");
    size_t n = strlen(clip);
    while (n && strchr(" \t\r\n", clip[n - 1]))
        n--;
    if (!n || n >= (size_t)capacity) {
        ui->error = n ? "That text is too long. Try a shorter value." : "Copy some text first, then paste.";
        return;
    }
    char *copy = malloc(n + 1);
    if (!copy) return;
    memcpy(copy, clip, n);
    copy[n] = 0;
    replace(ui, s, capacity, copy);
    free(copy);
}

static void edit(UI *ui, char *s, int capacity) {
    int end = (int)strlen(s);
    bool cmd = shortcut();
    if (cmd && pressed(KEY_A)) {
        ui->anchor = 0;
        ui->cursor = end;
    }
    if (cmd && (pressed(KEY_C) || pressed(KEY_X)) && ui->anchor != ui->cursor) {
        int left = ui->anchor < ui->cursor ? ui->anchor : ui->cursor;
        int right = ui->anchor > ui->cursor ? ui->anchor : ui->cursor;
        char saved = s[right];
        s[right] = 0;
        SetClipboardText(s + left);
        s[right] = saved;
        if (pressed(KEY_X)) replace(ui, s, capacity, "");
    } else if (cmd && pressed(KEY_V))
        paste(ui, s, capacity);
    else if (repeat(KEY_BACKSPACE) || repeat(KEY_DELETE)) {
        if (ui->anchor == ui->cursor)
            ui->anchor = repeat(KEY_BACKSPACE) ? previous(s, ui->cursor) : next(s, ui->cursor);
        replace(ui, s, capacity, "");
    } else if (repeat(KEY_LEFT) || repeat(KEY_RIGHT) || repeat(KEY_HOME) || repeat(KEY_END)) {
        if (repeat(KEY_HOME) || (cmd && repeat(KEY_LEFT)))
            ui->cursor = 0;
        else if (repeat(KEY_END) || cmd)
            ui->cursor = end;
        else if (!shift() && ui->cursor != ui->anchor)
            ui->cursor = repeat(KEY_LEFT) ? fminf(ui->cursor, ui->anchor) : fmaxf(ui->cursor, ui->anchor);
        else
            ui->cursor = repeat(KEY_LEFT) ? previous(s, ui->cursor) : next(s, ui->cursor);
        if (!shift()) ui->anchor = ui->cursor;
    }
    for (int c; (c = GetCharPressed()) != 0;) {
        if (!cmd && c >= 32 && c != 127) {
            int bytes;
            const char *value = CodepointToUTF8(c, &bytes);
            replace(ui, s, capacity, value);
        }
    }
}

static void field(UI *ui, Control id, Rectangle r, char *s, int capacity, const char *hint, bool enabled) {
    ui->enabled[id] = enabled && !ui->blocked;
    if (enabled && hot(ui, r)) {
        SetMouseCursor(MOUSE_CURSOR_IBEAM);
        if (ui->down) {
            if (ui->last_focus != id) {
                ui->scroll = 0;
            }
            ui->pressed = id;
            ui->focus = id;
        }
    }
    bool active = enabled && !ui->blocked && ui->focus == id;
    if (active) {
        if (ui->tabbed && pressed(KEY_TAB)) ui->cursor = (int)strlen(s);
        if (ui->pressed == id && (ui->down || ui->held)) {
            float x = ui->mouse.x - r.x - 11 + ui->scroll;
            int pos = 0;
            while (s[pos] && prefix_width(s, next(s, pos)) < x + 3)
                pos = next(s, pos);
            ui->cursor = pos;
            if (ui->down && (!shift() || ui->last_focus != id)) ui->anchor = pos;
        }
        edit(ui, s, capacity);
    }
    box(r, enabled ? WHITE : paper, active ? blue : border);
    int x = r.x + 11, y = r.y + 9;
    BeginScissorMode(x - 1, r.y, r.width - 20, r.height);
    if (active) {
        int cursor = prefix_width(s, ui->cursor), anchor = prefix_width(s, ui->anchor);
        ui->scroll = fmaxf(0, fminf(ui->scroll, cursor));
        ui->scroll = fmaxf(ui->scroll, cursor - r.width + 23);
        x -= ui->scroll;
        DrawRectangle(x + fminf(cursor, anchor), y - 1, abs(cursor - anchor), 22, (Color){193, 218, 253, 255});
        if (fmod(GetTime(), 1) < 0.65) DrawRectangle(x + cursor, y, 1, 20, blue);
    }
    text(regular, *s ? s : hint, x, y, 19, *s && enabled ? ink : muted);
    EndScissorMode();
}
