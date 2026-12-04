#pragma once

#include <stdint.h>

#if defined(_WIN32)
#define PAC_CALL __cdecl
#else
#define PAC_CALL
#endif

#ifdef __cplusplus
extern "C" {
#endif

void PAC_CALL pac_init(int32_t seed);
void PAC_CALL pac_reset(int32_t seed);
int32_t PAC_CALL pac_input_direction(int32_t direction);
void PAC_CALL pac_tick(float deltaSeconds);

int32_t PAC_CALL pac_entity_count(void);
const float* PAC_CALL pac_positions_ptr(void);
const int32_t* PAC_CALL pac_colors_ptr(void);
const uint8_t* PAC_CALL pac_flags_ptr(void);

int32_t PAC_CALL pac_grid_width(void);
int32_t PAC_CALL pac_grid_height(void);
int32_t PAC_CALL pac_score(void);
int32_t PAC_CALL pac_lives(void);
int32_t PAC_CALL pac_dots_left(void);
int32_t PAC_CALL pac_alive(void);
int32_t PAC_CALL pac_won(void);

int32_t PAC_CALL pac_skill_mask(void);
int32_t PAC_CALL pac_cross_wall_charges(void);
float PAC_CALL pac_unbeatable_remaining(void);
int32_t PAC_CALL pac_skill_tree_count(void);
int32_t PAC_CALL pac_skill_tree_depth(void);
int32_t PAC_CALL pac_skill_tree_leaf_count(void);

void PAC_CALL pac_lb_init_default(void);
int32_t PAC_CALL pac_lb_add(const char* name, int32_t score);
int32_t PAC_CALL pac_lb_count(void);
const char* PAC_CALL pac_lb_name(int32_t index);
int32_t PAC_CALL pac_lb_score(int32_t index);

#ifdef __cplusplus
}
#endif
