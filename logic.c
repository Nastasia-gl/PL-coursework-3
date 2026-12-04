#define _CRT_SECURE_NO_WARNINGS
#include "pacman.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>
#include <string.h>
#include <stdarg.h>

#define MAX_QUEUE_SIZE 500
#define LOOKAHEAD_GOAL 15










TileType** world = NULL;
int world_top = 0;
int world_bottom = 0;
int death_zone_top = 25;

Pacman pacman;
Ghost ghosts[MAX_GHOSTS];
Bonus bonuses[MAX_BONUSES];
int active_ghosts = 0;
int score = 0;
int current_level = 1;
int dots_remaining = 0;
int frame_counter = 0;
int bot_timer = 0;
int ghost_spawn_timer = 0;

GameState game_state = GAME_MENU;
GameSpeed game_speed = SPEED_NORMAL;
Statistics stats = { 0, 0 };
int menu_selection = 0;

int screenWidth = 0;
int screenHeight = 0;
int cellSize = 28;


int ghost_respawn_cooldown[MAX_GHOSTS];


void calculate_cell_size(void) {
    screenWidth = GetScreenWidth();
    screenHeight = GetScreenHeight();

    int availableWidth = screenWidth - 100;
    int availableHeight = screenHeight - 150;

    int cellSizeByWidth = availableWidth / MAZE_WIDTH;
    int cellSizeByHeight = availableHeight / 25;

    cellSize = (cellSizeByWidth < cellSizeByHeight) ? cellSizeByWidth : cellSizeByHeight;

    if (cellSize < 20) cellSize = 20;
    if (cellSize > 45) cellSize = 45;
}

// Функция для записи в файл лога
void log_message(const char* format, ...) {
    static FILE* log_file = NULL;
    if (log_file == NULL) {
        log_file = fopen("pacman_debug.log", "w");
    }
    if (log_file != NULL) {
        va_list args;
        va_start(args, format);
        vfprintf(log_file, format, args);
        va_end(args);
        fflush(log_file);
    }
}
void save_statistics(void) {
    FILE* file = fopen("pacman_stats.dat", "wb");
    if (file != NULL) {
        fwrite(&stats, sizeof(Statistics), 1, file);
        fclose(file);
    }
}

void load_statistics(void) {
    FILE* file = fopen("pacman_stats.dat", "rb");
    if (file != NULL) {
        fread(&stats, sizeof(Statistics), 1, file);
        fclose(file);
    }
    else {
        stats.high_score = 0;
        stats.last_score = 0;
    }
}

int has_path_to_previous(int y, TileType* current_row) {
    if (y <= world_top) return 1;

    int prev_idx = ((y - 1) % MAX_ROWS + MAX_ROWS) % MAX_ROWS;
    if (prev_idx < 0 || prev_idx >= MAX_ROWS || world[prev_idx] == NULL) return 1;

    TileType* prev_row = world[prev_idx];

    for (int x = 1; x < MAZE_WIDTH - 1; x++) {
        if (current_row[x] != TILE_WALL && prev_row[x] != TILE_WALL) {
            return 1;
        }
    }

    for (int x = 1; x < MAZE_WIDTH - 2; x++) {
        if (current_row[x] != TILE_WALL && prev_row[x + 1] != TILE_WALL) {
            return 1;
        }
        if (current_row[x + 1] != TILE_WALL && prev_row[x] != TILE_WALL) {
            return 1;
        }
    }

    return 0;
}

void generate_maze_row(int y, TileType* row) {
    for (int x = 0; x < MAZE_WIDTH; x++) {
        if (x == 0 || x == MAZE_WIDTH - 1) {
            row[x] = TILE_WALL;
        }
        else {
            if (rand() % 100 < 60) {
                row[x] = TILE_DOT;
            }
            else {
                row[x] = TILE_EMPTY;
            }
        }
    }

    int wall_count = 2 + (abs(y) % 5);

    int available_positions[MAZE_WIDTH - 2];
    int available_count = 0;
    for (int i = 1; i < MAZE_WIDTH - 1; i++) {
        available_positions[available_count++] = i;
    }

    for (int i = 0; i < available_count; i++) {
        int j = rand() % available_count;
        int temp = available_positions[i];
        available_positions[i] = available_positions[j];
        available_positions[j] = temp;
    }

    for (int i = 0; i < wall_count && i < available_count; i++) {
        int wall_x = available_positions[i];
        row[wall_x] = TILE_WALL;
    }

    int max_attempts = 10;
    int attempts = 0;

    while (!has_path_to_previous(y, row) && attempts < max_attempts) {
        int prev_idx = ((y - 1) % MAX_ROWS + MAX_ROWS) % MAX_ROWS;
        if (prev_idx >= 0 && prev_idx < MAX_ROWS && world[prev_idx] != NULL) {
            TileType* prev_row = world[prev_idx];

            int open_positions[MAZE_WIDTH];
            int open_count = 0;
            for (int x = 1; x < MAZE_WIDTH - 1; x++) {
                if (prev_row[x] != TILE_WALL) {
                    open_positions[open_count++] = x;
                }
            }

            if (open_count > 0) {
                int connect_x = open_positions[rand() % open_count];
                row[connect_x] = TILE_DOT;

                if (connect_x > 1) row[connect_x - 1] = TILE_DOT;
                if (connect_x < MAZE_WIDTH - 2) row[connect_x + 1] = TILE_DOT;
            }
        }
        attempts++;
    }

    int open_count = 0;
    for (int x = 1; x < MAZE_WIDTH - 1; x++) {
        if (row[x] != TILE_WALL) open_count++;
    }

    if (open_count < 3) {
        for (int x = 1; x < MAZE_WIDTH - 1; x++) {
            if (row[x] == TILE_WALL && rand() % 100 < 50) {
                row[x] = TILE_DOT;
                open_count++;
                if (open_count >= 5) break;
            }
        }
    }

    if (y >= 3 && y <= 10) {
        for (int x = MAZE_WIDTH / 2 - 4; x <= MAZE_WIDTH / 2 + 4; x++) {
            if (x > 0 && x < MAZE_WIDTH - 1) {
                row[x] = TILE_DOT;
            }
        }
    }
}

void ensure_walkability(void) {
    for (int y = world_top; y <= world_bottom; y++) {
        int any_open = 0;

        for (int x = 1; x < MAZE_WIDTH - 1; x++) {
            if (get_tile_at(x, y) != TILE_WALL) {
                any_open = 1;
                break;
            }
        }

        if (!any_open) {
            int center_x = MAZE_WIDTH / 2;
            set_tile_at(center_x, y, TILE_DOT);
            if (center_x > 1) set_tile_at(center_x - 1, y, TILE_DOT);
            if (center_x < MAZE_WIDTH - 2) set_tile_at(center_x + 1, y, TILE_DOT);
        }
    }

    for (int y = world_top + 1; y <= world_bottom; y++) {
        int has_connection = 0;

        for (int x = 1; x < MAZE_WIDTH - 1; x++) {
            if (get_tile_at(x, y) != TILE_WALL && get_tile_at(x, y - 1) != TILE_WALL) {
                has_connection = 1;
                break;
            }
        }

        if (!has_connection) {
            for (int x = 1; x < MAZE_WIDTH - 1; x++) {
                if (get_tile_at(x, y - 1) != TILE_WALL) {
                    set_tile_at(x, y, TILE_DOT);
                    break;
                }
            }
        }
    }
}

void generate_rows_above(int up_to_y) {
    while (world_top > up_to_y) {
        world_top--;
        int array_idx = (world_top % MAX_ROWS + MAX_ROWS) % MAX_ROWS;
        if (world[array_idx] == NULL) {
            world[array_idx] = (TileType*)malloc(sizeof(TileType) * MAZE_WIDTH);
            generate_maze_row(world_top, world[array_idx]);
        }
    }
}

void generate_rows_below(int down_to_y) {
    while (world_bottom < down_to_y) {
        world_bottom++;
        int array_idx = (world_bottom % MAX_ROWS + MAX_ROWS) % MAX_ROWS;
        if (world[array_idx] == NULL) {
            world[array_idx] = (TileType*)malloc(sizeof(TileType) * MAZE_WIDTH);
            generate_maze_row(world_bottom, world[array_idx]);
        }
    }
}

void init_death_zone(void) {
    for (int y = death_zone_top; y <= death_zone_top + 25; y++) {
        for (int x = 1; x < MAZE_WIDTH - 1; x++) {
            if (get_tile_at(x, y) != TILE_WALL) {
                set_tile_at(x, y, TILE_DEATH_ZONE);
            }
        }
    }
}

void init_world(void) {
    world = (TileType**)calloc(MAX_ROWS, sizeof(TileType*));

    world_top = -20;
    world_bottom = 40;

    for (int y = world_top; y <= world_bottom; y++) {
        int array_idx = (y % MAX_ROWS + MAX_ROWS) % MAX_ROWS;
        if (world[array_idx] == NULL) {
            world[array_idx] = (TileType*)malloc(sizeof(TileType) * MAZE_WIDTH);
        }
        generate_maze_row(y, world[array_idx]);
    }

    int start_y = 5;
    int center_x = MAZE_WIDTH / 2;
    for (int dy = -3; dy <= 3; dy++) {
        for (int dx = -4; dx <= 4; dx++) {
            int ny = start_y + dy;
            int nx = center_x + dx;
            if (nx >= 1 && nx < MAZE_WIDTH - 1) {
                int array_idx = (ny % MAX_ROWS + MAX_ROWS) % MAX_ROWS;
                if (array_idx >= 0 && array_idx < MAX_ROWS && world[array_idx] != NULL) {
                    world[array_idx][nx] = TILE_EMPTY;
                }
            }
        }
    }

    init_death_zone();
}

TileType get_tile_at(int x, int y) {
    if (x < 0 || x >= MAZE_WIDTH) return TILE_WALL;

    int array_idx = (y % MAX_ROWS + MAX_ROWS) % MAX_ROWS;
    if (array_idx >= 0 && array_idx < MAX_ROWS && world[array_idx] != NULL) {
        return world[array_idx][x];
    }

    if (y < world_top) {
        generate_rows_above(y);
    }
    else if (y > world_bottom) {
        generate_rows_below(y);
    }

    array_idx = (y % MAX_ROWS + MAX_ROWS) % MAX_ROWS;
    if (array_idx >= 0 && array_idx < MAX_ROWS && world[array_idx] != NULL) {
        return world[array_idx][x];
    }

    return TILE_EMPTY;
}

void set_tile_at(int x, int y, TileType type) {
    if (x < 0 || x >= MAZE_WIDTH) return;

    int array_idx = (y % MAX_ROWS + MAX_ROWS) % MAX_ROWS;
    if (array_idx >= 0 && array_idx < MAX_ROWS && world[array_idx] != NULL) {
        world[array_idx][x] = type;
    }
}

int is_walkable(int x, int y) {
    TileType tile = get_tile_at(x, y);
    return tile != TILE_WALL && tile != TILE_DEATH_ZONE;
}

int is_walkable_for_ghost(int x, int y) {
    TileType tile = get_tile_at(x, y);
    return tile != TILE_WALL;
}

int is_death_zone(int x, int y) {
    return get_tile_at(x, y) == TILE_DEATH_ZONE;
}

void try_move(int* x, int* y, Direction dir) {
    int nx = *x, ny = *y;
    switch (dir) {
    case DIR_UP:    ny--; break;
    case DIR_DOWN:  ny++; break;
    case DIR_LEFT:  nx--; break;
    case DIR_RIGHT: nx++; break;
    default: return;
    }

    if (is_walkable(nx, ny)) {
        *x = nx;
        *y = ny;
    }
}

void try_move_ghost(int* x, int* y, Direction dir) {
    int nx = *x, ny = *y;
    switch (dir) {
    case DIR_UP:    ny--; break;
    case DIR_DOWN:  ny++; break;
    case DIR_LEFT:  nx--; break;
    case DIR_RIGHT: nx++; break;
    default: return;
    }

    if (is_walkable_for_ghost(nx, ny)) {
        *x = nx;
        *y = ny;
    }
}

void spawn_ghost_at_start_position(int index) {
    for (int i = 0; i < MAX_GHOSTS; i++) {
        if (!ghosts[i].active && ghosts[i].respawn_timer <= 0) {
            int offsets[4][2] = {
                {-5, -5},
                {5, -5},
                {-5, 5},
                {5, 5}
            };

            ghosts[i].x = pacman.x + offsets[index][0];
            ghosts[i].y = pacman.y + offsets[index][1];

            if (ghosts[i].x < 1) ghosts[i].x = 1;
            if (ghosts[i].x >= MAZE_WIDTH - 1) ghosts[i].x = MAZE_WIDTH - 2;
            if (ghosts[i].y < death_zone_top + 1) ghosts[i].y = death_zone_top + 1;
            if (ghosts[i].y > death_zone_top + 14) ghosts[i].y = death_zone_top + 14;

            if (!is_walkable_for_ghost(ghosts[i].x, ghosts[i].y)) {
                for (int dx = -2; dx <= 2; dx++) {
                    for (int dy = -2; dy <= 2; dy++) {
                        int nx = ghosts[i].x + dx;
                        int ny = ghosts[i].y + dy;
                        if (nx >= 1 && nx < MAZE_WIDTH - 1 &&
                            ny >= death_zone_top && ny <= death_zone_top + 15 &&
                            is_walkable_for_ghost(nx, ny)) {
                            ghosts[i].x = nx;
                            ghosts[i].y = ny;
                            break;
                        }
                    }
                }
            }

            ghosts[i].dir = (Direction)(rand() % 4 + 1);
            ghosts[i].mode = GHOST_CHASE;
            ghosts[i].active = true;
            ghosts[i].respawn_timer = 0;
            active_ghosts++;
            break;
        }
    }
}

void spawn_two_ghosts_diagonally_up(void) {
    for (int spawned = 0, i = 0; spawned < 2; spawned++) {
        if (!ghosts[i].active && ghosts[i].respawn_timer <= 0) {
            if (spawned == 0) {
                ghosts[i].x = pacman.x - 5;
                ghosts[i].y = pacman.y - 8;
            }
            else {
                ghosts[i].x = pacman.x + 5;
                ghosts[i].y = pacman.y - 8;
            }
            if (ghosts[i].x < 1) ghosts[i].x = 1;
            if (ghosts[i].x >= MAZE_WIDTH - 1) ghosts[i].x = MAZE_WIDTH - 2;
            if (ghosts[i].y < death_zone_top + 1) ghosts[i].y = death_zone_top + 1;
            if (ghosts[i].y > death_zone_top + 14) ghosts[i].y = death_zone_top + 14;

            if (!is_walkable_for_ghost(ghosts[i].x, ghosts[i].y)) {
                for (int dx = -3; dx <= 3; dx++) {
                    for (int dy = -3; dy <= 3; dy++) {
                        int nx = ghosts[i].x + dx;
                        int ny = ghosts[i].y + dy;
                        if (nx >= 1 && nx < MAZE_WIDTH - 1 &&
                            ny >= death_zone_top && ny <= death_zone_top + 15 &&
                            is_walkable_for_ghost(nx, ny)) {
                            ghosts[i].x = nx;
                            ghosts[i].y = ny;
                            break;
                        }
                    }
                }
            }

            ghosts[i].dir = (Direction)(rand() % 4 + 1);
            ghosts[i].mode = GHOST_CHASE;
            ghosts[i].active = true;
            ghosts[i].respawn_timer = 0;
            active_ghosts++;
            i++;
        }
    }
}

void spawn_bonus(void) {
    for (int i = 0; i < MAX_BONUSES; i++) {
        if (!bonuses[i].active) {
            int attempts = 0;
            do {
                bonuses[i].x = 1 + rand() % (MAZE_WIDTH - 2);
                bonuses[i].y = pacman.y + (rand() % 20 - 10);
                attempts++;
                if (attempts > 50) break;
            } while (!is_walkable(bonuses[i].x, bonuses[i].y));

            bonuses[i].value = 100 + rand() % 400;
            bonuses[i].active = true;
            bonuses[i].spawn_timer = 0;
            bonuses[i].lifetime = 300;
            break;
        }
    }
}

void update_bonuses(void) {
    for (int i = 0; i < MAX_BONUSES; i++) {
        if (bonuses[i].active) {
            bonuses[i].lifetime--;
            if (bonuses[i].lifetime <= 0) {
                bonuses[i].active = false;
            }
            else {
                if (pacman.x == bonuses[i].x && pacman.y == bonuses[i].y) {
                    score += bonuses[i].value;
                    bonuses[i].active = false;
                }
            }
        }
    }

    static int bonus_spawn_timer = 0;
    bonus_spawn_timer++;
    if (bonus_spawn_timer >= 200) {
        bonus_spawn_timer = 0;
        spawn_bonus();
    }
}

void count_dots(void) {
    dots_remaining = 0;
    for (int y = pacman.y - 10; y <= pacman.y + 30; y++) {
        for (int x = 1; x < MAZE_WIDTH - 1; x++) {
            if (get_tile_at(x, y) == TILE_DOT) {
                dots_remaining++;
            }
        }
    }
}

void update_death_zone(void) {
    static int death_frame = 0;
    death_frame++;

    // Определяем скорость смерти в зависимости от режима
    int death_speed_frames;
    switch (game_speed) {
    case SPEED_EXTREME:
        death_speed_frames = 4;
        break;
    case SPEED_FAST:
        death_speed_frames = 6;
        break;
    default:  // SPEED_NORMAL
        death_speed_frames = 8;
        break;
    }

    if (death_frame >= death_speed_frames) {
        death_frame = 0;

        int bottom_y = death_zone_top + 25;
        for (int x = 1; x < MAZE_WIDTH - 1; x++) {
            if (get_tile_at(x, bottom_y) != TILE_WALL) {
                set_tile_at(x, bottom_y, TILE_EMPTY);
            }
        }

        death_zone_top--;

        for (int x = 1; x < MAZE_WIDTH - 1; x++) {
            if (get_tile_at(x, death_zone_top) != TILE_WALL) {
                set_tile_at(x, death_zone_top, TILE_DEATH_ZONE);
            }
        }
    }
}

void update_pacman(void) {
    int tx = pacman.x, ty = pacman.y;
    switch (pacman.next_dir) {
    case DIR_UP:    ty--; break;
    case DIR_DOWN:  ty++; break;
    case DIR_LEFT:  tx--; break;
    case DIR_RIGHT: tx++; break;
    default: break;
    }

    if (is_walkable(tx, ty)) {
        pacman.dir = pacman.next_dir;
    }

    try_move(&pacman.x, &pacman.y, pacman.dir);

    if (pacman.y < world_top + CHUNK_GEN_DISTANCE) {
        generate_rows_above(pacman.y - CHUNK_GEN_DISTANCE);
    }
    if (pacman.y > world_bottom - CHUNK_GEN_DISTANCE) {
        generate_rows_below(pacman.y + CHUNK_GEN_DISTANCE);
    }

    if (is_death_zone(pacman.x, pacman.y)) {
        game_state = GAME_OVER;
        update_statistics(score);
        save_statistics();
        return;
    }

    if (get_tile_at(pacman.x, pacman.y) == TILE_DOT) {
        score += 10;
        set_tile_at(pacman.x, pacman.y, TILE_EMPTY);
        dots_remaining--;

        if (dots_remaining <= 0) {
            current_level++;
            score += 500;
            count_dots();
        }
    }
}

void update_ghosts(void) {
    if (game_state == GAME_EASY_MODE) {
        return;
    }

    static int frame = 0;
    frame++;

    if (frame % 60 == 0) {
        log_message("Frame %d: active_ghosts=%d, pacman.y=%d\n", frame, active_ghosts, pacman.y);
    }

    // Обновляем таймеры респавна
    for (int i = 0; i < MAX_GHOSTS; i++) {
        if (!ghosts[i].active && ghosts[i].respawn_timer > 0) {
            ghosts[i].respawn_timer--;
        }
    }

    // ДВИЖЕНИЕ АКТИВНЫХ ПРИЗРАКОВ С ТЕЛЕПОРТАЦИЕЙ
    for (int i = 0; i < MAX_GHOSTS; i++) {
        if (!ghosts[i].active) continue;

        // ЕСЛИ ПРИЗРАК СЛИШКОМ ДАЛЕКО ВНИЗУ - ТЕЛЕПОРТИРУЕМ ВЫСОКО НАД ПАКМАНОМ
        // Призрак отстал больше чем на 20 клеток вниз
        if (ghosts[i].y > pacman.y + 20) {
            // Телепортируем на 25-35 клеток ВЫШЕ пакмана
            int new_y = pacman.y - 25 - (rand() % 15);
            int new_x = 2 + (rand() % (MAZE_WIDTH - 3));


            // Ищем проходимую клетку
            int found = 0;
            for (int dy = -3; dy <= 3 && !found; dy++) {
                for (int dx = -3; dx <= 3 && !found; dx++) {
                    int nx = new_x + dx;
                    int ny = new_y + dy;
                    if (nx >= 1 && nx < MAZE_WIDTH - 1 &&
                        ny >= death_zone_top - 10 &&
                        is_walkable_for_ghost(nx, ny)) {
                        ghosts[i].x = nx;
                        ghosts[i].y = ny;
                        found = 1;
                        log_message("Ghost %d TELEPORTED to (%d, %d) [pacman.y=%d, diff=%d]\n",
                            i, nx, ny, pacman.y, pacman.y - ny);
                    }
                }
            }

            // Если не нашли, ставим на любую клетку по x
            if (!found) {
                for (int x = 1; x < MAZE_WIDTH - 1; x++) {
                    if (is_walkable_for_ghost(x, new_y)) {
                        ghosts[i].x = x;
                        ghosts[i].y = new_y;
                        break;
                    }
                }
            }
            continue;
        }

        // ЕСЛИ ПРИЗРАК СЛИШКОМ ДАЛЕКО ВВЕРХУ - ТОЖЕ ТЕЛЕПОРТИРУЕМ ПОБЛИЖЕ
        if (ghosts[i].y < pacman.y - 30) {
            int new_y = pacman.y - 15;
            if (new_y < death_zone_top + 2) {
                new_y = death_zone_top + 5;
            }

            int found = 0;
            for (int dy = -2; dy <= 2 && !found; dy++) {
                for (int dx = -2; dx <= 2 && !found; dx++) {
                    int nx = ghosts[i].x + dx;
                    int ny = new_y + dy;
                    if (nx >= 1 && nx < MAZE_WIDTH - 1 &&
                        ny >= death_zone_top - 5 &&
                        is_walkable_for_ghost(nx, ny)) {
                        ghosts[i].x = nx;
                        ghosts[i].y = ny;
                        found = 1;
                    }
                }
            }
            continue;
        }

        // ОБЫЧНОЕ ДВИЖЕНИЕ К ПАКМАНУ
        int dx = pacman.x - ghosts[i].x;
        int dy = pacman.y - ghosts[i].y;

        // Двигаемся вверх (так как пакман выше - у него меньше y)
        if (dy < 0 && is_walkable_for_ghost(ghosts[i].x, ghosts[i].y - 1)) {
            ghosts[i].dir = DIR_UP;
        }
        else if (dx > 0 && is_walkable_for_ghost(ghosts[i].x + 1, ghosts[i].y)) {
            ghosts[i].dir = DIR_RIGHT;
        }
        else if (dx < 0 && is_walkable_for_ghost(ghosts[i].x - 1, ghosts[i].y)) {
            ghosts[i].dir = DIR_LEFT;
        }
        else if (dy > 0 && is_walkable_for_ghost(ghosts[i].x, ghosts[i].y + 1)) {
            ghosts[i].dir = DIR_DOWN;
        }

        try_move_ghost(&ghosts[i].x, &ghosts[i].y, ghosts[i].dir);
    }

    // СПАВН НОВЫХ ПРИЗРАКОВ
    if (active_ghosts < 6) {
        ghost_spawn_timer++;

        // Спавним каждые 70 кадров
        if (ghost_spawn_timer >= 70) {
            ghost_spawn_timer = 0;

            log_message("Attempting to spawn ghost, active=%d, pacman.y=%d\n", active_ghosts, pacman.y);

            int spawned = 0;
            for (int i = 0; i < MAX_GHOSTS && !spawned; i++) {
                if (!ghosts[i].active && ghosts[i].respawn_timer <= 0) {

                    // Спавним НАД пакманом на 20-35 клеток выше
                    int spawn_y = pacman.y - 20 - (rand() % 20);
                    int spawn_x = 2 + (rand() % (MAZE_WIDTH - 3));

                    // Не даём спавниться в death zone
                    if (spawn_y < death_zone_top + 2) {
                        spawn_y = death_zone_top + 5;
                    }

                    // Ищем проходимую клетку
                    int found = 0;
                    for (int dy = -3; dy <= 3 && !found; dy++) {
                        for (int dx = -3; dx <= 3 && !found; dx++) {
                            int nx = spawn_x + dx;
                            int ny = spawn_y + dy;
                            if (nx >= 1 && nx < MAZE_WIDTH - 1 &&
                                ny >= death_zone_top - 10 &&
                                is_walkable_for_ghost(nx, ny)) {
                                spawn_x = nx;
                                spawn_y = ny;
                                found = 1;
                            }
                        }
                    }

                    if (is_walkable_for_ghost(spawn_x, spawn_y)) {
                        ghosts[i].x = spawn_x;
                        ghosts[i].y = spawn_y;
                        ghosts[i].dir = DIR_UP;
                        ghosts[i].mode = GHOST_CHASE;
                        ghosts[i].active = true;
                        ghosts[i].respawn_timer = 0;
                        active_ghosts++;
                        spawned = 1;
                        log_message("*** SPAWNED NEW ghost %d at (%d, %d) [pacman.y=%d, diff=%d] *** active=%d\n",
                            i, spawn_x, spawn_y, pacman.y, pacman.y - spawn_y, active_ghosts);
                    }
                }
            }
        }
    }
}


void check_collisions(void) {
    if (game_state == GAME_EASY_MODE) {
        return;
    }

    for (int i = 0; i < MAX_GHOSTS; i++) {
        if (ghosts[i].active && ghosts[i].x == pacman.x && ghosts[i].y == pacman.y) {
            game_state = GAME_OVER;
            update_statistics(score);
            save_statistics();
        }
    }
}

void update_statistics(int final_score) {
    stats.last_score = final_score;
    if (final_score > stats.high_score) {
        stats.high_score = final_score;
    }
}




void bot_ai(void) {
    bot_timer++;
    if (bot_timer < get_speed_delay() / 2) return;
    bot_timer = 0;

    // ЭКСТРЕННЫЙ СЛУЧАЙ - смертельная зона
    int dist_to_death = death_zone_top - pacman.y;
    if (dist_to_death < 4) {
        if (is_walkable(pacman.x, pacman.y - 1)) {
            pacman.next_dir = DIR_UP;
            return;
        }
    }

    // СТАТИЧЕСКИЕ ПЕРЕМЕННЫЕ
    static int escape_mode = 0;           // 0 = нормальный, 1 = режим побега
    static int escape_phase = 0;          // 0 = идем вниз, 1 = идем в сторону
    static int escape_step = 0;           // текущий шаг
    static int escape_direction = 1;      // 1 = вправо, -1 = влево (чередуется)
    static int no_progress_counter = 0;   // счетчик отсутствия прогресса
    static int last_y = 0;                // последняя Y позиция

    // Отслеживаем прогресс вверх
    if (pacman.y < last_y) {
        // Поднялись! Сбрасываем всё
        no_progress_counter = 0;
        escape_mode = 0;
        last_y = pacman.y;
    }
    else if (pacman.y == last_y) {
        no_progress_counter++;
    }
    else {
        last_y = pacman.y;
        no_progress_counter = 0;
    }
    last_y = pacman.y;

    // ============================================================
    // РЕЖИМ ПОБЕГА - только если долго нет прогресса (30+ кадров)
    // ============================================================
    if (escape_mode || no_progress_counter > 30) {
        if (!escape_mode) {
            // Включаем режим побега
            escape_mode = 1;
            escape_phase = 0;
            escape_step = 0;
            // Чередуем направление: сначала вправо, потом влево, потом снова вправо...
            static int last_direction = 1;
            escape_direction = last_direction;
            last_direction = -last_direction;  // меняем для следующего раза
            log_message("ESCAPE: no progress for %d frames, direction = %s\n",
                no_progress_counter, escape_direction == 1 ? "RIGHT" : "LEFT");
        }

        // Выполняем режим побега
        if (escape_phase == 0) {
            // Фаза 1: идем ВНИЗ 3-5 шагов
            if (escape_step < 5) {
                if (is_walkable(pacman.x, pacman.y + 1)) {
                    pacman.next_dir = DIR_DOWN;
                    escape_step++;
                    return;
                }
            }
            // Переход к фазе 2
            escape_phase = 1;
            escape_step = 0;
            log_message("ESCAPE: now moving %s\n", escape_direction == 1 ? "RIGHT" : "LEFT");
        }

        if (escape_phase == 1) {
            // Фаза 2: идем В СТОРОНУ (влево или вправо) 5-8 шагов
            if (escape_step < 8) {
                int nx = pacman.x + escape_direction;
                if (nx >= 1 && nx < MAZE_WIDTH - 1 && is_walkable(nx, pacman.y)) {
                    pacman.next_dir = (escape_direction == 1) ? DIR_RIGHT : DIR_LEFT;
                    escape_step++;
                    return;
                }
            }
            // Завершаем режим побега
            escape_mode = 0;
            no_progress_counter = 0;
            log_message("ESCAPE: completed, returning to normal mode\n");
            return;
        }
    }

    // ============================================================
    // НОРМАЛЬНЫЙ РЕЖИМ: всегда пытаемся идти ВВЕРХ
    // ============================================================

    // 1. Пробуем идти вверх
    if (is_walkable(pacman.x, pacman.y - 1)) {
        pacman.next_dir = DIR_UP;
        return;
    }

    // 2. Ищем проход вверх через 1-4 шага в сторону
    for (int step = 1; step <= 4; step++) {
        // Влево
        if (is_walkable(pacman.x - step, pacman.y)) {
            // Проверяем, можно ли потом пойти вверх
            if (is_walkable(pacman.x - step, pacman.y - 1)) {
                pacman.next_dir = DIR_LEFT;
                return;
            }
            // Или через 2 шага вверх
            if (step <= 3 && is_walkable(pacman.x - step, pacman.y - 2)) {
                pacman.next_dir = DIR_LEFT;
                return;
            }
        }
        // Вправо
        if (is_walkable(pacman.x + step, pacman.y)) {
            if (is_walkable(pacman.x + step, pacman.y - 1)) {
                pacman.next_dir = DIR_RIGHT;
                return;
            }
            if (step <= 3 && is_walkable(pacman.x + step, pacman.y - 2)) {
                pacman.next_dir = DIR_RIGHT;
                return;
            }
        }
    }

    // 3. Если нет прохода, пытаемся идти в сторону (не больше 3 шагов)
    static int side_step_counter = 0;
    static int side_dir = 1;

    if (side_step_counter < 3) {
        int nx = pacman.x + side_dir;
        if (nx >= 1 && nx < MAZE_WIDTH - 1 && is_walkable(nx, pacman.y)) {
            pacman.next_dir = (side_dir == 1) ? DIR_RIGHT : DIR_LEFT;
            side_step_counter++;
            return;
        }
        // Не можем идти в выбранную сторону - пробуем другую
        side_dir = -side_dir;
        side_step_counter = 0;
    }
    else {
        // Сброс счетчика
        side_step_counter = 0;
        side_dir = -side_dir;  // меняем направление
    }

    // 4. Последний вариант - идем вниз
    if (is_walkable(pacman.x, pacman.y + 1)) {
        pacman.next_dir = DIR_DOWN;
        return;
    }
}



void init_game(void) {
    log_message("=== INIT_GAME CALLED ===\n");

    srand((unsigned int)time(NULL));

    init_world();
    ensure_walkability();

    pacman.x = MAZE_WIDTH / 2;
    pacman.y = 5;
    pacman.dir = DIR_UP;
    pacman.next_dir = DIR_UP;
    pacman.lives = 3;

    // ПОЛНАЯ ОЧИСТКА ПРИЗРАКОВ
    for (int i = 0; i < MAX_GHOSTS; i++) {
        ghosts[i].active = false;
        ghosts[i].respawn_timer = 0;
        ghost_respawn_cooldown[i] = 0;
    }
    active_ghosts = 0;
    ghost_spawn_timer = 0;

    if (game_state != GAME_EASY_MODE) {
        // Стартовые призраки - НАД пакманом (МЕНЬШИЙ y)
        for (int i = 0; i < 2 && i < MAX_GHOSTS; i++) {
            int spawn_x = (i % 2 == 0) ? 4 : MAZE_WIDTH - 5;
            int spawn_y = pacman.y - 10;  // НАД пакманом (на 10 клеток выше)

            // Не даём спавниться выше death zone
            if (spawn_y < death_zone_top + 2) {
                spawn_y = death_zone_top + 5;
            }

            log_message("Trying to start ghost at (%d, %d), pacman at (%d, %d)\n",
                spawn_x, spawn_y, pacman.x, pacman.y);

            // Поиск проходимой клетки
            int found = 0;
            for (int dy = -3; dy <= 3 && !found; dy++) {
                for (int dx = -3; dx <= 3 && !found; dx++) {
                    int nx = spawn_x + dx;
                    int ny = spawn_y + dy;
                    if (nx >= 1 && nx < MAZE_WIDTH - 1 &&
                        ny >= death_zone_top - 5 &&
                        is_walkable_for_ghost(nx, ny)) {
                        spawn_x = nx;
                        spawn_y = ny;
                        found = 1;
                    }
                }
            }

            if (is_walkable_for_ghost(spawn_x, spawn_y)) {
                ghosts[i].x = spawn_x;
                ghosts[i].y = spawn_y;
                ghosts[i].dir = DIR_DOWN;  // Идут ВНИЗ к пакману
                ghosts[i].mode = GHOST_CHASE;
                ghosts[i].active = true;
                ghosts[i].respawn_timer = 0;
                ghost_respawn_cooldown[i] = 0;
                active_ghosts++;
                log_message("Starting ghost %d at (%d, %d) ABOVE pacman (pacman.y=%d)\n",
                    i, spawn_x, spawn_y, pacman.y);
            }
            else {
                log_message("Failed to find walkable position for starting ghost %d\n", i);
            }
        }
        log_message("Game started with %d active ghosts\n", active_ghosts);
    }

    // ОЧИСТКА БОНУСОВ
    for (int i = 0; i < MAX_BONUSES; i++) {
        bonuses[i].active = false;
    }

    death_zone_top = 15;
    count_dots();

    score = 0;
    current_level = 1;

    frame_counter = 0;
    bot_timer = 0;

    log_message("=== INIT_GAME COMPLETE: pacman at (%d, %d), active_ghosts=%d ===\n",
        pacman.x, pacman.y, active_ghosts);
}



int get_speed_delay(void) {
    switch (game_speed) {
    case SPEED_FAST: return 2;
    case SPEED_EXTREME: return 1;
    default: return 4;
    }
}

void game_update(void) {
    if (game_state != GAME_PLAYING && game_state != GAME_BOT_MODE && game_state != GAME_EASY_MODE) return;

    static int pacman_timer = 0;
    static int ghost_timer = 0;

    pacman_timer++;
    ghost_timer++;

    update_death_zone();
    update_bonuses();

    int speed_delay = get_speed_delay();

    if (pacman_timer >= speed_delay) {
        if (game_state == GAME_BOT_MODE) {
            bot_ai();
        }
        update_pacman();
        pacman_timer = 0;
    }

    if (ghost_timer >= speed_delay + 1) {
        update_ghosts();
        ghost_timer = 0;
    }

    check_collisions();
}

void set_pacman_direction(Direction dir) {
    if (game_state == GAME_PLAYING || game_state == GAME_EASY_MODE) {
        pacman.next_dir = dir;
    }
}

void return_to_menu(void) {
    game_state = GAME_MENU;
    menu_selection = 0;
}

void cleanup(void) {
    if (world != NULL) {
        for (int i = 0; i < MAX_ROWS; i++) {
            if (world[i] != NULL) {
                free(world[i]);
            }
        }
        free(world);
        world = NULL;
    }
}
