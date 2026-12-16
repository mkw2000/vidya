#define _POSIX_C_SOURCE 200809L
#include "downloader.h"
#include "ui.h"
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

enum { COMPACT = 380, EXPANDED = 646 };
typedef struct {
    UI ui;
    Downloader job;
    char url[2048], folder[1024], pattern[512];
    int video_format, audio_format, quality, bitrate, browser;
    bool audio, metadata, thumbnail, playlist, ignore_errors, subtitles;
    bool advanced, details, confirm, quit, running, result;
    int log_scroll, log_x;
    float wheel;
    double copied;
} App;

static void init_app(App *a) {
    downloader_init(&a->job);
    a->audio_format = 6;
    a->video_format = 1;
    a->metadata = true;
    strcpy(a->folder, "~/Downloads");
    focus(&a->ui, LINK);
}

static void choose_folder(App *a) {
#ifdef __APPLE__
    const char *command = "osascript -e 'POSIX path of (choose folder with prompt \"Save downloads to\")'";
#else
    const char *command =
        "if command -v zenity >/dev/null; then zenity --file-selection --directory; "
        "elif command -v kdialog >/dev/null; then kdialog --getexistingdirectory; else exit 127; fi";
#endif
    FILE *pipe = popen(command, "r");
    if (!pipe) {
        a->ui.error = "Could not open the folder picker. Enter the path instead.";
        return;
    }
    char path[4096];
    bool read_path = fgets(path, sizeof path, pipe) != NULL;
    int status = pclose(pipe);
    if (status == -1 || (WIFEXITED(status) && WEXITSTATUS(status) == 127))
        a->ui.error = "Folder picker unavailable. Type the folder path in Save to.";
    if (!read_path || status != 0) return;
    size_t n = strcspn(path, "\r\n");
    if (n > 1 && path[n - 1] == '/') n--;
    if (!n || n >= sizeof a->folder) {
        a->ui.error = "Choose a shorter folder path.";
        return;
    }
    memcpy(a->folder, path, n);
    a->folder[n] = 0;
    a->ui.error = NULL;
    a->ui.changed = true;
}

static void open_folder(App *a) {
    pid_t pid = fork();
    if (pid == 0) {
#ifdef __APPLE__
        execl("/usr/bin/open", "open", "--", a->job.output_dir, (char *)NULL);
#else
        execlp("xdg-open", "xdg-open", a->job.output_dir, (char *)NULL);
#endif
        _exit(127);
    }
    int status;
    if (pid < 0 || waitpid(pid, &status, 0) < 0 || status != 0)
        a->ui.error = "Could not open the folder. Check the path in Save to.";
}

static bool valid_link(const char *url) {
    const char *host = !strncmp(url, "https://", 8) ? url + 8 : !strncmp(url, "http://", 7) ? url + 7 : NULL;
    return host && strcspn(host, "/?#:") > 0 && !strpbrk(host, " \t\r\n");
}

static void start(App *a) {
    Downloader *d = &a->job;
    if (a->running || !valid_link(a->url)) return;
    const char *path = *a->folder ? a->folder : "~/Downloads";
    const char *home = getenv("HOME");
    int n;
    if (home && path[0] == '~' && path[1] == '/')
        n = snprintf(d->output_dir, sizeof d->output_dir, "%s%s", home, path + 1);
    else
        n = snprintf(d->output_dir, sizeof d->output_dir, "%s", path);
    if (n < 1 || n >= (int)sizeof d->output_dir || d->output_dir[0] != '/' ||
        (FileExists(d->output_dir) && !DirectoryExists(d->output_dir))) {
        a->ui.error = "Choose a folder or enter a full folder path.";
        return;
    }
    strcpy(d->url, a->url);
    strcpy(d->filename_template, a->pattern);
    d->audio_only = a->audio;
    d->audio_format_index = a->audio_format;
    d->video_container_index = a->video_format;
    d->convert_output = (a->audio ? a->audio_format : a->video_format) != 0;
    d->quality_index = a->quality;
    d->audio_quality_index = a->bitrate;
    d->cookie_browser_index = a->browser;
#ifdef __linux__
    if (a->browser >= 2) d->cookie_browser_index++; // Safari is absent from the Linux menu.
#endif
    d->download_subs = !a->audio && a->subtitles;
    d->embed_metadata = a->metadata;
    d->embed_thumbnail = a->thumbnail;
    d->download_playlist = a->playlist;
    d->ignore_errors = a->ignore_errors;
    a->ui.error = NULL;
    a->result = false;
    a->log_scroll = a->log_x = 0;
    a->running = downloader_start(d);
    if (!a->running) a->ui.error = "Could not start downloading. Check Details and try again.";
    focus(&a->ui, NONE);
}

static void finish(App *a) {
    if (a->running && atomic_load(&a->job.done)) {
        downloader_join(&a->job);
        a->running = false;
        a->result = true;
        a->confirm = false;
        focus(&a->ui, LINK);
        a->ui.cursor = (int)strlen(a->url);
    }
}

static void label(const char *s, int x, int y) { text(bold, s, x, y, 18, ink); }

static void advanced(App *a) {
    UI *ui = &a->ui;
    bool enabled = !a->running;
    static const char *qualities[] = {"Best available", "1080p", "720p", "480p", "Lowest available"};
    static const char *rates[] = {"Best available", "320 kbps", "192 kbps", "128 kbps", "64 kbps"};
    static const char *browsers[] = {"Automatic", "Never use cookies",
#ifdef __APPLE__
                                     "Safari",
#endif
                                     "Chrome",    "Firefox",           "Edge", "Brave"};
    int fmt = a->audio_format;
    Rectangle menu = RECT(24, 311, 258, 38);
    if (!a->audio) {
        label("Video quality", 24, 287);
        dropdown(ui, QUALITY, menu, qualities, COUNT(qualities), &a->quality, enabled);
    } else if (fmt > 0 && fmt < 5) {
        label("Audio bitrate", 24, 287);
        dropdown(ui, QUALITY, menu, rates, COUNT(rates), &a->bitrate, enabled);
    } else {
        label("Audio quality", 24, 287);
        text(regular,
             fmt == 6   ? "24-bit stereo, 48 kHz"
             : fmt == 5 ? "Lossless compression"
                        : "Original audio quality",
             24, 320, 18, muted);
    }
    label("Browser cookies", 298, 287);
    dropdown(ui, BROWSER, RECT(298, 311, 258, 38), browsers, COUNT(browsers), &a->browser, enabled);
    text(regular,
         a->browser == 0   ? "Automatic uses browser cookies only if the site requires sign-in."
         : a->browser == 1 ? "Sites that require sign-in may not work."
                           : "Uses your signed-in browser session. You may be asked for permission.",
         24, 356, 16, muted);
    bool cover = a->audio && (fmt == 1 || fmt == 2 || fmt == 3 || fmt == 5);
    check(ui, METADATA, 24, 391, "Include metadata", &a->metadata, enabled);
    check(ui, THUMB, 298, 391, cover ? "Embed cover art" : "Save thumbnail as JPEG", &a->thumbnail, enabled);
    check(ui, PLAYLIST, 24, 422, "Download entire playlist", &a->playlist, enabled);
    check(ui, IGNORE, 298, 422, "Continue after errors", &a->ignore_errors, enabled);
    if (!a->audio) check(ui, SUBS, 24, 453, "Save English subtitles", &a->subtitles, enabled);
    label("Filename template (optional)", 24, 482);
    field(ui, TEMPLATE, RECT(24, 506, 532, 38), a->pattern, sizeof a->pattern, "%(title)s [%(id)s].%(ext)s",
          enabled);
}

static void message(const char *s, int y, Color color) {
    char line[512];
    snprintf(line, sizeof line, "%s", s);
    char *split = NULL;
    if (width(regular, line, 17) > 532) {
        for (char *p = line; *p; p++) {
            if (*p == ' ' && prefix_width(line, p - line) <= 532) split = p;
        }
    }
    if (split) {
        *split = 0;
        text(regular, split + 1, 24, y + 18, 17, color);
    }
    text(regular, line, 24, y, 17, color);
}

static void form(App *a) {
    UI *ui = &a->ui;
    bool enabled = !a->running;
    static const char *video[] = {"Original", "MP4 (H.264)", "MKV", "WebM"};
    static const char *audio[] = {"Original", "M4A", "MP3", "Opus", "AAC", "FLAC", "WAV (24-bit, 48 kHz)"};
    bool submit = !ui->blocked && ui->focus == LINK && ui->enter;
    label("Link", 24, 17);
    field(ui, LINK, RECT(24, 41, 422, 38), a->url, sizeof a->url, "Paste a video or playlist link", enabled);
    if (button(ui, PASTE, RECT(456, 41, 100, 38), "Paste", enabled, false)) {
        focus(ui, LINK);
        ui->cursor = (int)strlen(a->url);
        paste(ui, a->url, sizeof a->url);
    }
    label("Download as", 24, 95);
    label("Format", 298, 95);
    box(RECT(24, 119, 258, 38), (Color){228, 233, 239, 255}, border);
    for (int i = 0; i < 2; i++) {
        Rectangle r = RECT(26 + i * 127, 121, 127, 34);
        if (activate(ui, i ? AUDIO : VIDEO, r, enabled)) {
            a->audio = i;
            ui->changed = true;
        }
        if (a->audio == i) box(r, WHITE, border);
        centered(r, i ? "Audio only" : "Video", enabled && a->audio == i ? ink : muted);
    }
    Rectangle format = RECT(298, 119, 258, 38);
    if (a->audio)
        dropdown(ui, FORMAT, format, audio, COUNT(audio), &a->audio_format, enabled);
    else
        dropdown(ui, FORMAT, format, video, COUNT(video), &a->video_format, enabled);
    label("Save to", 24, 173);
    field(ui, FOLDER, RECT(24, 197, 422, 38), a->folder, sizeof a->folder, "~/Downloads", enabled);
    if (button(ui, CHOOSE, RECT(456, 197, 100, 38), "Choose…", enabled, false)) choose_folder(a);
    if (activate(ui, ADVANCED, RECT(24, 246, 185, 28), true)) {
        a->advanced = !a->advanced;
        int h = a->advanced ? EXPANDED : COMPACT;
        Vector2 origin = GetWindowPosition();
        SetWindowSize(WIDTH, h);
        int monitor = GetCurrentMonitor();
        int bottom = GetMonitorPosition(monitor).y + GetMonitorHeight(monitor) - 65;
        if (origin.y + h > bottom)
            SetWindowPosition(origin.x, fmaxf(GetMonitorPosition(monitor).y + 28, bottom - h));
    }
    if (a->advanced)
        DrawTriangle((Vector2){26, 257}, (Vector2){31, 263}, (Vector2){36, 257}, muted);
    else
        DrawTriangle((Vector2){28, 254}, (Vector2){28, 265}, (Vector2){34, 260}, muted);
    text(bold, "Advanced options", 44, 250, 18, muted);
    if (a->advanced) advanced(a);
    if (ui->changed) a->result = false;
    int y = (a->advanced ? EXPANDED : COMPACT) - 94;
    DrawLine(0, y, WIDTH, y, border);
    bool valid = valid_link(a->url);
    bool success = a->result && atomic_load(&a->job.succeeded);
    if (ui->error)
        message(ui->error, y + 5, danger);
    else if (!valid && a->url[0])
        message("Enter one complete link beginning with https:// or http://.", y + 5, danger);
    else if (a->running || a->result) {
        char status[512];
        downloader_copy_status(&a->job, status, sizeof status);
        message(status, y + 5, a->running || success || atomic_load(&a->job.cancelled) ? muted : danger);
    }
    int row = y + 41;
    if (button(ui, DETAILS, RECT(24, row, 100, 38), "Details", true, false)) {
        a->details = true;
        focus(ui, BACK);
    }
    if (success && button(ui, OPEN, RECT(134, row, 136, 38), "Open folder", true, false)) open_folder(a);
    Rectangle action = RECT(346, row, 210, 38);
    if (a->running) {
        bool stopping = atomic_load(&a->job.cancelled);
        if (button(ui, DOWNLOAD, action, stopping ? "Cancelling…" : "Cancel download", !stopping, false))
            downloader_cancel(&a->job);
    } else {
        const char *title = a->playlist ? "Download playlist" : a->audio ? "Download audio" : "Download video";
        if (button(ui, DOWNLOAD, action, title, valid, true) || submit) start(a);
    }
    if (ui->menu) draw_menu(ui);
    if (ui->changed) a->result = false;
}

static void details(App *a) {
    UI *ui = &a->ui;
    int h = GetScreenHeight();
    text(bold, "Download details", 24, 21, 23, ink);
    char *log = downloader_copy_log(&a->job);
    if (button(ui, COPY, RECT(402, 14, 154, 38), a->copied > GetTime() ? "Copied" : "Copy details", log && *log,
               false)) {
        SetClipboardText(log);
        a->copied = GetTime() + 1.5;
    }
    if (button(ui, BACK, RECT(24, h - 54, 105, 38), "Back", true, false) || ui->escape) {
        a->details = false;
        focus(ui, DETAILS);
    }
    box(RECT(24, 64, 532, h - 134), WHITE, border);
    const char *s = log && *log ? log : "Download details will appear here.";
    int lines = 0;
    for (const char *p = s; *p; p++)
        if (*p == '\n' || !p[1]) lines++;
    int rows = (h - 150) / 20;
    int limit = fmaxf(0, lines - rows);
    Vector2 wheel = GetMouseWheelMoveV();
    a->wheel += 3 * wheel.y;
    a->log_scroll -= ui->move + (int)a->wheel;
    a->wheel -= (int)a->wheel;
    a->log_x = fmaxf(0, a->log_x + 40 * (repeat(KEY_RIGHT) - repeat(KEY_LEFT) - wheel.x));
    if (repeat(KEY_PAGE_UP)) a->log_scroll += rows;
    if (repeat(KEY_PAGE_DOWN)) a->log_scroll -= rows;
    if (pressed(KEY_HOME)) a->log_scroll = limit;
    if (pressed(KEY_END)) a->log_scroll = 0;
    a->log_scroll = fmaxf(0, fminf(limit, a->log_scroll));
    int skip = limit - a->log_scroll;
    while (skip-- > 0)
        s = strchr(s, '\n') + 1;
    int longest = 0;
    BeginScissorMode(34, 72, 505, h - 150);
    for (int i = 0; i < rows && *s; i++) {
        size_t n = strcspn(s, "\n");
        char line[4096];
        size_t used = n >= sizeof line ? sizeof line - 1 : n;
        memcpy(line, s, used);
        line[used] = 0;
        longest = fmaxf(longest, width(regular, line, 17));
        text(regular, line, 34 - a->log_x, 72 + i * 20, 17, ink);
        s += n;
        if (*s) s++;
    }
    EndScissorMode();
    a->log_x = fminf(a->log_x, fmaxf(0, longest - 505));
    if (longest > 505) text(regular, "Use left and right arrow keys to read long lines.", 166, h - 43, 16, muted);
    if (limit) DrawRectangle(546, 74 + (h - 178) * (limit - a->log_scroll) / limit, 4, 28, border);
    free(log);
}

static void frame(App *a) {
    UI *ui = &a->ui;
    ClearBackground(paper);
    if (a->confirm) {
        text(bold, "Cancel the download and quit?", 52, 118, 25, ink);
        text(regular, "The current download will stop.", 52, 159, 19, muted);
        if (button(ui, STAY, RECT(52, 213, 218, 40), "Keep downloading", true, true) || ui->escape) {
            a->confirm = false;
            focus(ui, NONE);
        }
        if (button(ui, QUIT, RECT(288, 213, 218, 40), "Cancel and quit", true, false)) a->quit = true;
    } else if (a->details)
        details(a);
    else
        form(a);
}

#ifndef VIDYA_TEST
int main(void) {
    SetConfigFlags(FLAG_WINDOW_HIGHDPI | FLAG_MSAA_4X_HINT);
    InitWindow(WIDTH, COMPACT, "Vidya");
#ifdef __APPLE__
    init_shortcuts();
#endif
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);
    regular = load_font("Lato-Regular.ttf");
    bold = load_font("Lato-Bold.ttf");
    App app = {0};
    init_app(&app);
    while (!app.quit) {
        finish(&app);
        begin_input(&app.ui);
        if (WindowShouldClose() || (shortcut() && (pressed(KEY_Q) || pressed(KEY_W)))) {
            if (!app.running) break;
            app.confirm = true;
            app.ui.menu = NONE;
            focus(&app.ui, STAY);
        }
        BeginDrawing();
        frame(&app);
        EndDrawing();
    }
    downloader_destroy(&app.job);
    UnloadFont(regular);
    UnloadFont(bold);
    CloseWindow();
    return 0;
}
#endif
