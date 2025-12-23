/*
 * ==============================================================================
 * 高铁订票管理系统 - 候补订单模块
 *
 * 功能: 候补订单管理、自动转正、有序队列维护
 * 数据结构: 有序单链表（按下单时间升序排列）
 * 核心功能:
 *   - 候补创建：无票时加入候补队列
 *   - 有序插入：按下单时间自动排序（先到先得）
 *   - 自动转正：退票后自动将候补转为正式订单
 *   - 队列管理：查看、取消候补订单
 * 业务规则:
 *   - 按时间顺序处理（公平性原则）
 *   - 条件匹配：车次、区间、席别完全一致
 *   - 余票充足即转正
 * ==============================================================================
 */

#include "train_booking.h"

/* 全局变量定义 */
WaitingNode *waiting_head = NULL;

static int station_equivalent(const char *a, const char *b) {
    if (a == NULL || b == NULL) {
        return 0;
    }
    if (strcmp(a, b) == 0) {
        return 1;
    }
    return (match_station(a, b) > 0) || (match_station(b, a) > 0);
}

/*
 * 函数名: create_waiting_order
 * 功能: 创建候补订单节点
 * 参数: phone - 手机号
 *       train_id - 车次号
 *       from - 出发站
 *       to - 到达站
 *       count - 候补票数
 * 返回值: 新创建的候补订单节点指针
 */
WaitingNode* create_waiting_order(const char *phone, const char *train_id,
                                  const char *from, const char *to, int count, int seat_class) {
    WaitingNode *node = (WaitingNode*)malloc(sizeof(WaitingNode));
    if (node == NULL) {
        printf("错误: 内存分配失败!\n");
        return NULL;
    }

    strcpy(node->phone, phone);
    strcpy(node->train_id, train_id);
    strcpy(node->from_station, from);
    strcpy(node->to_station, to);
    node->ticket_count = count;
    node->seat_class = seat_class;
    node->order_time = time(NULL);
    node->next = NULL;

    return node;
}

/*
 * 函数名: insert_waiting_order
 * 功能: 按下单时间顺序插入候补订单（时间早的在前）
 * 参数: node - 候补订单节点
 */
void insert_waiting_order(WaitingNode *node) {
    if (waiting_head == NULL) {
        /* 链表为空，直接插入 */
        waiting_head = node;
    } else if (node->order_time < waiting_head->order_time) {
        /* 插入到头部 */
        node->next = waiting_head;
        waiting_head = node;
    } else {
        /* 查找插入位置 */
        WaitingNode *p = waiting_head;
        while (p->next != NULL && p->next->order_time <= node->order_time) {
            p = p->next;
        }
        node->next = p->next;
        p->next = node;
    }
}

/*
 * 函数名: process_waiting_orders
 * 功能: 处理候补订单（退票后调用，按时间顺序自动分配票）
 * 参数: train_id - 车次号
 *       from - 出发站
 *       to - 到达站
 */
void process_waiting_orders(const char *train_id, const char *from, const char *to, int seat_class) {
    WaitingNode *p = waiting_head;
    WaitingNode *prev = NULL;

    while (p != NULL) {
        /* 检查是否匹配当前退票的车次、区间和席别 */
        if (strcmp(p->train_id, train_id) == 0 &&
            station_equivalent(p->from_station, from) &&
            station_equivalent(p->to_station, to) &&
            p->seat_class == seat_class) {

            /* 查询当前余票 */
            QueryResult *result = query_tickets(from, to, p->ticket_count, p->seat_class);

            if (result != NULL) {
                /* 检查该车次是否有足够余票 */
                QueryResult *r = result;
                int found = 0;

                while (r != NULL) {
                    if (strcmp(r->ticket->train_id, train_id) == 0 &&
                        r->available_tickets >= p->ticket_count) {
                        found = 1;
                        break;
                    }
                    r = r->next;
                }

                if (found) {
                    /* 先尝试扣票，成功后再创建订单（事务性保证） */
                    if (update_ticket_count(p->train_id, p->from_station,
                                          p->to_station, p->ticket_count, p->seat_class) == 0) {
                        /* 扣票成功，创建订单 */
                        OrderNode *order = create_order(p->phone, p->train_id,
                                                       p->from_station, p->to_station,
                                                       p->ticket_count, p->seat_class, r->price);
                        if (order != NULL) {
                            insert_order(order);

                            printf("\n候补订单已自动转为正式订单!\n");
                            printf("订单号: %s\n", order->order_id);
                            printf("手机号: %s\n", p->phone);
                            printf("车次:   %s\n", p->train_id);
                            printf("区间:   %s -> %s\n", p->from_station, p->to_station);
                            printf("票数:   %d\n", p->ticket_count);

                            /* 从候补列表中删除该订单 */
                            WaitingNode *temp = p;
                            if (prev == NULL) {
                                waiting_head = p->next;
                                p = waiting_head;
                            } else {
                                prev->next = p->next;
                                p = prev->next;
                            }
                            free(temp);

                            free_query_results(result);
                            continue;
                        } else {
                            /* 订单创建失败，回滚扣票操作 */
                            update_ticket_count(p->train_id, p->from_station,
                                              p->to_station, -p->ticket_count, p->seat_class);
                        }
                    }
                }

                free_query_results(result);
            }
        }

        prev = p;
        p = p->next;
    }
}

/*
 * 函数名: print_waiting_orders
 * 功能: 打印所有候补订单
 */
void print_waiting_orders(void) {
    if (waiting_head == NULL) {
        printf("\n当前没有候补订单!\n");
        return;
    }

    printf("\n所有候补订单:\n");
    printf("%-12s %-10s %-15s %-15s %-8s %-20s\n",
           "手机号", "车次号", "出发站", "到达站", "票数", "下单时间");
    print_separator();

    WaitingNode *p = waiting_head;
    int count = 0;

    while (p != NULL) {
        char time_str[64];
        struct tm *tm_info = localtime(&p->order_time);
        strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", tm_info);

        printf("%-12s %-10s %-15s %-15s %-8d %-20s\n",
               p->phone,
               p->train_id,
               p->from_station,
               p->to_station,
               p->ticket_count,
               time_str);

        p = p->next;
        count++;
    }

    printf("\n共 %d 个候补订单（按下单时间排序）\n", count);
}

/*
 * 函数名: find_waiting_by_phone
 * 功能: 根据手机号查找候补订单
 * 参数: phone - 手机号
 * 返回值: 找到的候补订单数量
 */
int find_waiting_by_phone(const char *phone) {
    WaitingNode *p = waiting_head;
    int count = 0;
    int first = 1;

    while (p != NULL) {
        if (strcmp(p->phone, phone) == 0) {
            if (first) {
                printf("\n该手机号的候补订单:\n");
                printf("%-10s %-15s %-15s %-8s %-20s\n",
                       "车次号", "出发站", "到达站", "票数", "下单时间");
                print_separator();
                first = 0;
            }

            char time_str[64];
            struct tm *tm_info = localtime(&p->order_time);
            strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", tm_info);

            printf("%-10s %-15s %-15s %-8d %-20s\n",
                   p->train_id,
                   p->from_station,
                   p->to_station,
                   p->ticket_count,
                   time_str);
            count++;
        }
        p = p->next;
    }

    if (count == 0) {
        printf("\n未找到该手机号的候补订单!\n");
    }

    return count;
}

/*
 * 函数名: delete_waiting_by_phone_and_train
 * 功能: 根据手机号和车次删除候补订单
 * 参数: phone - 手机号
 *       train_id - 车次号
 * 返回值: 成功返回0，失败返回-1
 */
int delete_waiting_by_phone_and_train(const char *phone, const char *train_id) {
    WaitingNode *p = waiting_head;
    WaitingNode *prev = NULL;

    while (p != NULL) {
        if (strcmp(p->phone, phone) == 0 && strcmp(p->train_id, train_id) == 0) {
            /* 找到候补订单，删除节点 */
            if (prev == NULL) {
                waiting_head = p->next;
            } else {
                prev->next = p->next;
            }
            free(p);
            return 0;
        }
        prev = p;
        p = p->next;
    }

    return -1;
}

/*
 * 函数名: free_waiting_orders
 * 功能: 释放候补订单链表
 */
void free_waiting_orders(void) {
    WaitingNode *p = waiting_head;
    while (p != NULL) {
        WaitingNode *temp = p;
        p = p->next;
        free(temp);
    }
    waiting_head = NULL;
}
