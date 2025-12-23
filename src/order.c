/*
 * ==============================================================================
 * 高铁订票管理系统 - 订单管理模块
 *
 * 功能: 订单的创建、查询、删除、改签
 * 数据结构: 单链表（OrderNode链表）
 * 核心功能:
 *   - 订单创建：生成唯一订单号、初始化订单信息
 *   - 订单查询：按订单号/手机号查询
 *   - 订单删除：删除节点并释放乘车人列表
 *   - 订单改签：原子性操作、限制次数、多退少补
 *   - 乘车人关联：每个订单包含多个乘车人及座位号
 * ==============================================================================
 */

#include "train_booking.h"

/* ==================== 全局变量 ==================== */
OrderNode *order_head = NULL;  /* 订单链表头指针 */

/*
 * 函数名: generate_order_id
 * 功能: 生成唯一的订单号
 * 格式: ORD + 时间戳(10位) + 4位随机数
 * 示例: ORD17325689231234
 * 参数: order_id - 用于存储订单号的缓冲区（需足够大）
 * 说明: 使用时间戳确保唯一性，随机数防止同一秒内冲突
 */
void generate_order_id(char *order_id) {
    time_t now = time(NULL);        /* 获取当前时间戳 */
    int random_num = rand() % 10000; /* 生成0-9999的随机数 */
    sprintf(order_id, "ORD%ld%04d", (long)now, random_num);
}

/*
 * 函数名: create_order
 * 功能: 创建新的订单节点并初始化所有字段
 * 参数: phone - 手机号（11位）
 *       train_id - 车次号（如"G1001"）
 *       from - 出发站名称
 *       to - 到达站名称
 *       count - 订购票数（1-10张）
 *       seat_class - 席别（1=商务座,2=一等座,3=二等座）
 *       price - 单张票价格（元）
 * 返回值: 成功返回新订单节点指针，失败返回NULL
 * 说明:
 *   - 自动生成订单号
 *   - 记录下单时间
 *   - 初始化改签次数为0
 *   - 乘车人列表初始化为空（需后续调用add_passenger_to_order添加）
 */
OrderNode* create_order(const char *phone, const char *train_id,
                       const char *from, const char *to, int count, int seat_class, float price) {
    /* 分配内存 */
    OrderNode *node = (OrderNode*)malloc(sizeof(OrderNode));
    if (node == NULL) {
        printf("错误: 内存分配失败!\n");
        return NULL;
    }

    /* 初始化订单信息 */
    generate_order_id(node->order_id);      /* 生成唯一订单号 */
    strcpy(node->phone, phone);
    strcpy(node->train_id, train_id);
    strcpy(node->from_station, from);
    strcpy(node->to_station, to);
    node->ticket_count = count;
    node->seat_class = seat_class;
    node->total_price = price * count;      /* 总价 = 单价 × 票数 */
    node->order_time = time(NULL);          /* 记录下单时间戳 */
    node->reschedule_count = 0;             /* 改签次数初始化为0 */
    node->passengers = NULL;                /* 乘车人列表初始化为空 */
    node->next = NULL;                      /* 链表指针初始化为空 */

    return node;
}

/*
 * 函数名: insert_order
 * 功能: 将订单插入到订单链表尾部（尾插法）
 * 参数: order - 订单节点指针
 * 时间复杂度: O(n)，需遍历到链表末尾
 */
void insert_order(OrderNode *order) {
    if (order_head == NULL) {
        order_head = order;
    } else {
        OrderNode *p = order_head;
        while (p->next != NULL) {
            p = p->next;
        }
        p->next = order;
    }
}

/*
 * 函数名: find_order_by_id
 * 功能: 根据订单号查找订单（精确匹配）
 * 参数: order_id - 订单号字符串
 * 返回值: 找到返回订单节点指针，未找到返回NULL
 * 时间复杂度: O(n)，最坏情况需遍历整个链表
 */
OrderNode* find_order_by_id(const char *order_id) {
    OrderNode *p = order_head;

    while (p != NULL) {
        if (strcmp(p->order_id, order_id) == 0) {
            return p;
        }
        p = p->next;
    }

    return NULL;
}

/*
 * 函数名: find_orders_by_phone
 * 功能: 根据手机号查找该用户的所有订单
 * 参数: phone - 手机号字符串（11位）
 * 返回值: 返回一个新链表的头指针（包含所有匹配的订单副本）
 * 说明:
 *   - 返回的是订单副本链表，不是原链表
 *   - 调用者需要负责释放返回的链表内存
 *   - 使用memcpy复制整个订单结构（包括乘车人列表指针）
 * 时间复杂度: O(n)，需遍历整个订单链表
 */
OrderNode* find_orders_by_phone(const char *phone) {
    OrderNode *result_head = NULL;  /* 结果链表头指针 */
    OrderNode *result_tail = NULL;  /* 结果链表尾指针（用于尾插） */
    OrderNode *p = order_head;

    /* 遍历原订单链表 */
    while (p != NULL) {
        if (strcmp(p->phone, phone) == 0) {
            /* ========== 创建结果节点（复制订单信息） ========== */
            OrderNode *result = (OrderNode*)malloc(sizeof(OrderNode));
            if (result != NULL) {
                memcpy(result, p, sizeof(OrderNode));  /* 完整复制订单结构 */
                result->next = NULL;                    /* 重置next指针 */

                /* 添加到结果链表（尾插法） */
                if (result_head == NULL) {
                    result_head = result;
                    result_tail = result;
                } else {
                    result_tail->next = result;
                    result_tail = result;
                }
            }
        }
        p = p->next;
    }

    return result_head;
}

/*
 * 函数名: delete_order
 * 功能: 根据订单号删除订单（从链表中移除并释放内存）
 * 参数: order_id - 订单号字符串
 * 返回值: 成功返回0，失败返回-1
 * 说明:
 *   - 删除前会先释放订单关联的乘车人列表
 *   - 支持删除头节点
 *   - 删除后释放节点内存
 * 时间复杂度: O(n)
 */
int delete_order(const char *order_id) {
    OrderNode *p = order_head;
    OrderNode *prev = NULL;  /* 前驱节点指针 */

    /* 遍历链表查找目标订单 */
    while (p != NULL) {
        if (strcmp(p->order_id, order_id) == 0) {
            /* ========== 找到订单，开始删除 ========== */

            /* 第1步：释放乘车人列表内存 */
            if (p->passengers != NULL) {
                free_order_passengers(p->passengers);
            }

            /* 第2步：从链表中移除节点 */
            if (prev == NULL) {
                /* 删除头节点 */
                order_head = p->next;
            } else {
                /* 删除中间或尾节点 */
                prev->next = p->next;
            }

            /* 第3步：释放订单节点内存 */
            free(p);
            return 0;  /* 删除成功 */
        }
        prev = p;
        p = p->next;
    }

    return -1;  /* 未找到订单 */
}

/*
 * 函数名: print_all_orders
 * 功能: 打印所有订单信息（管理员功能）
 * 显示格式: 表格形式，包含订单号、手机号、车次、行程、席别、票数、总价、下单时间
 */
void print_all_orders(void) {
    if (order_head == NULL) {
        printf("\n当前没有订单记录!\n");
        return;
    }

    printf("\n所有订单信息:\n");
    printf("订单号                手机号        车次号      出发站          到达站          席别        票数  总价      下单时间\n");
    print_separator();

    OrderNode *p = order_head;
    while (p != NULL) {
        char time_str[64];
        struct tm *tm_info = localtime(&p->order_time);
        strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", tm_info);

        printf("%-20s  %-12s  %-10s  %-14s  %-14s  %-10s  %-4d  ¥%-7.1f  %s\n",
               p->order_id,
               p->phone,
               p->train_id,
               p->from_station,
               p->to_station,
               get_seat_class_name(p->seat_class),
               p->ticket_count,
               p->total_price,
               time_str);

        p = p->next;
    }
}

/*
 * 函数名: print_order
 * 功能: 打印单个订单的详细信息
 * 参数: order - 订单节点指针
 * 显示内容:
 *   - 基本信息：订单号、手机号、车次、行程、席别、票数、总价
 *   - 时间信息：下单时间（格式化为YYYY-MM-DD HH:MM:SS）
 *   - 改签状态：是否已改签
 *   - 乘车人信息：所有关联的乘车人及座位号
 */
void print_order(OrderNode *order) {
    if (order == NULL) {
        return;
    }

    char time_str[64];
    struct tm *tm_info = localtime(&order->order_time);
    strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", tm_info);

    printf("\n订单详情:\n");
    printf("订单号:   %s\n", order->order_id);
    printf("手机号:   %s\n", order->phone);
    printf("车次号:   %s\n", order->train_id);
    printf("出发站:   %s\n", order->from_station);
    printf("到达站:   %s\n", order->to_station);
    printf("席别:     %s\n", get_seat_class_name(order->seat_class));
    printf("票数:     %d\n", order->ticket_count);
    printf("总价:     ¥%.1f元\n", order->total_price);
    printf("下单时间: %s\n", time_str);
    printf("改签状态: %s\n", order->reschedule_count > 0 ? "已改签" : "未改签");

    /* 打印乘车人信息 */
    if (order->passengers != NULL) {
        printf("\n");
        print_order_passengers(order->passengers);
    }
}

/*
 * 函数名: print_orders_list
 * 功能: 打印订单列表并释放列表内存
 * 参数: head - 订单链表头指针（通常由find_orders_by_phone返回）
 * 显示格式: 表格形式，包含所有订单基本信息
 * 说明:
 *   - 打印完成后会自动释放整个链表内存
 *   - 专门用于显示查询结果（临时链表）
 *   - 不影响原订单链表（order_head）
 */
void print_orders_list(OrderNode *head) {
    if (head == NULL) {
        printf("\n未找到相关订单!\n");
        return;
    }

    printf("\n查询到的订单:\n");
    printf("订单号                手机号        车次号      出发站          到达站          席别        票数  总价      下单时间\n");
    print_separator();

    OrderNode *p = head;
    while (p != NULL) {
        char time_str[64];
        struct tm *tm_info = localtime(&p->order_time);
        strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", tm_info);

        printf("%-20s  %-12s  %-10s  %-14s  %-14s  %-10s  %-4d  ¥%-7.1f  %s\n",
               p->order_id,
               p->phone,
               p->train_id,
               p->from_station,
               p->to_station,
               get_seat_class_name(p->seat_class),
               p->ticket_count,
               p->total_price,
               time_str);

        p = p->next;
    }

    /* 释放查询结果链表 */
    while (head != NULL) {
        OrderNode *temp = head;
        head = head->next;
        free(temp);
    }
}

/*
 * 函数名: free_orders
 * 功能: 释放整个订单链表内存（系统退出时调用）
 * 说明:
 *   - 遍历所有订单节点并释放
 *   - 每个订单的乘车人列表也会被释放
 *   - 最后将头指针置为NULL
 */
void free_orders(void) {
    OrderNode *p = order_head;
    while (p != NULL) {
        OrderNode *temp = p;
        p = p->next;

        /* 释放乘车人列表 */
        if (temp->passengers != NULL) {
            free_order_passengers(temp->passengers);
        }

        free(temp);
    }
    order_head = NULL;
}

/*
 * 函数名: reschedule_order
 * 功能: 改签订单（核心业务逻辑：原子性操作、多退少补）
 * 参数: order_id - 原订单号
 *       new_train_id - 新车次号
 *       new_from - 新出发站
 *       new_to - 新到达站
 * 返回值: 0-成功, -1-失败
 * 业务规则:
 *   - 每个订单最多改签1次（通过reschedule_count控制）
 *   - 席别和票数不允许改变
 *   - 价格差额实行多退少补原则
 * 算法流程:
 *   1. 验证原订单存在性
 *   2. 检查改签次数限制（≤1次）
 *   3. 查询新车次并验证余票充足
 *   4. 计算价格差额（新总价 - 旧总价）
 *   5. 【原子性操作】先锁定新票，成功后释放旧票
 *   6. 如果释放旧票失败，回滚新票
 *   7. 更新订单信息（车次、站点、价格、改签次数）
 *   8. 显示改签结果和价格差额
 * 事务性保证:
 *   - 使用"先锁定后释放"策略避免超售
 *   - 失败时自动回滚，保证数据一致性
 */
int reschedule_order(const char *order_id, const char *new_train_id,
                     const char *new_from, const char *new_to) {
    /* 1. 查找原订单 */
    OrderNode *order = find_order_by_id(order_id);
    if (order == NULL) {
        printf("错误: 未找到订单!\n");
        return -1;
    }

    /* 2. 检查改签次数 */
    if (order->reschedule_count >= 1) {
        printf("错误: 该订单已改签过，不能再次改签!\n");
        return -1;
    }

    /* 3. 查询新车次余票 */
    QueryResult *results = query_tickets(new_from, new_to, order->ticket_count, order->seat_class);
    if (results == NULL) {
        printf("错误: 未找到符合条件的新车次!\n");
        return -1;
    }

    /* 4. 检查新车次是否在查询结果中，并获取价格 */
    QueryResult *p = results;
    int found = 0;
    float new_price_per_ticket = 0.0;

    while (p != NULL) {
        if (strcmp(p->ticket->train_id, new_train_id) == 0) {
            found = 1;
            new_price_per_ticket = p->price;
            break;
        }
        p = p->next;
    }

    if (!found) {
        printf("错误: 新车次不在查询结果中或余票不足!\n");
        free_query_results(results);
        return -1;
    }

    /* 5. 计算价格差额 */
    float old_total_price = order->total_price;
    float new_total_price = new_price_per_ticket * order->ticket_count;
    float price_diff = new_total_price - old_total_price;

    /* 6. 保存旧订单信息（用于回滚） */
    char old_train_id[MAX_TRAIN_ID];
    char old_from[MAX_NAME_LEN];
    char old_to[MAX_NAME_LEN];
    strcpy(old_train_id, order->train_id);
    strcpy(old_from, order->from_station);
    strcpy(old_to, order->to_station);

    /* 7. 原子性操作：先锁定新票 */
    printf("\n正在锁定新车次的座位...\n");
    if (update_ticket_count(new_train_id, new_from, new_to, order->ticket_count, order->seat_class) != 0) {
        printf("错误: 锁定新车次座位失败!\n");
        free_query_results(results);
        return -1;
    }

    /* 8. 释放旧票 */
    printf("正在释放原车次的座位...\n");
    if (update_ticket_count(old_train_id, old_from, old_to, -order->ticket_count, order->seat_class) != 0) {
        /* 回滚：释放刚才锁定的新票 */
        printf("警告: 释放旧票失败，正在回滚...\n");
        update_ticket_count(new_train_id, new_from, new_to, -order->ticket_count, order->seat_class);
        free_query_results(results);
        return -1;
    }

    /* 9. 更新订单信息 */
    strcpy(order->train_id, new_train_id);
    strcpy(order->from_station, new_from);
    strcpy(order->to_station, new_to);
    order->total_price = new_total_price;
    order->reschedule_count++;

    /* 10. 显示改签结果 */
    printf("\n改签成功!\n");
    print_separator();
    printf("原订单信息:\n");
    printf("  车次: %s  %s -> %s  总价: ¥%.1f\n",
           old_train_id, old_from, old_to, old_total_price);
    printf("\n新订单信息:\n");
    printf("  车次: %s  %s -> %s  总价: ¥%.1f\n",
           new_train_id, new_from, new_to, new_total_price);
    print_separator();

    /* 11. 多退少补 */
    if (price_diff > 0) {
        printf("需要补差价: ¥%.1f元\n", price_diff);
    } else if (price_diff < 0) {
        printf("退还差价: ¥%.1f元\n", -price_diff);
    } else {
        printf("票价相同，无需补退。\n");
    }

    printf("\n注意: 该订单已改签1次，不能再次改签。\n");

    free_query_results(results);
    return 0;
}
