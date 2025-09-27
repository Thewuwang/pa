// watchpoint.h
#ifndef __WATCHPOINT_H__
#define __WATCHPOINT_H__

#include <common.h>

#define NR_WP 32

typedef struct watchpoint {
  int NO;
  struct watchpoint *next;
  
  /* TODO: Add more members if necessary */
  bool flag;
  char expr[100];
  int new_value;
  int old_value;
} WP;

// 声明全局变量
static WP wp_pool[NR_WP];
extern WP *head;     // 已使用观察点链表头
extern WP *free_;    // 空闲观察点链表头

// 声明函数
void init_wp_pool(void);
void free_wp(WP *wp);
WP* new_wp();
#endif