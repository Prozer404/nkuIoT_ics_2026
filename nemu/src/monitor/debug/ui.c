#include "nemu.h"
#include "monitor/monitor.h"
#include "monitor/watchpoint.h"
#include "monitor/expr.h"
#include <stdlib.h>
#include <string.h>
#include <readline/readline.h>
#include <readline/history.h>

void cpu_exec(uint64_t n);

static void print_registers() {
  const char* reg_names_32[] = {"eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"};
  for (int i = 0; i < 8; i++) {
    printf("%s = 0x%08x\n", reg_names_32[i], reg_l(i));
  }
}

static void scan_memory(int n, uint32_t addr) {
  for (int i = 0; i < n; i++) {
    uint32_t val = vaddr_read(addr + i * 4, 4);
    printf("0x%08x: 0x%08x\n", addr + i * 4, val);
  }
}

static char *rl_gets(void) {
  static char *line_read = NULL;
  if (line_read != NULL) {
    free(line_read);
    line_read = NULL;
  }

  line_read = readline("(nemu) ");
  if (line_read != NULL && *line_read != '\0') {
    add_history(line_read);
  }
  return line_read;
}

void execute_cmd(char *cmdline) {
  if (cmdline == NULL) {
    return;
  }

  char *cmd = strtok(cmdline, " ");
  if (cmd == NULL) {
    return;
  }
  char *args = strtok(NULL, "");

  if (strcmp(cmd, "c") == 0) {
    cpu_exec(-1);
  } else if (strcmp(cmd, "q") == 0) {
    nemu_state.state = NEMU_QUIT;
  } else if (strcmp(cmd, "help") == 0) {
    printf("Commands:\n");
    printf("  help       - Print this message\n");
    printf("  c          - Continue execution\n");
    printf("  q          - Quit NEMU\n");
    printf("  si [N]     - Step N instructions (default 1)\n");
    printf("  info r     - Print registers\n");
    printf("  info w     - Print watchpoints\n");
    printf("  p EXPR     - Evaluate expression\n");
    printf("  x N EXPR   - Examine memory\n");
    printf("  w EXPR     - Set watchpoint\n");
    printf("  d N        - Delete watchpoint N\n");
  } else if (strcmp(cmd, "si") == 0) {
    int n = 1;
    if (args != NULL) {
      n = atoi(args);
      if (n <= 0) {
        n = 1;
      }
    }
    cpu_exec(n);
  } else if (strcmp(cmd, "info") == 0) {
    if (args == NULL) {
      printf("Missing subcommand for info\n");
      return;
    }
    if (strcmp(args, "r") == 0) {
      print_registers();
    } else if (strcmp(args, "w") == 0) {
      WP *wp = get_head_wp();
      if (wp == NULL) {
        printf("No watchpoints\n");
      } else {
        while (wp) {
          printf("Watchpoint %d: %s = 0x%08x\n", wp->NO, wp->expr, wp->value);
          wp = wp->next;
        }
      }
    } else {
      printf("Unknown info subcommand: %s\n", args);
    }
  } else if (strcmp(cmd, "p") == 0) {
    if (args == NULL) {
      printf("Missing expression for p\n");
      return;
    }
    bool success = true;
    uint32_t result = expr(args, &success);
    if (success) {
      printf("0x%08x (%u)\n", result, result);
    } else {
      printf("Invalid expression: %s\n", args);
    }
  } else if (strcmp(cmd, "x") == 0) {
    if (args == NULL) {
      printf("Usage: x N EXPR\n");
      return;
    }

    char *n_str = strtok(args, " ");
    char *expr_str = strtok(NULL, "");
    if (n_str == NULL || expr_str == NULL) {
      printf("Usage: x N EXPR\n");
      return;
    }

    int n = atoi(n_str);
    if (n <= 0) {
      printf("N should be a positive integer\n");
      return;
    }

    bool success = true;
    uint32_t addr = expr(expr_str, &success);
    if (!success) {
      printf("Invalid address expression: %s\n", expr_str);
      return;
    }
    scan_memory(n, addr);
  } else if (strcmp(cmd, "w") == 0) {
    if (args == NULL) {
      printf("Missing expression for w\n");
      return;
    }
    WP *wp = new_wp();
    if (wp == NULL) {
      printf("No free watchpoint available\n");
      return;
    }
    strncpy(wp->expr, args, sizeof(wp->expr) - 1);
    wp->expr[sizeof(wp->expr) - 1] = '\0';
    bool success = true;
    wp->value = expr(wp->expr, &success);
    if (!success) {
      free_wp(wp);
      printf("Invalid expression: %s\n", wp->expr);
      return;
    }
    printf("Watchpoint %d set on %s\n", wp->NO, wp->expr);
  } else if (strcmp(cmd, "d") == 0) {
    if (args == NULL) {
      printf("Missing watchpoint number for d\n");
      return;
    }
    int no = atoi(args);
    if (no < 0) {
      printf("Invalid watchpoint number: %s\n", args);
      return;
    }
    WP *wp = get_head_wp();
    while (wp != NULL && wp->NO != no) {
      wp = wp->next;
    }
    if (wp == NULL) {
      printf("Watchpoint %d not found\n", no);
      return;
    }
    free_wp(wp);
    printf("Watchpoint %d deleted\n", no);
  } else {
    printf("Unknown command '%s'. Type 'help' for a list of commands.\n", cmd);
  }
}

void ui_mainloop(int is_batch_mode) {
  if (is_batch_mode) {
    cpu_exec(-1);
    return;
  }

  while (nemu_state.state != NEMU_QUIT) {
    char *line = rl_gets();
    if (line == NULL) {
      nemu_state.state = NEMU_QUIT;
      break;
    }
    execute_cmd(line);
  }
}
