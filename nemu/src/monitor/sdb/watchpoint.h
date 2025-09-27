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

static inline WP* new_wp(void) {
  // 实现new_wp函数
  if (free_ == NULL) return NULL;
  WP* wp = free_;
  free_ = free_->next;
  wp->next = head;
  head = wp;
  return wp;
}

static inline void free_wp(WP *wp) {
if(head -> NO == wp->NO){
    head ->flag=0;
    head=NULL;
    printf("Delete watchpoint  success.\n");
    return ;
  }
  for(WP* p=head;p->next !=NULL;p=p->next){
    if(p->next->NO==wp->NO){
      p->next=p->next->next;
      p->next->flag=0;
      printf("free success.\n");
      return ;
    }
  }
}

#endif