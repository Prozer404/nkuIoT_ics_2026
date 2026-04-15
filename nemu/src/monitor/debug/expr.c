#include "nemu.h"
#include "cpu/reg.h"
#include <sys/types.h>
#include <regex.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

enum {
  TK_NOTYPE = 256, TK_EQ, TK_NEQ, TK_NUM, TK_REG,
  TK_AND, TK_OR
};

static struct rule {
  char *regex;
  int token_type;
} rules[] = {
  {" +", TK_NOTYPE},              // spaces
  {"\\+", '+'},                   // plus
  {"-", '-'},                     // minus
  {"\\*", '*'},                   // multiply
  {"/", '/'},                     // divide
  {"\\(", '('},                   // left parenthesis
  {"\\)", ')'},                   // right parenthesis
  {"==", TK_EQ},                  // equal
  {"!=", TK_NEQ},                 // not equal
  {"&&", TK_AND},                 // logical and
  {"\\|\\|", TK_OR},              // logical or
  {"\\$[a-zA-Z_][a-zA-Z0-9_]*", TK_REG}, // register like $eax
  {"0x[0-9a-fA-F]+", TK_NUM},     // hex number
  {"[0-9]+", TK_NUM}              // decimal number
};

#define NR_REGEX (sizeof(rules) / sizeof(rules[0]))

static regex_t re[NR_REGEX];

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

typedef struct token {
  int type;
  char str[32];
} Token;

Token tokens[32];
int nr_token;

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

// 找到主导运算符（考虑优先级）
static int find_dominant_op(int p, int q) {
  if (p > q) return -1;
  
  int count = 0;
  int op = -1;
  
  // 从右到左扫描，找到最低优先级的运算符
  for (int i = q; i >= p; i--) {
    if (tokens[i].type == ')') count++;
    else if (tokens[i].type == '(') count--;
    else if (count == 0) {
      if (tokens[i].type == TK_OR) return i;
      else if (tokens[i].type == TK_AND && op == -1) op = i;
      else if ((tokens[i].type == TK_EQ || tokens[i].type == TK_NEQ) && op == -1) op = i;
      else if ((tokens[i].type == '+' || tokens[i].type == '-') && op == -1) op = i;
      else if ((tokens[i].type == '*' || tokens[i].type == '/') && op == -1) op = i;
    }
  }
  
  return op;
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

// 递归求值
static uint32_t eval(int p, int q, bool *success) {
  if (p > q) {
    *success = false;
    return 0;
  }
  
  // 单个token
  if (p == q) {
    if (tokens[p].type == TK_NUM) {
      if (tokens[p].str[0] == '0' && tokens[p].str[1] == 'x') {
        return strtoul(tokens[p].str, NULL, 16);
      } else {
        return atoi(tokens[p].str);
      }
    } else if (tokens[p].type == TK_REG) {
      return get_reg_value(tokens[p].str + 1, success);
    } else {
      *success = false;
      return 0;
    }
  }
  
  // 括号包围
  if (check_parentheses(p, q)) {
    return eval(p + 1, q - 1, success);
  }
  
  // 找主导运算符
  int op = find_dominant_op(p, q);
  
  if (op == -1) {
    *success = false;
    return 0;
  }
  
  uint32_t val1 = eval(p, op - 1, success);
  if (!*success) return 0;
  
  uint32_t val2 = eval(op + 1, q, success);
  if (!*success) return 0;
  
  // 执行运算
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
