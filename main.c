/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * Exact Sudoku — a Sudoku game for jailbroken Kindle devices.
 * Copyright (C) 2026  <YOUR NAME OR HANDLE>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * The puzzle generation algorithm and all source code in this file are
 * original work.  GNOME Sudoku is credited for conceptual lineage only;
 * no GNOME Sudoku source code was copied or adapted.
 */

#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>
#include <cairo.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define APP_TITLE "Exact Sudoku"
#define EXACT_WINDOW_TITLE "L:A_N:application_ID:exactsudoku_PC:N_O:URL"
#define EXACT_WINDOW_TITLE_TOPBAR "L:A_N:application_PC:T_ID:exactsudoku_O:URL"
#define SAVE_PATH "/mnt/us/extensions/exact-sudoku/exact-sudoku.save"
#define LOG_PATH "/mnt/us/exact-sudoku.log"
#define EXACT_APP_WIDTH 1072
#define EXACT_APP_HEIGHT 1448
#define SUDOKU_SIZE 9

typedef enum {
    DIFFICULTY_EASY = 0,
    DIFFICULTY_MEDIUM,
    DIFFICULTY_HARD
} Difficulty;

typedef struct {
    int puzzle[SUDOKU_SIZE][SUDOKU_SIZE];
    int solution[SUDOKU_SIZE][SUDOKU_SIZE];
    int current[SUDOKU_SIZE][SUDOKU_SIZE];
    int fixed[SUDOKU_SIZE][SUDOKU_SIZE];
    int pencil[SUDOKU_SIZE][SUDOKU_SIZE][SUDOKU_SIZE + 1]; /* [row][col][digit 1-9] */
    int history[512][SUDOKU_SIZE][SUDOKU_SIZE];
    int history_len;
    int selected_row;
    int selected_col;
    Difficulty difficulty;
} SudokuGame;

typedef struct {
    GtkWidget *window;
    GtkWidget *board;
    GtkWidget *status;
    GtkWidget *difficulty_combo;
    GtkWidget *pencil_button;
    GtkWidget *number_buttons[10];
    SudokuGame game;
    gboolean pencil_mode;
    char message[192];
} AppState;

static AppState app;

static const char *exact_window_title(void)
{
    const char *value = g_getenv("EXACT_SHOW_TOPBAR");
    return (value != NULL && value[0] != '\0' && strcmp(value, "0") != 0) ? EXACT_WINDOW_TITLE_TOPBAR
                                                                          : EXACT_WINDOW_TITLE;
}

static void app_log(const char *message)
{
    FILE *f = fopen(LOG_PATH, "a");
    if (!f)
        return;
    fprintf(f, "[app] %s\n", message);
    fclose(f);
}

static void set_message(const char *message)
{
    g_strlcpy(app.message, message, sizeof(app.message));
    gtk_label_set_text(GTK_LABEL(app.status), app.message);
}

static void app_apply_high_contrast(GtkWidget *widget)
{
    GdkColor black = { 0, 0x0000, 0x0000, 0x0000 };
    GdkColor white = { 0, 0xffff, 0xffff, 0xffff };

    gtk_widget_modify_fg(widget, GTK_STATE_NORMAL, &black);
    gtk_widget_modify_fg(widget, GTK_STATE_ACTIVE, &black);
    gtk_widget_modify_fg(widget, GTK_STATE_SELECTED, &white);
    gtk_widget_modify_text(widget, GTK_STATE_NORMAL, &black);
    gtk_widget_modify_text(widget, GTK_STATE_SELECTED, &white);
    gtk_widget_modify_base(widget, GTK_STATE_NORMAL, &white);
    gtk_widget_modify_base(widget, GTK_STATE_SELECTED, &black);
    gtk_widget_modify_bg(widget, GTK_STATE_NORMAL, &white);
    gtk_widget_modify_bg(widget, GTK_STATE_SELECTED, &black);
}

static void app_install_kindle_style(void)
{
    gtk_rc_parse_string(
        "style \"kindle_high_contrast\" {\n"
        "  fg[NORMAL] = \"#000000\"\n"
        "  fg[ACTIVE] = \"#000000\"\n"
        "  fg[PRELIGHT] = \"#ffffff\"\n"
        "  fg[SELECTED] = \"#ffffff\"\n"
        "  text[NORMAL] = \"#000000\"\n"
        "  text[ACTIVE] = \"#000000\"\n"
        "  text[SELECTED] = \"#ffffff\"\n"
        "  base[NORMAL] = \"#ffffff\"\n"
        "  base[ACTIVE] = \"#ffffff\"\n"
        "  base[SELECTED] = \"#000000\"\n"
        "  bg[NORMAL] = \"#ffffff\"\n"
        "  bg[ACTIVE] = \"#ffffff\"\n"
        "  bg[PRELIGHT] = \"#000000\"\n"
        "  bg[SELECTED] = \"#000000\"\n"
        "}\n"
        "gtk-button-images = 0\n"
        "gtk-menu-images = 0\n"
        "class \"GtkComboBox\" style \"kindle_high_contrast\"\n"
        "class \"GtkCellView\" style \"kindle_high_contrast\"\n"
        "class \"GtkMenu\" style \"kindle_high_contrast\"\n"
        "class \"GtkMenuItem\" style \"kindle_high_contrast\"\n"
        "widget_class \"*GtkComboBox*\" style \"kindle_high_contrast\"\n"
        "widget_class \"*GtkMenu*\" style \"kindle_high_contrast\"\n"
    );
}

static void push_history(void)
{
    if (app.game.history_len >= 512)
        memmove(app.game.history, app.game.history + 1, sizeof(app.game.history[0]) * 511);
    else
        app.game.history_len++;
    memcpy(app.game.history[app.game.history_len - 1], app.game.current, sizeof(app.game.current));
}

static int pattern_value(int row, int col)
{
    return (row * 3 + row / 3 + col) % 9 + 1;
}

static void shuffle_ints(int *items, int count)
{
    int i;
    for (i = count - 1; i > 0; i--) {
        int j = g_random_int_range(0, i + 1);
        int t = items[i];
        items[i] = items[j];
        items[j] = t;
    }
}

static void generate_solution(void)
{
    int digits[9] = {1,2,3,4,5,6,7,8,9};
    int bands[3] = {0,1,2};
    int stacks[3] = {0,1,2};
    int row_order[9];
    int col_order[9];
    int i, b, n, row, col;

    shuffle_ints(digits, 9);
    shuffle_ints(bands, 3);
    shuffle_ints(stacks, 3);
    for (i = 0; i < 3; i++) {
        int rows[3] = {0,1,2};
        int cols[3] = {0,1,2};
        shuffle_ints(rows, 3);
        shuffle_ints(cols, 3);
        for (n = 0; n < 3; n++) {
            row_order[i * 3 + n] = bands[i] * 3 + rows[n];
            col_order[i * 3 + n] = stacks[i] * 3 + cols[n];
        }
    }

    for (row = 0; row < 9; row++) {
        for (col = 0; col < 9; col++) {
            b = pattern_value(row_order[row], col_order[col]) - 1;
            app.game.solution[row][col] = digits[b];
        }
    }
}

static int givens_for_difficulty(Difficulty difficulty)
{
    if (difficulty == DIFFICULTY_EASY)
        return 42;
    if (difficulty == DIFFICULTY_MEDIUM)
        return 34;
    return 28;
}

static void new_game(void)
{
    int cells[81];
    int keep;
    int i, row, col;

    memset(&app.game, 0, sizeof(app.game));
    app.game.selected_row = -1;
    app.game.selected_col = -1;
    app.game.difficulty = gtk_combo_box_get_active(GTK_COMBO_BOX(app.difficulty_combo));
    if (app.game.difficulty < 0)
        app.game.difficulty = DIFFICULTY_MEDIUM;

    generate_solution();
    memcpy(app.game.puzzle, app.game.solution, sizeof(app.game.solution));
    keep = givens_for_difficulty(app.game.difficulty);
    for (i = 0; i < 81; i++)
        cells[i] = i;
    shuffle_ints(cells, 81);
    for (i = keep; i < 81; i++) {
        row = cells[i] / 9;
        col = cells[i] % 9;
        app.game.puzzle[row][col] = 0;
    }
    memcpy(app.game.current, app.game.puzzle, sizeof(app.game.puzzle));
    for (row = 0; row < 9; row++) {
        for (col = 0; col < 9; col++)
            app.game.fixed[row][col] = app.game.puzzle[row][col] != 0;
    }
    set_message("New puzzle. Tap a cell, then a number.");
    gtk_widget_queue_draw(app.board);
}

static gboolean puzzle_complete(void)
{
    int row, col;
    for (row = 0; row < 9; row++) {
        for (col = 0; col < 9; col++) {
            if (app.game.current[row][col] != app.game.solution[row][col])
                return FALSE;
        }
    }
    return TRUE;
}

static gboolean current_has_conflict_at(int row, int col)
{
    int n = app.game.current[row][col];
    int i;
    int br = (row / 3) * 3;
    int bc = (col / 3) * 3;
    if (n == 0)
        return FALSE;
    for (i = 0; i < 9; i++) {
        if (i != col && app.game.current[row][i] == n)
            return TRUE;
        if (i != row && app.game.current[i][col] == n)
            return TRUE;
    }
    for (i = 0; i < 9; i++) {
        int r = br + i / 3;
        int c = bc + i % 3;
        if ((r != row || c != col) && app.game.current[r][c] == n)
            return TRUE;
    }
    return FALSE;
}

static void board_geometry(GtkWidget *widget, double *left, double *top, double *cell)
{
    double w = widget->allocation.width;
    double h = widget->allocation.height;
    double size = MIN(w - 24, h - 24);
    *cell = floor(size / 9.0);
    size = *cell * 9.0;
    *left = floor((w - size) / 2.0);
    *top = floor((h - size) / 2.0);
}

static void draw_centered_text(cairo_t *cr, const char *text, double x, double y, double size, gboolean bold)
{
    cairo_text_extents_t ext;
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, size);
    cairo_text_extents(cr, text, &ext);
    cairo_move_to(cr, x - ext.width / 2.0 - ext.x_bearing, y - ext.height / 2.0 - ext.y_bearing);
    cairo_show_text(cr, text);
}

static gboolean board_expose(GtkWidget *widget, GdkEventExpose *event, gpointer data)
{
    cairo_t *cr;
    double left, top, cell;
    int row, col;
    (void)event;
    (void)data;

    cr = gdk_cairo_create(widget->window);
    board_geometry(widget, &left, &top, &cell);
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_paint(cr);

    for (row = 0; row < 9; row++) {
        for (col = 0; col < 9; col++) {
            double x = left + col * cell;
            double y = top + row * cell;
            int value = app.game.current[row][col];
            gboolean selected = row == app.game.selected_row && col == app.game.selected_col;
            gboolean peer = app.game.selected_row >= 0 &&
                            (row == app.game.selected_row || col == app.game.selected_col ||
                             (row / 3 == app.game.selected_row / 3 && col / 3 == app.game.selected_col / 3));

            if (selected)
                cairo_set_source_rgb(cr, 0.70, 0.70, 0.70);
            else if (peer)
                cairo_set_source_rgb(cr, 0.90, 0.90, 0.90);
            else
                cairo_set_source_rgb(cr, 1, 1, 1);
            cairo_rectangle(cr, x, y, cell, cell);
            cairo_fill(cr);

            if (value != 0) {
                char buf[4];
                if (app.game.fixed[row][col])
                    cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
                else if (current_has_conflict_at(row, col))
                    cairo_set_source_rgb(cr, 0.55, 0.0, 0.0);
                else
                    cairo_set_source_rgb(cr, 0.15, 0.15, 0.75);
                g_snprintf(buf, sizeof(buf), "%d", value);
                draw_centered_text(cr, buf, x + cell / 2.0, y + cell / 2.0, cell * 0.62, app.game.fixed[row][col]);
            } else {
                int d;
                double sub = cell / 3.0;
                for (d = 1; d <= 9; d++) {
                    int state = app.game.pencil[row][col][d];
                    if (state) {
                        char buf[3];
                        int pr = (d - 1) / 3;
                        int pc = (d - 1) % 3;
                        double cx = x + pc * sub + sub / 2.0;
                        double cy = y + pr * sub + sub / 2.0;
                        g_snprintf(buf, sizeof(buf), "%d", d);
                        cairo_set_source_rgb(cr,
                            state == 2 ? 0.50 : 0.0,
                            state == 2 ? 0.50 : 0.0,
                            state == 2 ? 0.50 : 0.0);
                        draw_centered_text(cr, buf, cx, cy, sub * 0.75, FALSE);
                        if (state == 2) {
                            cairo_set_line_width(cr, 2.0);
                            cairo_move_to(cr, cx - sub * 0.30, cy);
                            cairo_line_to(cr, cx + sub * 0.30, cy);
                            cairo_stroke(cr);
                        }
                    }
                }
            }
        }
    }

    for (row = 0; row <= 9; row++) {
        cairo_set_source_rgb(cr, 0, 0, 0);
        cairo_set_line_width(cr, row % 3 == 0 ? 4.0 : 1.5);
        cairo_move_to(cr, left, top + row * cell + 0.5);
        cairo_line_to(cr, left + 9 * cell, top + row * cell + 0.5);
        cairo_stroke(cr);
    }
    for (col = 0; col <= 9; col++) {
        cairo_set_source_rgb(cr, 0, 0, 0);
        cairo_set_line_width(cr, col % 3 == 0 ? 4.0 : 1.5);
        cairo_move_to(cr, left + col * cell + 0.5, top);
        cairo_line_to(cr, left + col * cell + 0.5, top + 9 * cell);
        cairo_stroke(cr);
    }

    cairo_destroy(cr);
    return FALSE;
}

static gboolean board_button(GtkWidget *widget, GdkEventButton *event, gpointer data)
{
    double left, top, cell;
    int row, col;
    (void)data;
    if (event->button != 1)
        return FALSE;
    board_geometry(widget, &left, &top, &cell);
    col = (int)((event->x - left) / cell);
    row = (int)((event->y - top) / cell);
    if (row < 0 || row >= 9 || col < 0 || col >= 9)
        return TRUE;
    app.game.selected_row = row;
    app.game.selected_col = col;
    if (app.game.fixed[row][col])
        set_message("This is a fixed clue.");
    else
        set_message("Choose a number or Clear.");
    gtk_widget_queue_draw(app.board);
    return TRUE;
}

static void set_selected_value(int value)
{
    int row = app.game.selected_row;
    int col = app.game.selected_col;
    if (row < 0 || col < 0) {
        set_message("Select a cell first.");
        return;
    }
    if (app.game.fixed[row][col]) {
        set_message("Fixed clues cannot be changed.");
        return;
    }
    push_history();
    app.game.current[row][col] = value;
    if (value != 0)
        memset(app.game.pencil[row][col], 0, sizeof(app.game.pencil[row][col]));
    if (puzzle_complete())
        set_message("Solved!");
    else if (value == 0)
        set_message("Cell cleared.");
    else if (current_has_conflict_at(row, col))
        set_message("Conflict: same number already sees this cell.");
    else
        set_message("Move entered.");
    gtk_widget_queue_draw(app.board);
}

static void toggle_pencil_mark(int value)
{
    int row = app.game.selected_row;
    int col = app.game.selected_col;
    if (row < 0 || col < 0) {
        set_message("Select an empty cell first.");
        return;
    }
    if (app.game.fixed[row][col] || app.game.current[row][col] != 0) {
        set_message("Pencil marks only go in empty cells.");
        return;
    }
    if (value == 0) {
        memset(app.game.pencil[row][col], 0, sizeof(app.game.pencil[row][col]));
        set_message("Pencil marks cleared.");
    } else {
        int st;
        app.game.pencil[row][col][value] = (app.game.pencil[row][col][value] + 1) % 3;
        st = app.game.pencil[row][col][value];
        set_message(st == 1 ? "Candidate marked." :
                    st == 2 ? "Eliminated (crossed out)." : "Mark cleared.");
    }
    gtk_widget_queue_draw(app.board);
}

static void pencil_mode_cb(GtkWidget *widget, gpointer data)
{
    (void)widget;
    (void)data;
    app.pencil_mode = !app.pencil_mode;
    gtk_button_set_label(GTK_BUTTON(app.pencil_button),
                         app.pencil_mode ? "Fill" : "Pencil");
    set_message(app.pencil_mode ? "Pencil mode: tap numbers to mark candidates." :
                                  "Fill mode: tap numbers to fill cells.");
}

static void number_cb(GtkWidget *widget, gpointer data)
{
    (void)widget;
    if (app.pencil_mode)
        toggle_pencil_mark(GPOINTER_TO_INT(data));
    else
        set_selected_value(GPOINTER_TO_INT(data));
}

static void new_cb(GtkWidget *widget, gpointer data)
{
    (void)widget;
    (void)data;
    new_game();
}

static void undo_cb(GtkWidget *widget, gpointer data)
{
    (void)widget;
    (void)data;
    if (app.game.history_len <= 0) {
        set_message("Nothing to undo.");
        return;
    }
    app.game.history_len--;
    memcpy(app.game.current, app.game.history[app.game.history_len], sizeof(app.game.current));
    set_message("Undid last entry.");
    gtk_widget_queue_draw(app.board);
}

static void hint_cb(GtkWidget *widget, gpointer data)
{
    int row = app.game.selected_row;
    int col = app.game.selected_col;
    (void)widget;
    (void)data;
    if (row < 0 || col < 0 || app.game.fixed[row][col]) {
        set_message("Select an empty cell for a hint.");
        return;
    }
    push_history();
    app.game.current[row][col] = app.game.solution[row][col];
    set_message("Hint filled.");
    gtk_widget_queue_draw(app.board);
}

static void check_cb(GtkWidget *widget, gpointer data)
{
    int row, col;
    int filled = 0;
    (void)widget;
    (void)data;
    for (row = 0; row < 9; row++) {
        for (col = 0; col < 9; col++) {
            if (app.game.current[row][col] != 0)
                filled++;
            if (current_has_conflict_at(row, col)) {
                set_message("There is at least one conflict.");
                return;
            }
        }
    }
    if (puzzle_complete())
        set_message("Solved.");
    else {
        char buf[96];
        g_snprintf(buf, sizeof(buf), "No conflicts. %d cells left.", 81 - filled);
        set_message(buf);
    }
}

static void save_cb(GtkWidget *widget, gpointer data)
{
    FILE *f;
    int row, col;
    (void)widget;
    (void)data;
    f = fopen(SAVE_PATH, "w");
    if (!f) {
        set_message("Save failed.");
        return;
    }
    fprintf(f, "%d %d %d %d\n", app.game.difficulty, app.game.selected_row, app.game.selected_col, app.game.history_len);
    for (row = 0; row < 9; row++) {
        for (col = 0; col < 9; col++)
            fprintf(f, "%d %d %d\n", app.game.puzzle[row][col], app.game.solution[row][col], app.game.current[row][col]);
    }
    fclose(f);
    set_message("Game saved.");
}

static void load_cb(GtkWidget *widget, gpointer data)
{
    FILE *f;
    int row, col, history_len;
    (void)widget;
    (void)data;
    f = fopen(SAVE_PATH, "r");
    if (!f) {
        set_message("No saved game found.");
        return;
    }
    memset(&app.game, 0, sizeof(app.game));
    if (fscanf(f, "%d %d %d %d", (int *)&app.game.difficulty, &app.game.selected_row, &app.game.selected_col, &history_len) != 4) {
        fclose(f);
        set_message("Save file is invalid.");
        return;
    }
    for (row = 0; row < 9; row++) {
        for (col = 0; col < 9; col++) {
            if (fscanf(f, "%d %d %d", &app.game.puzzle[row][col], &app.game.solution[row][col], &app.game.current[row][col]) != 3) {
                fclose(f);
                set_message("Save file is invalid.");
                return;
            }
            app.game.fixed[row][col] = app.game.puzzle[row][col] != 0;
        }
    }
    fclose(f);
    gtk_combo_box_set_active(GTK_COMBO_BOX(app.difficulty_combo), app.game.difficulty);
    app.game.history_len = 0;
    set_message("Game loaded.");
    gtk_widget_queue_draw(app.board);
}

static void quit_cb(GtkWidget *widget, gpointer data)
{
    (void)widget;
    (void)data;
    gtk_main_quit();
}

static GtkWidget *add_button(GtkWidget *box, const char *label, GCallback cb)
{
    GtkWidget *button = gtk_button_new_with_label(label);
    gtk_widget_set_size_request(button, 118, 64);
    app_apply_high_contrast(button);
    gtk_box_pack_start(GTK_BOX(box), button, TRUE, TRUE, 0);
    g_signal_connect(button, "clicked", cb, NULL);
    return button;
}

static gboolean combo_button_press_cb(GtkWidget *widget, GdkEventButton *event, gpointer data)
{
    (void)data;
    if (event->type != GDK_BUTTON_PRESS || event->button != 1)
        return FALSE;
    gtk_widget_grab_focus(widget);
    gtk_combo_box_popup(GTK_COMBO_BOX(widget));
    return TRUE;
}

int main(int argc, char **argv)
{
    GtkWidget *root;
    GtkWidget *title;
    GtkWidget *toolbar;
    GtkWidget *settings;
    GtkWidget *numbers;
    int i;

    app_log("startup");
    gtk_init(&argc, &argv);
    app_log("gtk initialized");
    app_install_kindle_style();

    app.window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(app.window), exact_window_title());
    gtk_window_set_default_size(GTK_WINDOW(app.window), EXACT_APP_WIDTH, EXACT_APP_HEIGHT);
    gtk_window_set_resizable(GTK_WINDOW(app.window), TRUE);
    gtk_window_move(GTK_WINDOW(app.window), 0, 0);
    gtk_window_set_position(GTK_WINDOW(app.window), GTK_WIN_POS_NONE);
    gtk_container_set_border_width(GTK_CONTAINER(app.window), 8);
    g_signal_connect(app.window, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    root = gtk_vbox_new(FALSE, 8);
    gtk_container_set_border_width(GTK_CONTAINER(root), 10);
    gtk_container_add(GTK_CONTAINER(app.window), root);

    title = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(title), "<b>Exact Sudoku</b>");
    gtk_box_pack_start(GTK_BOX(root), title, FALSE, FALSE, 0);

    app.status = gtk_label_new("");
    gtk_misc_set_alignment(GTK_MISC(app.status), 0.5, 0.5);
    gtk_label_set_ellipsize(GTK_LABEL(app.status), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(root), app.status, FALSE, FALSE, 0);

    /* Row 1: navigation actions */
    toolbar = gtk_hbox_new(TRUE, 6);
    gtk_box_pack_start(GTK_BOX(root), toolbar, FALSE, FALSE, 0);
    add_button(toolbar, "New",  G_CALLBACK(new_cb));
    add_button(toolbar, "Undo", G_CALLBACK(undo_cb));
    add_button(toolbar, "Save", G_CALLBACK(save_cb));
    add_button(toolbar, "Load", G_CALLBACK(load_cb));
    add_button(toolbar, "Quit", G_CALLBACK(quit_cb));

    /* Row 2: difficulty selector + game-play tools */
    settings = gtk_hbox_new(FALSE, 6);
    gtk_box_pack_start(GTK_BOX(root), settings, FALSE, FALSE, 0);
    app.difficulty_combo = gtk_combo_box_new_text();
    gtk_combo_box_append_text(GTK_COMBO_BOX(app.difficulty_combo), "Easy");
    gtk_combo_box_append_text(GTK_COMBO_BOX(app.difficulty_combo), "Medium");
    gtk_combo_box_append_text(GTK_COMBO_BOX(app.difficulty_combo), "Hard");
    gtk_combo_box_set_active(GTK_COMBO_BOX(app.difficulty_combo), DIFFICULTY_MEDIUM);
    gtk_widget_set_size_request(app.difficulty_combo, 280, 64);
    app_apply_high_contrast(app.difficulty_combo);
    gtk_widget_add_events(app.difficulty_combo, GDK_BUTTON_PRESS_MASK);
    g_signal_connect(app.difficulty_combo, "button-press-event", G_CALLBACK(combo_button_press_cb), NULL);
    gtk_box_pack_start(GTK_BOX(settings), app.difficulty_combo, FALSE, FALSE, 0);
    add_button(settings, "Hint",  G_CALLBACK(hint_cb));
    add_button(settings, "Check", G_CALLBACK(check_cb));
    app.pencil_button = add_button(settings, "Pencil", G_CALLBACK(pencil_mode_cb));

    app.board = gtk_drawing_area_new();
    gtk_widget_set_size_request(app.board, 860, 860);
    gtk_widget_add_events(app.board, GDK_BUTTON_PRESS_MASK);
    g_signal_connect(app.board, "expose-event", G_CALLBACK(board_expose), NULL);
    g_signal_connect(app.board, "button-press-event", G_CALLBACK(board_button), NULL);
    gtk_box_pack_start(GTK_BOX(root), app.board, TRUE, TRUE, 0);

    numbers = gtk_hbox_new(TRUE, 6);
    gtk_box_pack_start(GTK_BOX(root), numbers, FALSE, FALSE, 0);
    for (i = 1; i <= 9; i++) {
        char buf[4];
        g_snprintf(buf, sizeof(buf), "%d", i);
        app.number_buttons[i] = gtk_button_new_with_label(buf);
        gtk_widget_set_size_request(app.number_buttons[i], 74, 70);
        app_apply_high_contrast(app.number_buttons[i]);
        gtk_box_pack_start(GTK_BOX(numbers), app.number_buttons[i], TRUE, TRUE, 0);
        g_signal_connect(app.number_buttons[i], "clicked", G_CALLBACK(number_cb), GINT_TO_POINTER(i));
    }
    app.number_buttons[0] = gtk_button_new_with_label("Clear");
    gtk_widget_set_size_request(app.number_buttons[0], 120, 70);
    app_apply_high_contrast(app.number_buttons[0]);
    gtk_box_pack_start(GTK_BOX(numbers), app.number_buttons[0], TRUE, TRUE, 0);
    g_signal_connect(app.number_buttons[0], "clicked", G_CALLBACK(number_cb), GINT_TO_POINTER(0));

    new_game();
    gtk_widget_show_all(app.window);
    gtk_window_present(GTK_WINDOW(app.window));
    app_log("window shown");
    gtk_main();
    app_log("gtk main exited");
    return 0;
}
