/***************************************************************************************
* Copyright (c) 2014-2024 Zihao Yu, Nanjing University
*
* NEMU is licensed under Mulan PSL v2.
* You can use this software according to the terms and conditions of the Mulan PSL v2.
* You may obtain a copy of Mulan PSL v2 at:
*          http://license.coscl.org.cn/MulanPSL2
*
* THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
* EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
* MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
*
* See the Mulan PSL v2 for more details.
***************************************************************************************/

#include <isa.h>

/* We use the POSIX regex functions to process regular expressions.
 * Type 'man regex' for more information about POSIX regex functions.
 */
#include <regex.h>

enum {
    TK_NOTYPE = 256,
    TK_EQ,
    TK_NUM,
    TK_PLUS = '+',
    TK_MINUS = '-',
    TK_MUL = '*',
    TK_DIV = '/',
    TK_LPAREN = '(',
    TK_RPAREN = ')'
};

static struct rule {
    const char *regex;
    int token_type;
} rules[] = {
    {" +", TK_NOTYPE},    // spaces
    {"\\+", TK_PLUS},     // plus
    {"-", TK_MINUS},      // subtract
    {"\\*", TK_MUL},      // multiply
    {"/", TK_DIV},        // divide
    {"\\(", TK_LPAREN},   // left parenthesis
    {"\\)", TK_RPAREN},   // right parenthesis
    {"==", TK_EQ},        // equal
    {"[0-9]+", TK_NUM}    // number
};

#define NR_REGEX ARRLEN(rules)

static regex_t re[NR_REGEX] = {};

/* Rules are used for many times.
 * Therefore we compile them only once before any usage.
 */
void init_regex() {
  int i;
  char error_msg[128];
  int ret;

  for (i = 0; i < NR_REGEX; i ++) {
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

static Token tokens[32] __attribute__((used)) = {};
static int nr_token __attribute__((used))  = 0;

static bool make_token(char *e) {
  int position = 0;
  int i;
  regmatch_t pmatch;

  nr_token = 0;

  while (e[position] != '\0') {
    /* Try all rules one by one. */
    for (i = 0; i < NR_REGEX; i ++) {
      if (regexec(&re[i], e + position, 1, &pmatch, 0) == 0 && pmatch.rm_so == 0) {
        char *substr_start = e + position;
        int substr_len = pmatch.rm_eo;

        Log("match rules[%d] = \"%s\" at position %d with len %d: %.*s",
            i, rules[i].regex, position, substr_len, substr_len, substr_start);

        position += substr_len;

        /* TODO: Now a new token is recognized with rules[i]. Add codes
         * to record the token in the array `tokens'. For certain types
         * of tokens, some extra actions should be performed.
         */

        switch (rules[i].token_type) {
          case TK_NOTYPE:
            // 对于无类型token（如空白符），不存入token数组，只推进位置
            break;
            
          default:
            // 对于其他类型的token，存入token数组
            if (nr_token < 32) {
              tokens[nr_token].type = rules[i].token_type;
              // 复制token字符串内容
              int copy_len = substr_len < 31 ? substr_len : 31;
              strncpy(tokens[nr_token].str, substr_start, copy_len);
              tokens[nr_token].str[copy_len] = '\0';
              nr_token++;
        }
           break;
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


 bool check_parentheses(int p, int q, bool *success) {
    if (tokens[p].type != TK_LPAREN || tokens[q].type != TK_RPAREN) {
        return false;
    }
    
    int count = 0;
    for (int i = p; i <= q; i++) {
        if (tokens[i].type == TK_LPAREN) {
            count++;
        } else if (tokens[i].type == TK_RPAREN) {
            count--;
            // 如果在到达q之前括号已经匹配完毕，说明不是被一对括号包围
            if (count == 0 && i < q) {
                return false;
            }
            if (count < 0) {
                *success = false;
                return false;
            }
        }
    }
    
    return count == 0;
}

 int find_main_op(int p, int q, bool *success) {
    int main_op_pos = -1;
    int min_priority = 100; // 初始化为一个很大的数
    int bracket_count = 0;
    
    // 从右向左扫描，找到优先级最低的运算符
    for (int i = q; i >= p; i--) {
        if (tokens[i].type == TK_RPAREN) {
            bracket_count++;
        } else if (tokens[i].type == TK_LPAREN) {
            bracket_count--;
            if (bracket_count < 0) {
                *success = false;
                return -1;
            }
        }
        
        // 跳过括号内的运算符
        if (bracket_count > 0) {
            continue;
        }
        
        // 检查当前token是否为运算符
        int current_priority = 100; // 默认优先级（很高）
        
        switch (tokens[i].type) {
            case TK_PLUS:
            case TK_MINUS:
                current_priority = 1; // 加减法优先级最低
                break;
            case TK_MUL:
            case TK_DIV:
                current_priority = 2; // 乘除法优先级中等
                break;
            case TK_EQ:
                current_priority = 0; // 相等判断优先级最低
                break;
            default:
                continue; // 不是运算符，继续扫描
        }
        
        // 如果找到优先级更低或相同但更靠右的运算符，更新主运算符
        if (current_priority <= min_priority) {
            min_priority = current_priority;
            main_op_pos = i;
        }
    }
    
    return main_op_pos;
}

static word_t eval(int p, int q, bool *success) {
    if (p > q) {
        // 空表达式
        *success = false;
        return 0;
    }
    else if (p == q) {
        // 单个token，应该是数字
        if (tokens[p].type == TK_NUM) {
            return atoi(tokens[p].str);
        } else {
            *success = false;
            return 0;
        }
    }
    else if (check_parentheses(p, q, success)) {
        // 表达式被括号包围，去掉括号递归求值
        if (!*success) return 0;
        return eval(p + 1, q - 1, success);
    }
    else {
        // 寻找主运算符
        int op_pos = find_main_op(p, q, success);
        if (!*success || op_pos == -1) {
            *success = false;
            return 0;
        }
        
        // 递归求值左右子表达式
        word_t left_val = eval(p, op_pos - 1, success);
        if (!*success) return 0;
        
        word_t right_val = eval(op_pos + 1, q, success);
        if (!*success) return 0;
        
        // 根据主运算符进行计算
        switch (tokens[op_pos].type) {
            case TK_PLUS:
                return left_val + right_val;
            case TK_MINUS:
                return left_val - right_val;
            case TK_MUL:
                return left_val * right_val;
            case TK_DIV:
                if (right_val == 0) {
                    printf("Error: Division by zero\n");
                    *success = false;
                    return 0;
                }
                return left_val / right_val;
            case TK_EQ:
                return (left_val == right_val) ? 1 : 0;
            default:
                printf("Error: Unknown operator at position %d\n", op_pos);
                *success = false;
                return 0;
        }
    }
}
word_t expr(char *e, bool *success) {
    // 重置成功标志
    *success = true;
    
    // 进行词法分析（假设make_token函数已正确实现）
    if (!make_token(e)) {
        *success = false;
        return 0;
    }
    printf("1");
    // 如果没有任何token
    if (nr_token == 0) {
        *success = false;
        return 0;
    }
    printf("2");
    // 进行递归求值
    return eval(0, nr_token - 1, success);
}