#ifndef PACMAN_H
#define PACMAN_H
#define MENU_ITEMS_COUNT 6
#define MAX_PATH_LENGTH 500
#define MAX_QUEUE_SIZE 500


#include <stdbool.h>
#include "raylib.h"

typedef enum {
    DIR_NONE = 0,
    DIR_UP,
    DIR_DOWN,
    DIR_LEFT,
    DIR_RIGHT
} Direction;

typedef enum {
    TILE_WALL = 0,
    TILE_DOT,
    TILE_EMPTY,
    TILE_DEATH_ZONE,
    TILE_BONUS
} TileType;

typedef enum {
    GHOST_SCATTER,
    GHOST_CHASE,
    GHOST_FRIGHTENED
} GhostMode;

typedef enum {
    GAME_MENU,
    GAME_PLAYING,
    GAME_OVER,
    GAME_BOT_MODE,
    GAME_EASY_MODE
} GameState;

typedef enum {
    SPEED_NORMAL,
    SPEED_FAST,
    SPEED_EXTREME
} GameSpeed;

typedef struct {
    int x, y;
    Direction dir;
    Direction next_dir;
    int lives;
} Pacman;

typedef struct {
    int x, y;
    Direction dir;
    GhostMode mode;
    int target_x, target_y;
    int move_cooldown;
    bool active;
    int respawn_timer;
    int corner;
} Ghost;

typedef struct {
    int x, y;
    int value;
    bool active;
    int spawn_timer;
    int lifetime;
} Bonus;

typedef struct {
    int high_score;
    int last_score;
} Statistics;

#define MAZE_WIDTH 19
#define MAX_GHOSTS 30
#define MAX_BONUSES 3
#define MAX_ROWS 2000
#define CHUNK_GEN_DISTANCE 20

extern TileType** world;
extern int world_top;
extern int world_bottom;
extern int death_zone_top;

extern Pacman pacman;
extern Ghost ghosts[MAX_GHOSTS];
extern Bonus bonuses[MAX_BONUSES];
extern int active_ghosts;
extern int score;
extern int current_level;
extern int dots_remaining;
extern int frame_counter;
extern int bot_timer;
extern int ghost_spawn_timer;

extern GameState game_state;
extern GameSpeed game_speed;
extern Statistics stats;
extern int menu_selection;

extern int screenWidth;
extern int screenHeight;
extern int cellSize;

extern int ghost_respawn_cooldown[MAX_GHOSTS];

void init_world(void);
void generate_maze_row(int y, TileType* row);
void generate_rows_above(int up_to_y);
void generate_rows_below(int down_to_y);
TileType get_tile_at(int x, int y);
void set_tile_at(int x, int y, TileType type);
int is_walkable(int x, int y);
int is_walkable_for_ghost(int x, int y);
int is_death_zone(int x, int y);
void try_move(int* x, int* y, Direction dir);
void try_move_ghost(int* x, int* y, Direction dir);
void count_dots(void);
void update_pacman(void);
void update_ghosts(void);
void update_death_zone(void);
void update_bonuses(void);
void spawn_bonus(void);
void check_collisions(void);
void init_game(void);
void game_update(void);
void set_pacman_direction(Direction dir);
void cleanup(void);
void init_death_zone(void);
void spawn_ghost_at_start_position(int index);
void spawn_two_ghosts_diagonally_up(void);
void update_statistics(int final_score);
void bot_ai(void);
int get_speed_delay(void);
void return_to_menu(void);
void save_statistics(void);
void load_statistics(void);
int has_path_to_previous(int y, TileType* current_row);
void ensure_walkability(void);
void calculate_cell_size(void);
void draw_info(void);

#endif