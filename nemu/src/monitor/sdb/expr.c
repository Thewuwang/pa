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
#include <memory/vaddr.h>  
/* We use the POSIX regex functions to process regular expressions.
 * Type 'man regex' for more information about POSIX regex functions.
 */
#include <regex.h>

enum {
    TK_NOTYPE = 256,
    TK_EQ,
    TK_NEQ,        // 新增：不等于
    TK_AND,        // 新增：逻辑与
    TK_NUM,
    TK_HEX_NUM,    // 新增：十六进制数
    TK_REG,        // 新增：寄存器
    TK_DEREF,      // 新增：指针解引用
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
    {" +", TK_NOTYPE},        // spaces
    {"\\+", TK_PLUS},         // plus
    {"-", TK_MINUS},          // subtract
    {"\\*", TK_MUL},          // multiply 
    {"/", TK_DIV},            // divide
    {"\\(", TK_LPAREN},       // left parenthesis
    {"\\)", TK_RPAREN},       // right parenthesis
    {"==", TK_EQ},            // equal
    {"!=", TK_NEQ},           // not equal 
    {"&&", TK_AND},           // logical and 
    {"0x[0-9a-fA-F]+", TK_HEX_NUM}, // hexadecimal number 
    {"\\$[a-zA-Z0-9_]+", TK_REG},   // register 
    {"[0-9]+", TK_NUM}        // decimal number
};

#define NR_REGEX ARRLEN(rules)

static bool check_parentheses(int p, int q, bool *success);
static bool validate_parentheses();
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
        for (i = 0; i < NR_REGEX; i++) {
            if (regexec(&re[i], e + position, 1, &pmatch, 0) == 0 && pmatch.rm_so == 0) {
                char *substr_start = e + position;
                int substr_len = pmatch.rm_eo;

                Log("match rules[%d] = \"%s\" at position %d with len %d: %.*s",
                    i, rules[i].regex, position, substr_len, substr_len, substr_start);

                position += substr_len;

                switch (rules[i].token_type) {
                    case TK_NOTYPE:
                        break;
                    default:
                        if (nr_token < 32) {
                            tokens[nr_token].type = rules[i].token_type;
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
    
    // 识别指针解引用：将某些*标记为DEREF
    for (int i = 0; i < nr_token; i++) {
        if (tokens[i].type == '*' && 
            (i == 0 || 
             tokens[i-1].type == TK_PLUS || tokens[i-1].type == TK_MINUS ||
             tokens[i-1].type == TK_MUL || tokens[i-1].type == TK_DIV ||
             tokens[i-1].type == TK_EQ || tokens[i-1].type == TK_NEQ ||
             tokens[i-1].type == TK_AND || tokens[i-1].type == TK_LPAREN ||
             tokens[i-1].type == TK_DEREF)) {
            tokens[i].type = TK_DEREF;
        }
    }
    
    return true;
}

 int find_main_op(int p, int q, bool *success) {
    int main_op_pos = -1;
    int min_priority = 100;
    int bracket_count = 0;
    
    // 运算符优先级（数值越小优先级越低）
    // && : 0
    // ==, != : 1  
    // +, - : 2
    // *, / : 3
    // 单目运算符: 4 (在eval中单独处理)
    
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
        
        if (bracket_count > 0) {
            continue;
        }
        
        int current_priority = 100;
        
        switch (tokens[i].type) {
            case TK_AND:
                current_priority = 0;
                break;
            case TK_EQ:
            case TK_NEQ:
                current_priority = 1;
                break;
            case TK_PLUS:
            case TK_MINUS:
                current_priority = 2;
                break;
            case TK_MUL:
            case TK_DIV:
                current_priority = 3;
                break;
            default:
                continue;
        }
        
        if (current_priority <= min_priority) {
            min_priority = current_priority;
            main_op_pos = i;
        }
    }
    
    return main_op_pos;
}

static word_t eval(int p, int q, bool *success) {
    if (p > q) {
        *success = false;
        return 0;
    }
    else if (p == q) {
        // 单个token：数字、十六进制数或寄存器
        switch (tokens[p].type) {
            case TK_NUM:
                return atoi(tokens[p].str);
            case TK_HEX_NUM:
                return strtol(tokens[p].str, NULL, 16);
            case TK_REG:
                // 调用ISA相关的寄存器查询函数
                return isa_reg_str2val(tokens[p].str + 1, success); // 去掉$前缀
            default:
                *success = false;
                return 0;
        }
    }
    else if (check_parentheses(p, q, success)) {
        if (!*success) return 0;
        return eval(p + 1, q - 1, success);
    }
    else {
        // 检查是否为单目运算符（解引用或负号）
        if (tokens[p].type == TK_DEREF || 
            (tokens[p].type == TK_MINUS && 
             (p == 0 || tokens[p-1].type == TK_PLUS || tokens[p-1].type == TK_MINUS ||
              tokens[p-1].type == TK_MUL || tokens[p-1].type == TK_DIV ||
              tokens[p-1].type == TK_EQ || tokens[p-1].type == TK_NEQ ||
              tokens[p-1].type == TK_AND || tokens[p-1].type == TK_LPAREN))) {
            
            // 单目运算符：解引用或负号
            word_t val = eval(p + 1, q, success);
            if (!*success) return 0;
            
            if (tokens[p].type == TK_DEREF) {
                // 指针解引用：从内存中读取uint32_t
                return vaddr_read(val, 4);
            } else {
                // 负号
                return -val;
            }
        }
        
        // 寻找主运算符（二元运算符）
        int op_pos = find_main_op(p, q, success);
        if (!*success || op_pos == -1) {
            *success = false;
            return 0;
        }
        
        word_t left_val = eval(p, op_pos - 1, success);
        if (!*success) return 0;
        
        word_t right_val = eval(op_pos + 1, q, success);
        if (!*success) return 0;
        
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
            case TK_NEQ:
                return (left_val != right_val) ? 1 : 0;
            case TK_AND:
                return (left_val && right_val) ? 1 : 0;
            default:
                printf("Error: Unknown operator at position %d\n", op_pos);
                *success = false;
                return 0;
        }
    }
}
word_t expr(char *e, bool *success) {
    *success = true;
    
    if (!make_token(e)) {
        *success = false;
        return 0;
    }
    
    if (nr_token == 0) {
        *success = false;
        return 0;
    }
    
    // 验证括号匹配
    if (!validate_parentheses()) {
        *success = false;
        return 0;
    }
    
    return eval(0, nr_token - 1, success);
}

// 辅助函数：验证括号匹配
static bool validate_parentheses() {
    int count = 0;
    for (int i = 0; i < nr_token; i++) {
        if (tokens[i].type == TK_LPAREN) {
            count++;
        } else if (tokens[i].type == TK_RPAREN) {
            count--;
            if (count < 0) {
                return false;
            }
        }
    }
    return count == 0;
}

static bool check_parentheses(int p, int q, bool *success) {
    if (tokens[p].type != TK_LPAREN || tokens[q].type != TK_RPAREN) {
        return false;
    }
    
    int count = 0;
    for (int i = p; i <= q; i++) {
        if (tokens[i].type == TK_LPAREN) {
            count++;
        } else if (tokens[i].type == TK_RPAREN) {
            count--;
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