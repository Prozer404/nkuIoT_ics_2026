#include "nemu.h"
#include "monitor/watchpoint.h"
#include "monitor/expr.h"
#include <string.h>
#include <assert.h>

#define NR_WP 32

static WP wp_pool[NR_WP];
static WP *head = NULL;
static WP *free_ = NULL;

void init_wp_pool() {
  for (int i = 0; i < NR_WP; i++) {
    wp_pool[i].NO = i;
    wp_pool[i].expr[0] = '\0';
    wp_pool[i].value = 0;
    wp_pool[i].next = (i == NR_WP - 1) ? NULL : &wp_pool[i + 1];
  }
  head = NULL;
  free_ = &wp_pool[0];
}

WP* new_wp() {
  if (free_ == NULL) {
    assert(0);
  }

  WP *wp = free_;
  free_ = free_->next;

  wp->next = head;
  head = wp;
  wp->expr[0] = '\0';
  wp->value = 0;

  return wp;
}

void free_wp(WP *wp) {
  if (wp == NULL) {
    return;
  }

  if (head == wp) {
    head = head->next;
  } else {
    WP *p = head;
    while (p != NULL && p->next != wp) {
      p = p->next;
    }
    if (p == NULL) {
      return;
    }
    p->next = wp->next;
  }

  wp->expr[0] = '\0';
  wp->value = 0;
  wp->next = free_;
  free_ = wp;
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
