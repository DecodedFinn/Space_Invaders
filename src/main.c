#include <stddef.h>
#include "screen.h"

#define SECTION_NAME(name) __attribute__((section(".text." #name)))

#define SCREEN_BASE ((volatile unsigned short*)0x202400)
#define SCREEN_WIDTH  32
#define SCREEN_HEIGHT 16

#define BTN_LEFT  (1 << 0)
#define BTN_RIGHT (1 << 1)
#define BTN_FIRE  (1 << 2)
#define BTN_START (1 << 3)

#define ENEMY_ROWS 4
#define ENEMY_COLS 8
#define MAX_ENEMY_BULLETS 3
#define MAX_PLAYER_BULLETS 4
#define PLAYER_Y (SCREEN_HEIGHT - 1)

char enemies[ENEMY_ROWS][ENEMY_COLS];
int enemy_dx = 1;  // Direction: 1 = right, -1 = left
int enemy_x = 0;   // Current leftmost X offset
int enemy_y = 1;   // Current top Y position
int move_counter = 0;

char screen[SCREEN_HEIGHT][SCREEN_WIDTH];
int player_x = SCREEN_WIDTH / 2;
int player_lives = 4;
static uint16_t rand_seed = 0xACE1;

int lives_row = SCREEN_HEIGHT - 1;
int lives_col = 0;

typedef struct {
    uint16_t x;
    uint16_t y;
} ScreenPos;

typedef struct {
    int x, y;
    int active;
} Bullet;

Bullet enemy_bullets[MAX_ENEMY_BULLETS];

// typedef struct {
//     int x, y;
//     int active;
// } Bullet;

Bullet player_bullets[MAX_PLAYER_BULLETS];  // Replace bullet_x/y/active

void srand16(uint16_t seed) {
    rand_seed = seed;
}


uint16_t rand16() {
    // Linear Feedback Shift Register (LFSR), 16-bit safe
    rand_seed ^= rand_seed << 7;
    rand_seed ^= rand_seed >> 9;
    rand_seed ^= rand_seed << 8;
    return rand_seed;
}

void map_screen_address_to_tile(uint16_t* tile, ScreenPos* pos) {
    uint16_t ch = *tile;

    // Character remapping
    if (ch >= 0x60) {
        if (ch == 0x60) {
            *tile = 0x1C;
        } else if (ch < 0x7B) {
            *tile &= 0x1F;
        } else if (ch == 0x5B) {
            *tile = 0x28;
        } else if (ch == 0x5D) {
            *tile = 0x29;
        } else {
            *tile &= 0x3F;
        }
    } else {
        // control characters
        switch (ch) {
            case 0x24:
                *tile = 0x1C;
                break;
            case 0x5B:
                *tile = 0x28;
                break;
            case 0x5D:
                *tile = 0x29;
                break;
            default:
                *tile &= 0x3F;
                break;
        }
    }

    // Calculate VRAM offset
    uint32_t offset = pos->y * SCREEN_WIDTH + pos->x;  // 32 tiles per row
    volatile uint16_t* screen_addr = SCREEN_BASE + offset;

    *tile = 0 | *tile;

    // Write tile to screen
    *screen_addr = *tile;
}

// 🆕 Print a character at next screen position (used in render)
void draw_text_centered(const char* msg, int row) {
    int len = 0;
    while (msg[len]) len++;

    int start = (SCREEN_WIDTH - len) / 2;
    for (int i = 0; i < len; i++) {
        screen[row][start + i] = msg[i];
    }
}

void clear_screen_buf() {
    for (int y = 0; y < SCREEN_HEIGHT; y++)
        for (int x = 0; x < SCREEN_WIDTH; x++)
            screen[y][x] = ' ';
}

void render() {
    //clear_screen();  // Clear hardware screen (VRAM)
    for (int y = 0; y < SCREEN_HEIGHT; y++) {
        for (int x = 0; x < SCREEN_WIDTH; x++) {
            uint16_t ch = screen[y][x];
            ScreenPos pos = { x, y };
            map_screen_address_to_tile(&ch, &pos);
        }
    }
}

void init_enemies() {
    for (int y = 0; y < ENEMY_ROWS; y++) {
        for (int x = 0; x < ENEMY_COLS; x++) {
            enemies[y][x] = 1;  // enemy exists
        }
    }
}

void move_enemies() {
    move_counter++;
    if (move_counter >= 10) {  // slow down movement
        move_counter = 0;
        int at_edge = 0;
        for (int y = 0; y < ENEMY_ROWS; y++) {
            for (int x = 0; x < ENEMY_COLS; x++) {
                if (enemies[y][x]) {
                    int sx = enemy_x + x * 2 + enemy_dx;
                    if (sx < 0 || sx >= SCREEN_WIDTH) {
                        at_edge = 1;
                        break;
                    }
                }
            }
            if (at_edge) break;
        }

        if (at_edge) {
            enemy_dx = -enemy_dx;
            enemy_y++;  // move down
        } else {
            enemy_x += enemy_dx;
        }
    }
}

void reset_game() {
    player_lives = 4;
    player_x = SCREEN_WIDTH / 2;

    for (int i = 0; i < MAX_PLAYER_BULLETS; i++) {
        player_bullets[i].active = 0;
    }

    for (int i = 0; i < MAX_ENEMY_BULLETS; i++) {
        enemy_bullets[i].active = 0;
    }

    enemy_x = 0;
    enemy_y = 1;
    enemy_dx = 1;

    init_enemies();
}

void CheckGameOver() {

    for (int i = 0; i < MAX_ENEMY_BULLETS; i++) {
        if (enemy_bullets[i].active &&
            enemy_bullets[i].y == PLAYER_Y &&
            enemy_bullets[i].x == player_x) {

            enemy_bullets[i].active = 0;  // remove bullet
            player_lives--;

            if (player_lives <= 0) {
                clear_screen_buf();
                draw_text_centered("GAME OVER", SCREEN_HEIGHT / 2);
                render();
                while (ReadButtons() != 19328) { }
                reset_game();
                return;  // Exit and resume game
            }
        }
    }

    for (int y = 0; y < ENEMY_ROWS; y++) {
        for (int x = 0; x < ENEMY_COLS; x++) {
            if (enemies[y][x]) {
                int sx = enemy_x + x * 2;
                int sy = enemy_y + y;
                if (sy >= PLAYER_Y) {
                    // Game Over!
                    clear_screen_buf();
                    draw_text_centered("GAME OVER", SCREEN_HEIGHT / 2);
                    render();
                    while (ReadButtons() != 19328) { }

                    reset_game();
                    init_enemies();
                    return;
                }
            }
        }
    }
}

void Spawn_Bullets() {
    for (int i = 0; i < MAX_ENEMY_BULLETS; i++) {
        if (!enemy_bullets[i].active) {
            // Try to pick a random enemy
            for (int tries = 0; tries < 10; tries++) {
                int col = rand16() % ENEMY_COLS;
                int row = ENEMY_ROWS - 1;
                while (row >= 0 && !enemies[row][col]) row--;
                if (row >= 0) {
                    enemy_bullets[i].x = enemy_x + col * 2;
                    enemy_bullets[i].y = enemy_y + row + 1;
                    enemy_bullets[i].active = 1;
                    break;
                }
            }
            break;  // only spawn one per frame
        }
    }

    for (int i = 0; i < MAX_ENEMY_BULLETS; i++) {
        if (enemy_bullets[i].active) {
            enemy_bullets[i].y++;
            if (enemy_bullets[i].y >= SCREEN_HEIGHT) {
                enemy_bullets[i].active = 0;
            } else {
                screen[enemy_bullets[i].y][enemy_bullets[i].x] = '!';
            }
        }
    }
}

void DoEnemyRoutine() {

    for (int y = 0; y < ENEMY_ROWS; y++) {
        for (int x = 0; x < ENEMY_COLS; x++) {
            if (enemies[y][x]) {
                int sx = enemy_x + x * 2;  // spacing between enemies
                int sy = enemy_y + y;
                if (sx >= 0 && sx < SCREEN_WIDTH && sy >= 0 && sy < SCREEN_HEIGHT)
                    screen[sy][sx] = 'A';
            }
        }
    }

    move_enemies();

    CheckGameOver();

    Spawn_Bullets();
}

void draw_number(uint16_t value, int x, int y) {
    char digits[6] = "00000";
    int i = 4;

    // Manual conversion to decimal (base 10) without using /
    while (value >= 10000) { digits[0]++; value -= 10000; }
    while (value >= 1000)  { digits[1]++; value -= 1000; }
    while (value >= 100)   { digits[2]++; value -= 100; }
    while (value >= 10)    { digits[3]++; value -= 10; }
    digits[4] += value;

    // Remove leading zeros
    int start = 0;
    while (start < 4 && digits[start] == '0') start++;

    for (int j = 0; j < 5 - start; j++) {
        if (x + j < SCREEN_WIDTH)
            screen[y][x + j] = digits[start + j];
    }

    // Special case for 0
    if (start == 5)
        screen[y][x] = '0';
}


void game_loop() {
    clear_screen_buf();

    reset_game();

    while (1) {
        // 1. Read input
        uint32_t btns = ReadButtons();

        if (btns == 19232 && player_x > 0) {
            player_x--;
        }
        // Right movement
        else if (btns == 19264 && player_x < SCREEN_WIDTH - 1) {
            player_x++;
        }
        // Shoot
        else if (btns == 19208) {
        for (int i = 0; i < MAX_PLAYER_BULLETS; i++) {
            if (!player_bullets[i].active) {
                player_bullets[i].x = player_x;
                player_bullets[i].y = SCREEN_HEIGHT - 2;
                player_bullets[i].active = 1;
                break;
            }
        }
    }


        

        // 2. Clear screen buffer
        clear_screen_buf();
        // draw_number(btns, 3, SCREEN_HEIGHT - 1);  // Bottom-left corner
        const char* label = "LIVES ";
        for (int i = 0; label[i]; i++) {
            screen[lives_row][lives_col + i] = label[i];
        }
        // Add the number after the label
        screen[lives_row][lives_col + 7] = '0' + player_lives;

        // 3. Draw player
        screen[SCREEN_HEIGHT - 1][player_x] = '@';

        // 4. Move and draw bullet
        for (int i = 0; i < MAX_PLAYER_BULLETS; i++) {
            if (player_bullets[i].active) {
                int bx = player_bullets[i].x;
                int by = player_bullets[i].y;

                // Check for hit
                int hit = 0;
                for (int y = 0; y < ENEMY_ROWS && !hit; y++) {
                    for (int x = 0; x < ENEMY_COLS && !hit; x++) {
                        if (enemies[y][x]) {
                            int ex = enemy_x + x * 2;
                            int ey = enemy_y + y;
                            if (bx == ex && by == ey) {
                                enemies[y][x] = 0;
                                player_bullets[i].active = 0;
                                hit = 1;
                            }
                        }
                    }
                }

                if (!hit) {
                    screen[by][bx] = '^';
                    player_bullets[i].y--;
                    if (player_bullets[i].y < 0)
                        player_bullets[i].active = 0;
                }
            }
        }

        // 5. Enemies stuff
        DoEnemyRoutine();

        

        // 6. Render
        render();

        //delay_frame();  // wait a bit
    }
}

SECTION_NAME(main)
void main() {
    InitIO(L'O', L'C');
    clear_screen();
    InitIO(L'I', L'K');
    game_loop();
    while(1) {} ;
}
