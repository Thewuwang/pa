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
#include <cpu/cpu.h>
#include <readline/readline.h>
#include <readline/history.h>
#include "sdb.h"
#include "memory/vaddr.h" 
#include "watchpoint.h"

static int is_batch_mode = false;

void init_regex();
void init_wp_pool();

/* We use the `readline' library to provide more flexibility to read from stdin. */
static char* rl_gets() {
  static char *line_read = NULL;

  if (line_read) {
    free(line_read);
    line_read = NULL;
  }

  line_read = readline("(nemu) ");

  if (line_read && *line_read) {
    add_history(line_read);
  }

  return line_read;
}

static int cmd_c(char *args) {
  cpu_exec(-1);
  return 0;
}


static int cmd_q(char *args) {
  return -1;
}

static int cmd_help(char *args);

static int cmd_si(char *args);

static int cmd_info(char *args);

static int cmd_x(char *args);

static int cmd_p(char *args);

static int cmd_d(char *args);

static int cmd_w(char *args);

void sdb_watchpoint_display();

void delete_watchpoint(int no);

void create_watchpoint(char* args);

static struct {
  const char *name;
  const char *description;
  int (*handler) (char *);
} cmd_table [] = {
  { "help", "Display information about all supported commands", cmd_help },
  { "c", "Continue the execution of the program", cmd_c },
  { "q", "Exit NEMU", cmd_q },
  { "si", "Let the program execute N instructions step by step and then pause the execution, when N is not provided, the default is 1", cmd_si },
  { "info", "info r:Print register status.info w:Print watchpoint information", cmd_info },  
  { "x", "x N EXPR", cmd_x },
  { "p", "p EXPR", cmd_p },
  { "d", "d N", cmd_d },
  { "w", "w EXPR", cmd_w },
  /* TODO: Add more commands */

};

#define NR_CMD ARRLEN(cmd_table)

static int cmd_help(char *args) {
  /* extract the first argument */
  char *arg = strtok(NULL, " ");
  int i;

  if (arg == NULL) {
    /* no argument given */
    for (i = 0; i < NR_CMD; i ++) {
      printf("%s - %s\n", cmd_table[i].name, cmd_table[i].description);
    }
  }
  else {
    for (i = 0; i < NR_CMD; i ++) {
      if (strcmp(arg, cmd_table[i].name) == 0) {
        printf("%s - %s\n", cmd_table[i].name, cmd_table[i].description);
        return 0;
      }
    }
    printf("Unknown command '%s'\n", arg);
  }
  return 0;
}

static int cmd_si(char *args){
  char *arg = strtok(NULL, " ");
  if(arg == NULL){
    cpu_exec(1);
    return 0;
  }
    uint64_t n;
    int result = sscanf(arg,"%lu",&n);
    if(result != 1){
      printf("Unknown command '%s'\n", arg);
      return 0;
    }
    if (n == 0) {
        // 参数为 0，不允许执行 0 条指令
        printf("Error: Argument must be a positive integer.\n");
        return 0;
    }
    cpu_exec(n);  // 执行 n 条指令
    return 0;
}

static int cmd_info(char *args){
  char *arg = strtok(NULL, " ");
  if(arg == NULL){
    printf("info r:Print register status.info w:Print watchpoint information");
    return 0;
  }
  char c;
  int result = sscanf(arg,"%c",&c);
  if(result != 1){
    printf("Unknown command '%s'\n", arg);
      return 0;
  }
  if(c == 'r'){
    isa_reg_display();
    return 0;
  }
  if(c == 'w'){
     sdb_watchpoint_display();
     return 0;
  }
  printf("Unknown command '%s'\n", arg);
  return 0;
}

static int cmd_x(char *args){
  bool success=false;
  char *arg1 = strtok(NULL, " ");
   if (arg1 == NULL) {
        printf("Error: Missing number argument\n");
        printf("Usage: x <number> <expression>\n");
        return 0;
    }
  int n =atoi(arg1);
  char *arg2 = strtok(NULL, "\0");
  if (arg2 == NULL) {
        printf("Error: Missing expression\n");
        printf("Usage: x <number> <expression>\n");
        return 0;
    }
  word_t val=expr(arg2,&success);
  for(int i=0;i<n;i++){
    printf("0x%08x\n",val);
  }
  return 0;
}

static int cmd_p(char *args){
  _Bool success=true;
  word_t val=expr(args,&success);
  printf("0x%08x\n",val);
  return 0;
}

static int cmd_w(char *args){
  create_watchpoint(args);
  return 0;
}

static int cmd_d(char *args){
  if(args == NULL)
        printf("No args.\n");
    else{
        delete_watchpoint(atoi(args));
    }
    return 0;
}

void sdb_watchpoint_display(){
    bool fg = true;
    for(int i = 0 ; i < NR_WP ; i++){
        if(1){
          printf("Watchpoint.No: %d, expr = \"%s\", old_value = %d, new_value = %d\n",wp_pool[i].NO, wp_pool[i].expr,wp_pool[i].old_value, wp_pool[i].new_value);
          fg = false;
        }
    }
    if(fg){
      printf("No watchpoint now.\n");
    }
}

void delete_watchpoint(int no){
    for(int i = 0 ; i < NR_WP ; i ++)
        if(wp_pool[i].NO == no){
            free_wp(&wp_pool[i]);
            return ;
        }
}

void create_watchpoint(char* args){
    WP* p =  new_wp();
    int i=1;
    strcpy(p->expr, args);
    bool success = false;
    int tmp = expr(p -> expr,&success);
   if(success){
    p->old_value = tmp;
   }
   else {
    printf("创建watchpoint的时候expr求值出现问题\n");
    return ;
  }
    printf("Create watchpoint No.%d success.\n", p -> flag);
    printf("Watchpoint.No: %d, expr = \"%s\", old_value = %d, new_value = %d\n",wp_pool[i].NO, wp_pool[i].expr,wp_pool[i].old_value, wp_pool[i].new_value);
    return ;
}


void sdb_set_batch_mode() {
  is_batch_mode = true;
}

void sdb_mainloop() {
  if (is_batch_mode) {
    cmd_c(NULL);
    return;
  }

  for (char *str; (str = rl_gets()) != NULL; ) {
    char *str_end = str + strlen(str);

    /* extract the first token as the command */
    char *cmd = strtok(str, " ");
    if (cmd == NULL) { continue; }

    /* treat the remaining string as the arguments,
     * which may need further parsing
     */
    char *args = cmd + strlen(cmd) + 1;
    if (args >= str_end) {
      args = NULL;
    }

#ifdef CONFIG_DEVICE
    extern void sdl_clear_event_queue();
    sdl_clear_event_queue();
#endif

    int i;
    for (i = 0; i < NR_CMD; i ++) {
      if (strcmp(cmd, cmd_table[i].name) == 0) {
        if (cmd_table[i].handler(args) < 0) { return ; }
        break;
      }
    }

    if (i == NR_CMD) { printf("Unknown command '%s'\n", cmd); }
  }
}

void init_sdb() {
  /* Compile the regular expressions. */
  init_regex();
  /* Initialize the watchpoint pool. */
  init_wp_pool();
}
