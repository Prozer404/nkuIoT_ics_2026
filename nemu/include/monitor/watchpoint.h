#ifndef __WATCHPOINT_H__
#define __WATCHPOINT_H__
#include "common.h"

typedef struct watchpoint {
  int NO;
  char expr[32];        // 监视的表达式
  uint32_t value;       // 表达式的当前值
  struct watchpoint *next;
} WP;

void init_wp_pool();
WP* new_wp();
void free_wp(int NO);
WP* get_head_wp();
bool check_watchpoints();

#endif
