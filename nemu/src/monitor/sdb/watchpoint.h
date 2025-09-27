#ifndef __WATCHPOINT_H__
#define __WATCHPOINT_H__

#include <common.h>

#define NR_WP 32

typedef struct watchpoint {
  int NO;
  struct watchpoint *next;
  bool flag;
  char expr[100];
  int new_value;
  int old_value;
} WP;

// 声明为static，但只在头文件中声明
static WP wp_pool[NR_WP];
static WP* free_ = NULL;
static WP* head = NULL;

// 内联函数定义在头文件中
static inline void init_wp_pool(void) {
  int i;
  for (i = 0; i < NR_WP; i++) {
    wp_pool[i].NO = i;
    wp_pool[i].next = (i == NR_WP - 1 ? NULL : &wp_pool[i + 1]);
  }
  head = NULL;
  free_ = wp_pool;
}

 WP* new_wp(void) ;

void free_wp(WP *wp);

#endif