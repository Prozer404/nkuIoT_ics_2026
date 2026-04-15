#include "nemu.h"
#include "monitor/watchpoint.h"
#include "monitor/expr.h"
#include <string.h>

#define NR_WP 32

static WP wp_pool[NR_WP];
static bool wp_used[NR_WP];
static WP *head = NULL;

void init_wp_pool() {
  for (int i = 0; i < NR_WP; i++) {
    wp_used[i] = false;
    wp_pool[i].NO = i;
    wp_pool[i].expr[0] = '\0';
    wp_pool[i].value = 0;
    wp_pool[i].next = NULL;
  }
  head = NULL;
}

WP* new_wp() {
  for (int i = 0; i < NR_WP; i++) {
    if (!wp_used[i]) {
      wp_used[i] = true;
      wp_pool[i].next = head;
      head = &wp_pool[i];
      return &wp_pool[i];
    }
  }
  return NULL; // full
}

void free_wp(int NO) {
  if (NO < 0 || NO >= NR_WP) {
    return;
  }
  if (!wp_used[NO]) return;

  // remove from list
  if (head == &wp_pool[NO]) {
    head = head->next;
  } else {
    WP *p = head;
    while (p && p->next != &wp_pool[NO]) p = p->next;
    if (p) p->next = wp_pool[NO].next;
  }

  wp_used[NO] = false;
}

WP* get_head_wp() {
  return head;
}

bool check_watchpoints() {
  bool changed = false;
  WP *wp = head;
  while (wp) {
    bool success = true;
    uint32_t new_val = expr(wp->expr, &success);
    if (!success) {
      // ignore invalid expressions during runtime
      wp = wp->next;
      continue;
    }
    if (new_val != wp->value) {
      printf("Watchpoint %d: %s changed from 0x%08x to 0x%08x\n",
             wp->NO, wp->expr, wp->value, new_val);
      wp->value = new_val;
      changed = true;
    }
    wp = wp->next;
  }
  return changed;
}
