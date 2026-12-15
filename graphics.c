#define _CRT_SECURE_NO_WARNINGS
#include "pacman.h"
#include <stdio.h>
#include <string.h>


void draw_menu(void) {
    int titleFontSize = (screenHeight < 600) ? 40 : 60;
    int itemFontSize = (screenHeight < 600) ? 20 : 30;
    int spacing = (screenHeight < 600) ? 35 : 50;
    int statsFontSize = (screenHeight < 600) ? 18 : 25;

    DrawText("PACMAN 256", screenWidth / 2 - MeasureText("PACMAN 256", titleFontSize) / 2,
        50, titleFontSize, YELLOW);
    DrawText("ESCAPE THE GLITCH!", screenWidth / 2 - MeasureText("ESCAPE THE GLITCH!", itemFontSize) / 2,
        110, itemFontSize, RED);

    int stats_y = 160;
    DrawRectangle(screenWidth / 2 - 250, stats_y - 10, 500, 100, Fade(BLACK, 0.7f));
    DrawRectangleLines(screenWidth / 2 - 250, stats_y - 10, 500, 100, YELLOW);

    DrawText("=== STATISTICS ===", screenWidth / 2 - MeasureText("=== STATISTICS ===", statsFontSize) / 2,
        stats_y, statsFontSize, ORANGE);
    DrawText(TextFormat("HIGH SCORE: %d", stats.high_score),
        screenWidth / 2 - 150, stats_y + 35, statsFontSize, GOLD);
    DrawText(TextFormat("LAST SCORE: %d", stats.last_score),
        screenWidth / 2 - 150, stats_y + 65, statsFontSize, WHITE);

    int start_y = screenHeight / 2 - 80;

    const char* menu_items[] = { "START GAME", "EASY MODE (NO GHOSTS)", "BOT MODE", "SPEED: NORMAL", "EXIT", "INFO" };
    for (int i = 0; i < MENU_ITEMS_COUNT; i++) {
        Color color = (i == menu_selection) ? YELLOW : GRAY;
        const char* display_text = menu_items[i];

        if (i == 3) {
            const char* speed_text = "";
            switch (game_speed) {
            case SPEED_NORMAL: speed_text = "NORMAL"; break;
            case SPEED_FAST: speed_text = "FAST"; break;
            case SPEED_EXTREME: speed_text = "EXTREME"; break;
            }
            char buffer[50];
            sprintf(buffer, "SPEED: %s", speed_text);
            display_text = buffer;
        }

        DrawText(display_text, screenWidth / 2 - MeasureText(display_text, itemFontSize) / 2,
            start_y + i * spacing, itemFontSize, color);
    }
}

static Texture2D dot_texture = { 0 };
static int dot_texture_radius = 0;

static void ensure_dot_texture(int radius) {
    if (dot_texture.id != 0 && dot_texture_radius == radius) return;
    if (dot_texture.id != 0) UnloadTexture(dot_texture);

    const int scale = 4;   
    int size = 2 * radius * scale;
    Color clear_yellow = { YELLOW.r, YELLOW.g, YELLOW.b, 0 };
    Image img = GenImageColor(size, size, clear_yellow);
    ImageDrawCircle(&img, size / 2, size / 2, radius * scale, YELLOW);
    dot_texture = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(dot_texture, TEXTURE_FILTER_BILINEAR);
    dot_texture_radius = radius;
}

void draw_game(Camera2D camera) {
    camera.target = (Vector2){ pacman.x * cellSize, pacman.y * cellSize };
    BeginMode2D(camera);
 
    int visible_half = screenHeight / (2 * cellSize) + 2;
    int render_start_y = pacman.y - 15;
    int render_end_y = pacman.y + 25;
    if (render_start_y < pacman.y - visible_half) render_start_y = pacman.y - visible_half;
    if (render_end_y > pacman.y + visible_half) render_end_y = pacman.y + visible_half;

    for (int y = render_start_y; y <= render_end_y; y++) {
        for (int x = 0; x < MAZE_WIDTH; x++) {
            TileType tile = get_tile_at(x, y);
            Vector2 pos = { x * cellSize, y * cellSize };

            if (tile == TILE_WALL) {
                DrawRectangle(pos.x, pos.y, cellSize - 1, cellSize - 1, DARKBLUE);
            }
            else if (tile == TILE_DEATH_ZONE) {
                static int pulse = 0;
                pulse++;
                Color deathColor = (pulse / 3) % 2 == 0 ? RED : (Color) { 255, 50, 50, 255 };
                DrawRectangle(pos.x, pos.y, cellSize - 1, cellSize - 1, deathColor);
                DrawRectangleLines(pos.x, pos.y, cellSize - 1, cellSize - 1, ORANGE);
            }
        }
    }

    int dot_radius = cellSize / 5;
    ensure_dot_texture(dot_radius);
    Rectangle dot_src = { 0, 0, (float)dot_texture.width, (float)dot_texture.height };
    for (int y = render_start_y; y <= render_end_y; y++) {
        for (int x = 0; x < MAZE_WIDTH; x++) {
            if (get_tile_at(x, y) == TILE_DOT) {
                Rectangle dot_dst = { (float)(x * cellSize + cellSize / 2 - dot_radius),
                                      (float)(y * cellSize + cellSize / 2 - dot_radius),
                                      (float)(2 * dot_radius), (float)(2 * dot_radius) };
                DrawTexturePro(dot_texture, dot_src, dot_dst, (Vector2) { 0, 0 }, 0.0f, WHITE);
            }
        }
    }

    for (int i = 0; i < MAX_BONUSES; i++) {
        if (bonuses[i].active && bonuses[i].y >= render_start_y && bonuses[i].y <= render_end_y) {
            Vector2 pos = { bonuses[i].x * cellSize, bonuses[i].y * cellSize };
            DrawCircle(pos.x + cellSize / 2, pos.y + cellSize / 2, cellSize / 3, GOLD);
            DrawText(TextFormat("%d", bonuses[i].value),
                pos.x + cellSize / 4, pos.y + cellSize / 4, cellSize / 3, BLACK);
        }
    }

    if (game_state != GAME_EASY_MODE) {
        for (int i = 0; i < MAX_GHOSTS; i++) {
            if (!ghosts[i].active) continue;
            if (ghosts[i].y < render_start_y || ghosts[i].y > render_end_y) continue;
            Vector2 pos = { ghosts[i].x * cellSize, ghosts[i].y * cellSize };
            Color ghostColor = (i == 0) ? RED : (i == 1) ? PINK : (i == 2) ? SKYBLUE :
                (i == 3) ? ORANGE : (i == 4) ? VIOLET : (i == 5) ? GREEN :
                (i == 6) ? BROWN : DARKPURPLE;

            DrawCircle(pos.x + cellSize / 2, pos.y + cellSize / 2, cellSize / 2 - 2, ghostColor);

            int eyeSize = cellSize / 7;
            int eyeOffset = cellSize / 4;
            int pupilSize = eyeSize / 2;

            DrawCircle(pos.x + cellSize / 2 - eyeOffset, pos.y + cellSize / 2 - eyeOffset, eyeSize, WHITE);
            DrawCircle(pos.x + cellSize / 2 + eyeOffset, pos.y + cellSize / 2 - eyeOffset, eyeSize, WHITE);
            DrawCircle(pos.x + cellSize / 2 - eyeOffset, pos.y + cellSize / 2 - eyeOffset, pupilSize, BLACK);
            DrawCircle(pos.x + cellSize / 2 + eyeOffset, pos.y + cellSize / 2 - eyeOffset, pupilSize, BLACK);
        }
    }

    if (!is_death_zone(pacman.x, pacman.y)) {
        Vector2 pacPos = { pacman.x * cellSize, pacman.y * cellSize };
        float angle = 0;
        switch (pacman.dir) {
        case DIR_RIGHT: angle = 0; break;
        case DIR_LEFT:  angle = 180; break;
        case DIR_UP:    angle = 270; break;
        case DIR_DOWN:  angle = 90; break;
        default: break;
        }

        static int mouth_frame = 0;
        mouth_frame++;
        float mouth_angle = (mouth_frame / 8) % 2 == 0 ? 30 : 50;

        DrawCircle(pacPos.x + cellSize / 2, pacPos.y + cellSize / 2, cellSize / 2 - 2, YELLOW);
        DrawCircleSector((Vector2) { pacPos.x + cellSize / 2, pacPos.y + cellSize / 2 },
            cellSize / 2 - 2, mouth_angle + angle, 360 - mouth_angle + angle, 0, YELLOW);
    }

    EndMode2D();

    int uiFontSize = (screenHeight < 600) ? 20 : 30;
    int smallFontSize = (screenHeight < 600) ? 15 : 20;

    DrawRectangle(0, 0, screenWidth, 55, Fade(BLACK, 0.85f));

    DrawText(TextFormat("SCORE: %d", score), 10, 10, uiFontSize, YELLOW);
    DrawText("PACMAN 256", screenWidth / 2 - 100, 10, uiFontSize, RED);

    if (game_state == GAME_BOT_MODE) {
        DrawText("BOT MODE ACTIVE", screenWidth / 2 - 80, 35, smallFontSize, GREEN);
    }
    if (game_state == GAME_EASY_MODE) {
        DrawText("EASY MODE (NO GHOSTS)", screenWidth / 2 - 100, 35, smallFontSize, LIME);
    }

    const char* speed_text = "";
    switch (game_speed) {
    case SPEED_NORMAL: speed_text = "NORMAL"; break;
    case SPEED_FAST: speed_text = "FAST"; break;
    case SPEED_EXTREME: speed_text = "EXTREME"; break;
    }
    DrawText(TextFormat("SPEED: %s", speed_text), screenWidth - 180, 10, smallFontSize, GRAY);
    DrawText("TAB - Menu", screenWidth - 180, 55, smallFontSize, GRAY);

    int distance_to_death = death_zone_top - pacman.y;
    if (distance_to_death < 10 && distance_to_death > 0) {
        int warningFontSize = (screenHeight < 600) ? 15 : 25;
        DrawText(TextFormat("!!! DEATH ZONE %d !!!", distance_to_death),
            screenWidth / 2 - 150, screenHeight - 50, warningFontSize, RED);
    }

    DrawText(TextFormat("LEVEL: %d", current_level), screenWidth / 2 - 50, 35, smallFontSize, WHITE);
    DrawText(TextFormat("HIGH SCORE: %d", stats.high_score), 10, 40, smallFontSize, GOLD);
}

void draw_game_over(void) {
    int titleFontSize = (screenHeight < 600) ? 40 : 60;
    int bigFontSize = (screenHeight < 600) ? 25 : 35;
    int smallFontSize = (screenHeight < 600) ? 15 : 20;

    DrawText("GAME OVER", screenWidth / 2 - MeasureText("GAME OVER", titleFontSize) / 2,
        screenHeight / 2 - 150, titleFontSize, RED);

    char scoreText[50];
    sprintf(scoreText, "YOUR SCORE: %d", score);
    DrawText(scoreText, screenWidth / 2 - MeasureText(scoreText, bigFontSize) / 2,
        screenHeight / 2 - 50, bigFontSize, YELLOW);

    if (score == stats.high_score && score > 0) {
        DrawText("NEW HIGH SCORE!", screenWidth / 2 - MeasureText("NEW HIGH SCORE!", bigFontSize) / 2,
            screenHeight / 2 - 10, bigFontSize, GOLD);
    }

    DrawText("Press ENTER to return to menu",
        screenWidth / 2 - MeasureText("Press ENTER to return to menu", smallFontSize) / 2,
        screenHeight / 2 + 100, smallFontSize, GRAY);
}

void draw_info(void) {
    int titleFontSize = (screenHeight < 600) ? 15 : 20;
    int itemFontSize = (screenHeight < 600) ? 20 : 30;
    int spacing = (screenHeight < 600) ? 35 : 50;
    int statsFontSize = (screenHeight < 600) ? 18 : 25;
    int start_y = screenHeight / 2;

    double starttime = GetTime();
    double duration = 10.0;
    while (!WindowShouldClose() && (GetTime() - starttime < duration)) {
        DrawText("Baharev K.A., Golubeva A.A.", screenWidth / 2 - MeasureText("Baharev K.A., Golubeva A.A.", titleFontSize) / 2,
            50, titleFontSize, GRAY);
    }
}