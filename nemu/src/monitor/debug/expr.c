#include "nemu.h"
#include "cpu/reg.h"
#include <sys/types.h>
#include <regex.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

enum {
  TK_NOTYPE = 256, TK_EQ, TK_NEQ, TK_AND, TK_OR,
  TK_NUM, TK_HEX, TK_REG, TK_NEG, TK_DEREF
};

static struct rule {
  char *regex;
  int token_type;
} rules[] = {
  {" +", TK_NOTYPE},                    // spaces
  {"==", TK_EQ},                        // equal
  {"!=", TK_NEQ},                       // not equal
  {"&&", TK_AND},                       // logical and
  {"\\|\\|", TK_OR},                    // logical or
  {"\\+", '+'},                         // plus
  {"-", '-'},                           // minus
  {"\\*", '*'},                         // multiply / deref
  {"/", '/'},                           // divide
  {"\\(", '('},                         // left parenthesis
  {"\\)", ')'},                         // right parenthesis
  {"\\$[a-zA-Z_][a-zA-Z0-9_]*", TK_REG}, // register like $eax
  {"0[xX][0-9a-fA-F]+", TK_HEX},         // hex number
  {"[0-9]+", TK_NUM}                     // decimal number
};

#define NR_REGEX (sizeof(rules) / sizeof(rules[0]))

static regex_t re[NR_REGEX];

typedef struct token {
  int type;
  char str[32];
} Token;

static Token tokens[64];
static int nr_token;

static bool is_binary_op(int type) {
  return type == '+' || type == '-' || type == '*' || type == '/' ||
         type == TK_EQ || type == TK_NEQ || type == TK_AND || type == TK_OR;
}

static bool is_value_token(int type) {
  return type == TK_NUM || type == TK_HEX || type == TK_REG || type == ')';
}

void init_regex() {
  int i;
  char error_msg[128];
  int ret;

  for (i = 0; i < NR_REGEX; i++) {
    ret = regcomp(&re[i], rules[i].regex, REG_EXTENDED);
    if (ret != 0) {
      regerror(ret, &re[i], error_msg, 128);
      panic("regex compilation failed: %s\n%s", error_msg, rules[i].regex);
    }
  }
}

static bool make_token(char *e) {
  int position = 0;
  int i;
  regmatch_t pmatch;

  nr_token = 0;

  while (e[position] != '\0') {
    /* Try all rules one by one. */
    for (i = 0; i < NR_REGEX; i++) {
      if (regexec(&re[i], e + position, 1, &pmatch, 0) == 0 && pmatch.rm_so == 0) {
        char *substr_start = e + position;
        int substr_len = pmatch.rm_eo;

        Log("match rules[%d] = \"%s\" at position %d with len %d: %.*s",
            i, rules[i].regex, position, substr_len, substr_len, substr_start);
        position += substr_len;

        /* Record the token in the array `tokens'. */
        if (rules[i].token_type != TK_NOTYPE) {
          if (nr_token >= (int)(sizeof(tokens) / sizeof(tokens[0]))) {
            printf("Expression is too long\n");
            return false;
          }
          if (substr_len >= (int)sizeof(tokens[nr_token].str)) {
            printf("Token is too long: %.*s\n", substr_len, substr_start);
            return false;
          }
          tokens[nr_token].type = rules[i].token_type;
          strncpy(tokens[nr_token].str, substr_start, substr_len);
          tokens[nr_token].str[substr_len] = '\0';

          nr_token++;
        }

        break;
      }
    }

    if (i == NR_REGEX) {
      printf("no match at position %d\n%s\n%*.s^\n", position, e, position, "");
      return false;
    }
  }

  for (i = 0; i < nr_token; i++) {
    if (tokens[i].type == '*') {
      if (i == 0 || (!is_value_token(tokens[i - 1].type))) {
        tokens[i].type = TK_DEREF;
      }
    } else if (tokens[i].type == '-') {
      if (i == 0 || (!is_value_token(tokens[i - 1].type))) {
        tokens[i].type = TK_NEG;
      }
    }
  }

  return true;
}

// 检查括号匹配
static bool check_parentheses(int p, int q) {
  if (tokens[p].type != '(' || tokens[q].type != ')') return false;
  
  int count = 0;
  for (int i = p; i <= q; i++) {
    if (tokens[i].type == '(') count++;
    else if (tokens[i].type == ')') count--;
    if (count == 0 && i < q) return false;
  }
  
  return (count == 0);
}

static int precedence(int type) {
  switch (type) {
    case TK_OR: return 1;
    case TK_AND: return 2;
    case TK_EQ:
    case TK_NEQ: return 3;
    case '+':
    case '-': return 4;
    case '*':
    case '/': return 5;
    case TK_NEG:
    case TK_DEREF: return 6;
    default: return 100;
  }
}

// 找主运算符: 优先级最低且最右侧(保证左结合)
static int find_main_op(int p, int q) {
  int count = 0;
  int main_op = -1;
  int min_prio = 100;

  for (int i = p; i <= q; i++) {
    int type = tokens[i].type;
    if (type == '(') {
      count++;
      continue;
    }
    if (type == ')') {
      count--;
      if (count < 0) {
        return -1;
      }
      continue;
    }
    if (count != 0) {
      continue;
    }
    if (!is_binary_op(type)) {
      continue;
    }

    int prio = precedence(type);
    if (prio <= min_prio) {
      min_prio = prio;
      main_op = i;
    }
  }

  return main_op;
}

// 获取寄存器值
static uint32_t get_reg_value(const char *reg_name, bool *success) {
  const char *reg_names_32[] = {"eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"};
  const char *reg_names_16[] = {"ax", "cx", "dx", "bx", "sp", "bp", "si", "di"};
  const char *reg_names_8[] = {"al", "cl", "dl", "bl", "ah", "ch", "dh", "bh"};

  for (int i = 0; i < 8; i++) {
    if (strcmp(reg_name, reg_names_32[i]) == 0) {
      *success = true;
      return reg_l(i);
    }
  }

  for (int i = 0; i < 8; i++) {
    if (strcmp(reg_name, reg_names_16[i]) == 0) {
      *success = true;
      return reg_w(i);
    }
  }

  for (int i = 0; i < 8; i++) {
    if (strcmp(reg_name, reg_names_8[i]) == 0) {
      *success = true;
      return reg_b(i);
    }
  }

  *success = false;
  return 0;
}

static uint32_t eval(int p, int q, bool *success) {
  if (p > q) {
    *success = false;
    return 0;
  }

  if (p == q) {
    if (tokens[p].type == TK_NUM) {
      return strtoul(tokens[p].str, NULL, 10);
    } else if (tokens[p].type == TK_HEX) {
      return strtoul(tokens[p].str, NULL, 16);
    } else if (tokens[p].type == TK_REG) {
      return get_reg_value(tokens[p].str + 1, success);
    }
    *success = false;
    return 0;
  }

  if (check_parentheses(p, q)) {
    return eval(p + 1, q - 1, success);
  }

  if (tokens[p].type == TK_NEG || tokens[p].type == TK_DEREF) {
    uint32_t rhs = eval(p + 1, q, success);
    if (!*success) {
      return 0;
    }
    if (tokens[p].type == TK_NEG) {
      return (uint32_t)(-(int32_t)rhs);
    } else {
      return vaddr_read(rhs, 4);
    }
  }

  int op = find_main_op(p, q);
  if (op < 0) {
    *success = false;
    return 0;
  }

  uint32_t val1 = eval(p, op - 1, success);
  if (!*success) {
    return 0;
  }

  uint32_t val2 = eval(op + 1, q, success);
  if (!*success) {
    return 0;
  }

  switch (tokens[op].type) {
    case '+': return val1 + val2;
    case '-': return val1 - val2;
    case '*': return val1 * val2;
    case '/': 
      if (val2 == 0) {
        *success = false;
        return 0;
      }
      return val1 / val2;
    case TK_EQ: return (val1 == val2) ? 1 : 0;
    case TK_NEQ: return (val1 != val2) ? 1 : 0;
    case TK_AND: return (val1 && val2) ? 1 : 0;
    case TK_OR: return (val1 || val2) ? 1 : 0;
    default:
      *success = false;
      return 0;
  }
}

uint32_t expr(char *e, bool *success) {
  *success = true;
  if (!make_token(e)) {
    *success = false;
    return 0;
  }
  
  if (nr_token == 0) {
    *success = false;
    return 0;
  }

  return eval(0, nr_token - 1, success);
}
