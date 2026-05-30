// Библиотеки для ввода-вывода и работы с ncurses.
#include <stdio.h>
#include <ncurses.h>

// Основные настройки поля, символов и скорости.
#define WIDTH 80
#define HEIGHT 25
#define ALIVE '#'
#define DEAD '.'
#define SPEED_MIN 50
#define SPEED_MAX 1000
#define SPEED_STEP 50
#define STATUS_ROW HEIGHT

// Общее состояние игры.
typedef struct {
    char cur[HEIGHT][WIDTH];
    char nxt[HEIGHT][WIDTH];
    int speed;
    int running;
} GameState;

// Прототипы функций.
void init_game(GameState *game);
int load_board(GameState *game);
int start_screen(void);
void game_loop(GameState *game);
void draw_game(const GameState *game);
void handle_key(GameState *game, int key);
void change_speed(GameState *game, int delta);
int delay_from_speed(int speed);
void evolve(GameState *game);
char next_cell(const GameState *game, int y, int x);
int count_neighbors(const GameState *game, int y, int x);
int wrap_coord(int value, int limit);
void copy_next(GameState *game);

// Точка входа: чтение поля, запуск экрана и игровой цикл.
int main(void) {
    GameState game;
    int ok;
    int result = 0;

    init_game(&game);
    ok = load_board(&game);

    if (ok == 1) {
        ok = start_screen();
    }
    if (ok == 1) {
        game_loop(&game);
        endwin();
    }
    if (ok == 0) {
        printf("Error: invalid input or terminal\n");
        result = 1;
    }

    return result;
}

// Начальная настройка состояния игры.
void init_game(GameState *game) {
    int y;
    int x;

    game->speed = SPEED_MIN;
    game->running = 1;
    for (y = 0; y < HEIGHT; y = y + 1) {
        for (x = 0; x < WIDTH; x = x + 1) {
            game->cur[y][x] = DEAD;
            game->nxt[y][x] = DEAD;
        }
    }
}

// Чтение стартового поля из stdin.
int load_board(GameState *game) {
    int ok = 1;
    int y = 0;
    int x;
    int ch = 0;
    int ended = 0;

    while (y < HEIGHT && ok == 1) {
        x = 0;
        while (x < WIDTH && ok == 1) {
            ch = getchar();
            ok = ch == ALIVE || ch == DEAD;
            if (ok == 1) game->cur[y][x] = (char)ch;
            x = x + 1;
        }
        if (ok == 1) {
            ch = getchar();
            ended = ch == EOF;
            ok = ch == '\n' || (ended == 1 && y == HEIGHT - 1);
        }
        y = y + 1;
    }
    if (ok == 1 && ended == 0) ok = getchar() == EOF;

    return ok;
}

// Переключение stdin на терминал и запуск ncurses.
int start_screen(void) {
    int ok = 1;

    if (freopen("/dev/tty", "r", stdin) == NULL) ok = 0;
    if (ok == 1) {
        initscr();
        raw();
        noecho();
        curs_set(0);
        keypad(stdscr, 1);
    }

    return ok;
}

// Главный цикл отрисовки, ввода и обновления поколений.
void game_loop(GameState *game) {
    int key;

    while (game->running == 1) {
        draw_game(game);
        timeout(delay_from_speed(game->speed));
        key = getch();
        handle_key(game, key);
        if (key == ERR) evolve(game);
    }
}

// Отрисовка поля и строки статуса.
void draw_game(const GameState *game) {
    int y;
    int x;

    for (y = 0; y < HEIGHT; y = y + 1) {
        for (x = 0; x < WIDTH; x = x + 1) {
            mvaddch(y, x, game->cur[y][x]);
        }
    }
    move(STATUS_ROW, 0);
    clrtoeol();
    mvprintw(STATUS_ROW, 0, "A/Z - speed: %d | SPACE - stop", game->speed);
    refresh();
}

// Обработка клавиш управления.
void handle_key(GameState *game, int key) {
    int changed = 0;

    if (key == ' ') game->running = 0;
    if (key == 'a' || key == 'A') {
        change_speed(game, SPEED_STEP);
        changed = 1;
    }
    if (key == 'z' || key == 'Z') {
        change_speed(game, -SPEED_STEP);
        changed = 1;
    }
    if (changed == 1) flushinp();
}

// Изменение скорости с ограничением диапазона.
void change_speed(GameState *game, int delta) {
    int value = game->speed + delta;

    if (value < SPEED_MIN) value = SPEED_MIN;
    if (value > SPEED_MAX) value = SPEED_MAX;
    game->speed = value;
}

// Перевод скорости в задержку timeout.
int delay_from_speed(int speed) {
    int delay = SPEED_MAX + SPEED_MIN - speed;

    return delay;
}

// Расчёт следующего поколения.
void evolve(GameState *game) {
    int y;
    int x;

    for (y = 0; y < HEIGHT; y = y + 1) {
        for (x = 0; x < WIDTH; x = x + 1) {
            game->nxt[y][x] = next_cell(game, y, x);
        }
    }
    copy_next(game);
}

// Правила жизни/смерти для одной клетки.
char next_cell(const GameState *game, int y, int x) {
    int n = count_neighbors(game, y, x);
    char result = DEAD;

    if (game->cur[y][x] == ALIVE && (n == 2 || n == 3)) result = ALIVE;
    if (game->cur[y][x] == DEAD && n == 3) result = ALIVE;

    return result;
}

// Подсчёт живых соседей вокруг клетки.
int count_neighbors(const GameState *game, int y, int x) {
    int dy;
    int dx;
    int count = 0;
    int same_cell;

    for (dy = -1; dy <= 1; dy = dy + 1) {
        for (dx = -1; dx <= 1; dx = dx + 1) {
            same_cell = dy == 0 && dx == 0;
            if (same_cell == 0) {
                count = count + (game->cur[wrap_coord(y + dy, HEIGHT)]
                                           [wrap_coord(x + dx, WIDTH)] == ALIVE);
            }
        }
    }
    return count;
}

// Зацикливание координат на краях поля.
int wrap_coord(int value, int limit) {
    int result = value;

    if (result < 0) result = limit - 1;
    if (result >= limit) result = 0;

    return result;
}

// Копирование рассчитанного поля в текущее.
void copy_next(GameState *game) {
    int y;
    int x;

    for (y = 0; y < HEIGHT; y = y + 1) {
        for (x = 0; x < WIDTH; x = x + 1) {
            game->cur[y][x] = game->nxt[y][x];
        }
    }
}
