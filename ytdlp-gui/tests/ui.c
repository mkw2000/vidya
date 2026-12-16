#define VIDYA_TEST
#include "../src/main.c"
#include <assert.h>

static App app;

static void render(void) {
    BeginDrawing();
    frame(&app);
    EndDrawing();
}

static void click(int x, int y) {
    for (int i = 0; i <= 1; i++) {
        begin_input(&app.ui);
        app.ui.mouse = (Vector2){x, y};
        app.ui.down = !i;
        app.ui.up = i;
        app.ui.held = !i;
        render();
    }
}

int main(void) {
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIGHDPI | FLAG_MSAA_4X_HINT);
    InitWindow(WIDTH, COMPACT, "Vidya UI test");
    regular = load_font("Lato-Regular.ttf");
    bold = load_font("Lato-Bold.ttf");
    assert(regular.texture.id != GetFontDefault().texture.id);
    init_app(&app);
    begin_input(&app.ui);
    render();
    assert(!app.ui.enabled[DOWNLOAD]);
    assert(!valid_link("https:///bad") && !valid_link("https://two links"));
    assert(app.video_format == 1 && app.metadata && !app.advanced);
    strcpy(app.url, "https://example.com/watch?v=abc&list=keep&signature=xyz");
    click(195, 138);
    assert(app.audio && app.audio_format == 6);
    click(360, 136);
    assert(app.ui.menu == FORMAT);
    click(355, app.ui.popup.y + 84);
    assert(!app.ui.menu && app.audio_format == 2);
    click(70, 258);
    assert(app.advanced);
    click(72, 330);
    assert(app.ui.menu == QUALITY);
    click(70, app.ui.popup.y + 50);
    assert(app.bitrate == 1 && app.metadata);
    click(329, 330);
    click(333, app.ui.popup.y + 50);
    assert(app.browser == 1);
    app.subtitles = true;
    strcpy(app.folder, "/tmp");
    click(420, 608);
    assert(app.running && app.job.audio_only && app.job.convert_output);
    assert(!app.job.download_subs && app.job.audio_quality_index == 1 && app.job.cookie_browser_index == 1);
    downloader_join(&app.job);
    finish(&app);
    assert(app.result && atomic_load(&app.job.succeeded));
    click(60, 608);
    assert(app.details);
    click(70, 610);
    assert(!app.details);
    click(360, 136);
    click(355, app.ui.popup.y + 16);
    assert(app.audio_format == 0);
    click(420, 608);
    assert(app.running && !app.job.convert_output);
    click(60, 138);
    assert(app.audio);
    click(420, 608);
    assert(atomic_load(&app.job.cancelled));
    downloader_join(&app.job);
    finish(&app);
    char sample[12] = "café";
    app.ui.cursor = strlen(sample);
    app.ui.anchor = previous(sample, app.ui.cursor);
    replace(&app.ui, sample, sizeof sample, "e");
    assert(!strcmp(sample, "cafe"));
    replace(&app.ui, sample, sizeof sample, "overlong entry");
    assert(!strcmp(sample, "cafe") && app.ui.error);
    downloader_destroy(&app.job);
    UnloadFont(regular);
    UnloadFont(bold);
    CloseWindow();
    puts("Raylib UI tests passed.");
}
