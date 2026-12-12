#include "test.h"

int tests_run = 0;
int tests_failed = 0;

void test_bag_contains_all_seven_minos(void);
void test_board_has_buffer_rows(void);
void test_clear_lines_only_below_buffer(void);
void test_death_on_buffer_lock(void);
void test_no_death_below_buffer(void);
void test_reset_game_clears_board(void);
void test_move_left_blocked_at_wall(void);
void test_free_rotation_then_move_is_not_a_spin(void);
void test_wall_kick_rotation_lock_is_a_spin(void);
void test_rotate_then_hard_drop_is_a_spin(void);
void test_spin_combines_with_clear_text(void);
void test_perfect_clear_detected(void);
void test_no_perfect_clear_when_blocks_remain(void);
void test_parse_bot_response(void);
void test_buffer_tint_not_duplicated_after_clear(void);
void test_stats_tracking(void);
void test_vs_ai_setup_creates_bot_board_right_of_player_with_room_for_stats(void);
void test_heuristic_bot_places_a_piece(void);
void test_heuristic_bot_takes_line_clear(void);
void test_heuristic_bot_creates_no_holes_on_empty_board(void);
void test_heuristic_bot_plays_every_piece_type(void);
void test_tspin_clear_sends_double_lines(void);
void test_normal_clear_sends_single_lines(void);
void test_bot_weights_defaults(void);
void test_heuristic_bot_with_lookahead_two(void);
void test_heuristic_bot_lookahead_bounds(void);

void test_settings_round_trip(void);
void test_missing_file_falls_back_to_defaults(void);
void test_corrupt_file_falls_back_to_defaults(void);

void test_settings_menu_covers_all_sections(void);

int main(void) {
    RUN_TEST(test_bag_contains_all_seven_minos);
    RUN_TEST(test_board_has_buffer_rows);
    RUN_TEST(test_clear_lines_only_below_buffer);
    RUN_TEST(test_death_on_buffer_lock);
    RUN_TEST(test_no_death_below_buffer);
    RUN_TEST(test_reset_game_clears_board);
    RUN_TEST(test_move_left_blocked_at_wall);
    RUN_TEST(test_free_rotation_then_move_is_not_a_spin);
    RUN_TEST(test_wall_kick_rotation_lock_is_a_spin);
    RUN_TEST(test_rotate_then_hard_drop_is_a_spin);
    RUN_TEST(test_spin_combines_with_clear_text);
    RUN_TEST(test_perfect_clear_detected);
    RUN_TEST(test_no_perfect_clear_when_blocks_remain);
    RUN_TEST(test_parse_bot_response);
    RUN_TEST(test_buffer_tint_not_duplicated_after_clear);
    RUN_TEST(test_stats_tracking);
    RUN_TEST(test_vs_ai_setup_creates_bot_board_right_of_player_with_room_for_stats);
    RUN_TEST(test_heuristic_bot_places_a_piece);
    RUN_TEST(test_heuristic_bot_takes_line_clear);
    RUN_TEST(test_heuristic_bot_creates_no_holes_on_empty_board);
    RUN_TEST(test_heuristic_bot_plays_every_piece_type);
    RUN_TEST(test_tspin_clear_sends_double_lines);
    RUN_TEST(test_normal_clear_sends_single_lines);
    RUN_TEST(test_bot_weights_defaults);
    RUN_TEST(test_heuristic_bot_with_lookahead_two);
    RUN_TEST(test_heuristic_bot_lookahead_bounds);

    RUN_TEST(test_settings_round_trip);
    RUN_TEST(test_missing_file_falls_back_to_defaults);
    RUN_TEST(test_corrupt_file_falls_back_to_defaults);

    RUN_TEST(test_settings_menu_covers_all_sections);

    TEST_SUMMARY();
}
