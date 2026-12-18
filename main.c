#define _CRT_SECURE_NO_WARNINGS

#ifdef _WIN32
#pragma comment(linker, "/SUBSYSTEM:windows /ENTRY:mainCRTStartup")
#endif

#include "pacman.h"
#include <stdio.h>
#include <stdlib.h>

#ifdef _WIN32
__declspec(dllimport) unsigned int __stdcall timeBeginPeriod(unsigned int uPeriod);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
#pragma comment(lib, "winmm.lib")
#endif

// External function declarations from graphics.c
void draw_menu(void);
void draw_game(Camera2D camera);
void draw_game_over(void);

int main(void) {
    int monitor = GetCurrentMonitor();
    screenWidth = GetMonitorWidth(monitor);
    screenHeight = GetMonitorHeight(monitor);

    InitWindow(screenWidth, screenHeight, "PACMAN 256 - ESCAPE THE GLITCH!");
    SetWindowState(FLAG_FULLSCREEN_MODE | FLAG_WINDOW_RESIZABLE);
    SetTargetFPS(0);  
#ifdef _WIN32
    timeBeginPeriod(1);   
#endif
    const double frame_time = 1.0 / 30.0;
    HideCursor();

    load_statistics();
    init_game();
    calculate_cell_size();

    Camera2D camera = { 0 };
    camera.zoom = 1.0f;
    camera.offset = (Vector2){ screenWidth / 2, screenHeight / 2 };

    while (!WindowShouldClose()) {
        const double frame_start = GetTime();
        // Сворачивание окна по клавише Home
        if (IsKeyPressed(KEY_HOME)) {
            MinimizeWindow();
        }

        // Также можно сворачивать по Alt+Tab (это работает автоматически в Windows)
        if (game_state == GAME_MENU) {
            if (IsKeyPressed(KEY_UP)) {
                menu_selection = (menu_selection - 1 + MENU_ITEMS_COUNT) % MENU_ITEMS_COUNT;
            }
            if (IsKeyPressed(KEY_DOWN)) {
                menu_selection = (menu_selection + 1) % MENU_ITEMS_COUNT;
            }
            if (IsKeyPressed(KEY_ENTER)) {
                switch (menu_selection) {
                case 0:
                    game_state = GAME_PLAYING;
                    init_game();
                    break;
                case 1:
                    game_state = GAME_EASY_MODE;
                    init_game();
                    break;
                case 2:
                    game_state = GAME_BOT_MODE;
                    init_game();
                    break;
                case 3:
                    game_speed = (game_speed + 1) % 3;
                    break;
                case 4:
                    cleanup();
                    CloseWindow();
                    return 0;
                case 5:
                    draw_info();
                    break;
                }
            }
        }

        if (game_state == GAME_PLAYING || game_state == GAME_BOT_MODE || game_state == GAME_EASY_MODE) {
            if (game_state == GAME_PLAYING || game_state == GAME_EASY_MODE) {
                if (IsKeyPressed(KEY_W) || IsKeyPressed(KEY_UP)) {
                    set_pacman_direction(DIR_UP);
                }
                if (IsKeyPressed(KEY_S) || IsKeyPressed(KEY_DOWN)) {
                    set_pacman_direction(DIR_DOWN);
                }
                if (IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT)) {
                    set_pacman_direction(DIR_LEFT);
                }
                if (IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT)) {
                    set_pacman_direction(DIR_RIGHT);
                }
            }

            if (IsKeyPressed(KEY_TAB)) {
                return_to_menu();
            }

            game_update();
        }

        if (game_state == GAME_OVER) {
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_ESCAPE)) {
                return_to_menu();
            }
        }

        BeginDrawing();
        ClearBackground(BLACK);

        if (game_state == GAME_MENU) {
            draw_menu();
        }
        else if (game_state == GAME_PLAYING || game_state == GAME_BOT_MODE || game_state == GAME_EASY_MODE) {
            draw_game(camera);
        }
        else if (game_state == GAME_OVER) {
            draw_game_over();
        }

        DrawText("HOME - Minimize window", 10, GetScreenHeight() - 25, 15, GRAY);

        EndDrawing();
        double remaining = frame_time - (GetTime() - frame_start);
#ifdef _WIN32
        if (remaining > 0.002) {
            Sleep((unsigned long)((remaining - 0.001) * 1000.0));
        }
#endif
        while (GetTime() - frame_start < frame_time) {}
    }

    cleanup();
    CloseWindow();
    return 0;
}
