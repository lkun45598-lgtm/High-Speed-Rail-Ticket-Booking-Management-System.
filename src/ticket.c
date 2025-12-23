/*
 * ==============================================================================
 * 高铁订票管理系统 - 车票信息模块
 *
 * 功能: 车票信息的存储、查询、排序、中转推荐
 * 数据结构: 单链表（TicketNode链表）
 * 核心功能:
 *   - 车票信息加载：从文件读取并构建单链表
 *   - 直达车次查询：支持中途站、多席别、余票计算
 *   - 排序功能：按时长/时间/价格三维度冒泡排序
 *   - 中转推荐：遍历所有可能的单次换乘方案
 *   - 余票更新：原子性扣减/恢复区间余票
 * ==============================================================================
 */

#include "train_booking.h"

/* ==================== 全局变量 ==================== */
TicketNode *ticket_head = NULL;  /* 车票链表头指针 */

/* ==================== 内部工具函数 ==================== */
static int find_best_station_index_in_range(const TicketNode *ticket, const char *input, int start, int end) {
    if (ticket == NULL || input == NULL) {
        return -1;
    }
    if (start < 0) {
        start = 0;
    }
    if (end > ticket->station_count) {
        end = ticket->station_count;
    }
    if (start >= end) {
        return -1;
    }

    int best_idx = -1;
    int best_score = 0;
    for (int i = start; i < end; i++) {
        int score = match_station(ticket->stations[i].station_name, input);
        if (score > best_score) {
            best_score = score;
            best_idx = i;
        }
    }

    return best_idx;
}

static int find_best_station_index(const TicketNode *ticket, const char *input) {
    return find_best_station_index_in_range(ticket, input, 0, ticket ? ticket->station_count : 0);
}

static int find_route_indices(const TicketNode *ticket, const char *from, const char *to, int *from_idx, int *to_idx) {
    if (ticket == NULL || from_idx == NULL || to_idx == NULL) {
        return -1;
    }

    int f_idx = find_best_station_index(ticket, from);
    if (f_idx < 0) {
        return -1;
    }

    int t_idx = find_best_station_index_in_range(ticket, to, f_idx + 1, ticket->station_count);
    if (t_idx < 0) {
        return -1;
    }

    *from_idx = f_idx;
    *to_idx = t_idx;
    return 0;
}

/*
 * 函数名: create_ticket_node
 * 功能: 创建新的车票信息节点并初始化
 * 参数: train_id - 车次号（如"G1001"）
 *       cap_second - 二等座定额
 *       cap_first - 一等座定额
 *       cap_business - 商务座定额
 *       base_price - 基础价格（元）
 *       price_per_km - 每公里单价（元/公里）
 *       station_count - 站点数量
 * 返回值: 成功返回新节点指针，失败返回NULL
 * 说明: 分配内存后初始化基本信息，站点信息需后续填充
 */
TicketNode* create_ticket_node(const char *train_id, int cap_second, int cap_first,
                                int cap_business, float base_price, float price_per_km, int station_count) {
    /* 为新节点分配内存 */
    TicketNode *node = (TicketNode*)malloc(sizeof(TicketNode));
    if (node == NULL) {
        printf("错误: 内存分配失败!\n");
        return NULL;
    }

    /* 初始化车次基本信息 */
    strcpy(node->train_id, train_id);
    node->capacity_second = cap_second;
    node->capacity_first = cap_first;
    node->capacity_business = cap_business;
    node->base_price = base_price;
    node->price_per_km = price_per_km;
    node->station_count = station_count;
    node->next = NULL;  /* 新节点暂不连接到链表 */

    return node;
}

/*
 * 函数名: insert_ticket
 * 功能: 在车票链表尾部插入节点（尾插法）
 * 参数: node - 要插入的节点指针
 * 时间复杂度: O(n)，需遍历到链表末尾
 */
void insert_ticket(TicketNode *node) {
    if (ticket_head == NULL) {
        /* 链表为空，新节点成为头节点 */
        ticket_head = node;
    } else {
        /* 遍历到链表末尾 */
        TicketNode *p = ticket_head;
        while (p->next != NULL) {
            p = p->next;
        }
        /* 在末尾插入新节点 */
        p->next = node;
    }
}

/*
 * 函数名: load_tickets_from_file
 * 功能: 从文件加载车票信息并构建单链表
 * 文件格式（每个车次）:
 *   第1行: 车次号 二等座定额 一等座定额 商务座定额 基础价格 每公里单价 站点数量
 *   第2-N行: 站点名称 发车时间 累计运行时长（分钟）
 * 参数: filename - 文件路径（如"trains.txt"）
 * 返回值: 成功返回加载的车次数量，失败返回-1
 * 流程:
 *   1. 打开文件并逐行读取
 *   2. 解析车次基本信息并创建节点
 *   3. 读取各站点信息并初始化余票为定额
 *   4. 将节点插入链表
 */
int load_tickets_from_file(const char *filename) {
    FILE *fp = fopen(filename, "r");
    if (fp == NULL) {
        printf("错误: 无法打开文件 %s\n", filename);
        return -1;
    }

    int count = 0;         /* 已加载的车次计数 */
    char line[256];        /* 行缓冲区 */

    /* 逐行读取文件内容 */
    while (fgets(line, sizeof(line), fp)) {
        /* ========== 第1步：读取车次基本信息 ========== */
        char train_id[MAX_TRAIN_ID];
        int cap_second, cap_first, cap_business, station_count;
        float base_price, price_per_km;

        /* 解析车次基本信息（7个字段） */
        if (sscanf(line, "%s %d %d %d %f %f %d",
                  train_id, &cap_second, &cap_first, &cap_business,
                  &base_price, &price_per_km, &station_count) != 7) {
            continue;  /* 格式错误，跳过该行 */
        }

        /* 验证站点数量是否超过最大限制 */
        if (station_count <= 0 || station_count > MAX_STATIONS) {
            printf("警告: 车次 %s 的站点数量 (%d) 超出范围 (1-%d)，已跳过。\n",
                   train_id, station_count, MAX_STATIONS);
            /* 跳过该车次的所有站点信息 */
            int i;
            for (i = 0; i < station_count; i++) {
                fgets(line, sizeof(line), fp);
            }
            continue;
        }

        /* ========== 第2步：创建车票节点 ========== */
        TicketNode *node = create_ticket_node(train_id, cap_second, cap_first,
                                              cap_business, base_price, price_per_km, station_count);
        if (node == NULL) {
            fclose(fp);
            return -1;
        }

        /* ========== 第3步：读取各站点信息 ========== */
        int i;
        for (i = 0; i < station_count; i++) {
            if (fgets(line, sizeof(line), fp) == NULL) {
                printf("错误: 文件格式错误，站点信息不完整!\n");
                free(node);
                fclose(fp);
                return -1;
            }

            /* 解析站点信息（3个字段：站名、发车时间、累计时长） */
            if (sscanf(line, "%s %s %d",
                      node->stations[i].station_name,
                      node->stations[i].departure_time,
                      &node->stations[i].duration_from_start) != 3) {
                printf("错误: 站点信息格式错误!\n");
                free(node);
                fclose(fp);
                return -1;
            }

            /* 初始化各席别剩余票数为最大容量 */
            node->stations[i].remaining_second_class = cap_second;
            node->stations[i].remaining_first_class = cap_first;
            node->stations[i].remaining_business_class = cap_business;
        }

        /* ========== 第4步：插入链表并计数 ========== */
        insert_ticket(node);
        count++;
    }

    fclose(fp);
    printf("成功加载 %d 个车次信息\n", count);
    return count;
}

/*
 * 函数名: print_all_tickets
 * 功能: 打印所有车票信息（管理员功能）
 * 显示内容: 车次号、席别定额、票价、站点详情、各站余票
 */
void print_all_tickets(void) {
    if (ticket_head == NULL) {
        printf("当前没有车票信息!\n");
        return;
    }

    TicketNode *p = ticket_head;
    int ticket_no = 1;

    while (p != NULL) {
        printf("\n========== 车次 %d ==========\n", ticket_no++);
        printf("车次号: %s\n", p->train_id);
        printf("席别定额: 商务座 %d | 一等座 %d | 二等座 %d\n",
               p->capacity_business, p->capacity_first, p->capacity_second);
        printf("票价信息: 基础价 %.1f元 | 每公里 %.2f元\n", p->base_price, p->price_per_km);
        printf("站点数量: %d\n", p->station_count);
        printf("\n站点信息:\n");
        printf("%-16s%-12s%-16s%-12s%-12s%-12s\n",
               "站点名称", "发车时间", "累计时长(分)", "商务座", "一等座", "二等座");
        print_separator();

        int i;
        for (i = 0; i < p->station_count; i++) {
            printf("%-16s%-12s%-16d%-12d%-12d%-12d\n",
                   p->stations[i].station_name,
                   p->stations[i].departure_time,
                   p->stations[i].duration_from_start,
                   p->stations[i].remaining_business_class,
                   p->stations[i].remaining_first_class,
                   p->stations[i].remaining_second_class);
        }

        p = p->next;
    }
}

/*
 * 函数名: query_tickets
 * 功能: 查询从出发站到到达站的所有符合条件的车次
 * 特性:
 *   - 支持中途站查询（非起终点站也能查询）
 *   - 支持模糊匹配站名（如"上海"匹配"上海虹桥"）
 *   - 支持多席别查询（商务座/一等座/二等座）
 *   - 计算区间最小余票（取区间内所有站点的最小值）
 * 参数: from - 出发站名称
 *       to - 到达站名称
 *       ticket_count - 需要的票数
 *       seat_class - 席别 (1=商务座, 2=一等座, 3=二等座)
 * 返回值: 查询结果链表头指针（无结果返回NULL）
 * 算法:
 *   1. 遍历所有车次（O(n)）
 *   2. 在每个车次中查找出发站和到达站（O(m)）
 *   3. 计算区间最小余票（O(m)）
 *   4. 票数充足的车次加入结果链表
 * 时间复杂度: O(n×m)，n为车次数，m为平均站点数
 */
QueryResult* query_tickets(const char *from, const char *to, int ticket_count, int seat_class) {
    QueryResult *result_head = NULL;  /* 结果链表头指针 */
    QueryResult *result_tail = NULL;  /* 结果链表尾指针（用于尾插） */
    TicketNode *p = ticket_head;

    /* ========== 遍历所有车次 ========== */
    while (p != NULL) {
        int from_idx = -1, to_idx = -1;

        /* ========== 检查站点有效性 ========== */
        /* 必须同时找到两个站点，且出发站在到达站之前 */
        if (find_route_indices(p, from, to, &from_idx, &to_idx) == 0) {
            /* ========== 根据席别计算区间可用票数 ========== */
            /* 取区间内所有站点的最小余票数 */
            int min_tickets = 10000;  /* 初始化为大值 */
            for (int i = from_idx; i < to_idx; i++) {
                int current_tickets = 0;
                /* 根据席别获取当前站点余票 */
                switch (seat_class) {
                    case SEAT_CLASS_BUSINESS:
                        current_tickets = p->stations[i].remaining_business_class;
                        break;
                    case SEAT_CLASS_FIRST:
                        current_tickets = p->stations[i].remaining_first_class;
                        break;
                    case SEAT_CLASS_SECOND:
                        current_tickets = p->stations[i].remaining_second_class;
                        break;
                    default:
                        current_tickets = p->stations[i].remaining_second_class;
                }
                /* 更新最小值 */
                if (current_tickets < min_tickets) {
                    min_tickets = current_tickets;
                }
            }

            /* ========== 只保留有足够票数的车次 ========== */
            if (min_tickets >= ticket_count) {
                /* 计算区间运行时长（到达站累计时长 - 出发站累计时长） */
                int duration = p->stations[to_idx].duration_from_start -
                              p->stations[from_idx].duration_from_start;

                /* 计算票价（调用票价计算函数） */
                float price = calculate_ticket_price(p, from_idx, to_idx, seat_class);

                /* ========== 创建查询结果节点 ========== */
                QueryResult *result = (QueryResult*)malloc(sizeof(QueryResult));
                if (result == NULL) {
                    printf("错误: 内存分配失败!\n");
                    free_query_results(result_head);
                    return NULL;
                }

                /* 填充结果信息 */
                result->ticket = p;                   /* 车次指针 */
                result->from_index = from_idx;        /* 出发站索引 */
                result->to_index = to_idx;            /* 到达站索引 */
                result->duration = duration;          /* 运行时长 */
                result->seat_class = seat_class;      /* 席别 */
                result->available_tickets = min_tickets;  /* 可用票数 */
                result->price = price;                /* 票价 */
                result->next = NULL;

                /* ========== 添加到结果链表（尾插法） ========== */
                if (result_head == NULL) {
                    result_head = result;
                    result_tail = result;
                } else {
                    result_tail->next = result;
                    result_tail = result;
                }
            }
        }

        p = p->next;  /* 遍历下一个车次 */
    }

    return result_head;
}

/*
 * 函数名: sort_by_duration
 * 功能: 按运行时长对查询结果进行升序排序
 * 算法: 冒泡排序（链表版本）
 * 参数: head - 查询结果链表头指针的地址（传址，允许修改头指针）
 * 时间复杂度: O(n²)，n为结果数量
 * 说明: 通过交换节点内数据实现排序（不修改链表结构）
 */
void sort_by_duration(QueryResult **head) {
    if (*head == NULL || (*head)->next == NULL) {
        return;  /* 空链表或单节点无需排序 */
    }

    int swapped;  /* 标记本轮是否发生交换 */
    QueryResult *p, *q = NULL;  /* p为遍历指针，q为已排序部分边界 */

    /* 冒泡排序主循环 */
    do {
        swapped = 0;
        p = *head;

        /* 遍历未排序部分 */
        while (p->next != q) {
            /* 比较相邻节点的运行时长 */
            if (p->duration > p->next->duration) {
                /* ========== 交换数据（不改变链表结构） ========== */
                TicketNode *temp_ticket = p->ticket;
                int temp_from = p->from_index;
                int temp_to = p->to_index;
                int temp_dur = p->duration;
                int temp_avail = p->available_tickets;
                float temp_price = p->price;
                int temp_class = p->seat_class;

                p->ticket = p->next->ticket;
                p->from_index = p->next->from_index;
                p->to_index = p->next->to_index;
                p->duration = p->next->duration;
                p->available_tickets = p->next->available_tickets;
                p->price = p->next->price;
                p->seat_class = p->next->seat_class;

                p->next->ticket = temp_ticket;
                p->next->from_index = temp_from;
                p->next->to_index = temp_to;
                p->next->duration = temp_dur;
                p->next->available_tickets = temp_avail;
                p->next->price = temp_price;
                p->next->seat_class = temp_class;

                swapped = 1;  /* 发生交换，标记为1 */
            }
            p = p->next;
        }
        q = p;  /* 更新已排序边界 */
    } while (swapped);  /* 直到某轮没有交换发生 */
}

/*
 * 函数名: sort_by_time
 * 功能: 按发车时间对查询结果进行升序排序
 * 算法: 冒泡排序（链表版本）
 * 参数: head - 查询结果链表头指针的地址
 * 时间复杂度: O(n²)
 * 说明: 使用compare_time()函数比较时间字符串（格式："HH:MM"）
 */
void sort_by_time(QueryResult **head) {
    if (*head == NULL || (*head)->next == NULL) {
        return;
    }

    int swapped;
    QueryResult *p, *q = NULL;

    do {
        swapped = 0;
        p = *head;

        while (p->next != q) {
            const char *time1 = p->ticket->stations[p->from_index].departure_time;
            const char *time2 = p->next->ticket->stations[p->next->from_index].departure_time;

            if (compare_time(time1, time2) > 0) {
                /* 交换数据 */
                TicketNode *temp_ticket = p->ticket;
                int temp_from = p->from_index;
                int temp_to = p->to_index;
                int temp_dur = p->duration;
                int temp_avail = p->available_tickets;
                float temp_price = p->price;
                int temp_class = p->seat_class;

                p->ticket = p->next->ticket;
                p->from_index = p->next->from_index;
                p->to_index = p->next->to_index;
                p->duration = p->next->duration;
                p->available_tickets = p->next->available_tickets;
                p->price = p->next->price;
                p->seat_class = p->next->seat_class;

                p->next->ticket = temp_ticket;
                p->next->from_index = temp_from;
                p->next->to_index = temp_to;
                p->next->duration = temp_dur;
                p->next->available_tickets = temp_avail;
                p->next->price = temp_price;
                p->next->seat_class = temp_class;

                swapped = 1;
            }
            p = p->next;
        }
        q = p;
    } while (swapped);
}

/*
 * 函数名: sort_by_price
 * 功能: 按票价对查询结果进行升序排序
 * 算法: 冒泡排序（链表版本）
 * 参数: head - 查询结果链表头指针的地址
 * 时间复杂度: O(n²)
 * 说明: 直接比较float类型的price字段
 */
void sort_by_price(QueryResult **head) {
    if (*head == NULL || (*head)->next == NULL) {
        return;
    }

    int swapped;
    QueryResult *p, *q = NULL;

    do {
        swapped = 0;
        p = *head;

        while (p->next != q) {
            if (p->price > p->next->price) {
                /* 交换数据 */
                TicketNode *temp_ticket = p->ticket;
                int temp_from = p->from_index;
                int temp_to = p->to_index;
                int temp_dur = p->duration;
                int temp_avail = p->available_tickets;
                float temp_price = p->price;
                int temp_class = p->seat_class;

                p->ticket = p->next->ticket;
                p->from_index = p->next->from_index;
                p->to_index = p->next->to_index;
                p->duration = p->next->duration;
                p->available_tickets = p->next->available_tickets;
                p->price = p->next->price;
                p->seat_class = p->next->seat_class;

                p->next->ticket = temp_ticket;
                p->next->from_index = temp_from;
                p->next->to_index = temp_to;
                p->next->duration = temp_dur;
                p->next->available_tickets = temp_avail;
                p->next->price = temp_price;
                p->next->seat_class = temp_class;

                swapped = 1;
            }
            p = p->next;
        }
        q = p;
    } while (swapped);
}

/*
 * 函数名: print_query_results
 * 功能: 以表格形式打印查询结果
 * 参数: results - 查询结果链表头指针
 * 显示内容: 车次号、出发站、到达站、发车时间、到达时间、时长、席别、余票、单价
 */
void print_query_results(QueryResult *results) {
    if (results == NULL) {
        printf("\n未找到符合条件的车次!\n");
        return;
    }

    printf("\n查询结果:\n");
    printf("车次号      出发站          到达站          发车时间    到达时间    时长(分)    席别        余票    单价\n");
    print_separator();

    QueryResult *p = results;
    while (p != NULL) {
        printf("%-10s  %-14s  %-14s  %-10s  %-10s  %-10d  %-10s  %-6d  ¥%.1f\n",
               p->ticket->train_id,
               p->ticket->stations[p->from_index].station_name,
               p->ticket->stations[p->to_index].station_name,
               p->ticket->stations[p->from_index].departure_time,
               p->ticket->stations[p->to_index].departure_time,
               p->duration,
               get_seat_class_name(p->seat_class),
               p->available_tickets,
               p->price);
        p = p->next;
    }
}

/*
 * 函数名: update_ticket_count
 * 功能: 更新车票剩余数量（订票/退票/改签时调用）
 * 特性: 原子性操作，确保区间内所有站点余票同步更新
 * 参数: train_id - 车次号
 *       from - 出发站名称
 *       to - 到达站名称
 *       count - 票数变化（正数=扣减，负数=恢复）
 *       seat_class - 席别 (1=商务座, 2=一等座, 3=二等座)
 * 返回值: 成功返回0，失败返回-1
 * 算法:
 *   1. 查找指定车次
 *   2. 定位出发站和到达站索引
 *   3. 更新区间[from_idx, to_idx)内所有站点的余票
 *   4. 验证更新后余票在有效范围内（0 <= 余票 <= 定额）
 * 关键: 必须更新区间内所有站点，否则会导致超售
 */
int update_ticket_count(const char *train_id, const char *from,
                       const char *to, int count, int seat_class) {
    TicketNode *p = ticket_head;

    /* ========== 查找对应车次 ========== */
    while (p != NULL) {
        if (strcmp(p->train_id, train_id) == 0) {
            int from_idx = -1, to_idx = -1;
            if (find_route_indices(p, from, to, &from_idx, &to_idx) != 0) {
                printf("错误: 未找到指定车次的出发/到达站!\n");
                return -1;
            }

            /* ========== 原子性：先校验整段，再统一写入 ========== */
            for (int i = from_idx; i < to_idx; i++) {
                int max_capacity = 0;
                int *remaining = NULL;  /* 指向当前席别的余票字段 */

                switch (seat_class) {
                    case SEAT_CLASS_BUSINESS:
                        remaining = &(p->stations[i].remaining_business_class);
                        max_capacity = p->capacity_business;
                        break;
                    case SEAT_CLASS_FIRST:
                        remaining = &(p->stations[i].remaining_first_class);
                        max_capacity = p->capacity_first;
                        break;
                    case SEAT_CLASS_SECOND:
                        remaining = &(p->stations[i].remaining_second_class);
                        max_capacity = p->capacity_second;
                        break;
                    default:
                        printf("错误: 无效的席别类型!\n");
                        return -1;
                }

                int new_value = *remaining - count;
                if (new_value < 0 || new_value > max_capacity) {
                    printf("错误: 票数更新异常! (站点:%s, 席别:%s, 当前:%d, 变化:%d)\n",
                           p->stations[i].station_name,
                           get_seat_class_name(seat_class),
                           *remaining, count);
                    return -1;
                }
            }

            for (int i = from_idx; i < to_idx; i++) {
                int *remaining = NULL;
                switch (seat_class) {
                    case SEAT_CLASS_BUSINESS:
                        remaining = &(p->stations[i].remaining_business_class);
                        break;
                    case SEAT_CLASS_FIRST:
                        remaining = &(p->stations[i].remaining_first_class);
                        break;
                    case SEAT_CLASS_SECOND:
                        remaining = &(p->stations[i].remaining_second_class);
                        break;
                    default:
                        return -1;
                }
                *remaining -= count;
            }

            return 0;  /* 更新成功 */
        }
        p = p->next;
    }

    printf("错误: 未找到指定车次或站点!\n");
    return -1;
}

/*
 * 函数名: free_query_results
 * 功能: 释放查询结果链表内存
 * 参数: head - 查询结果链表头指针
 * 说明: 仅释放结果节点，不释放车票节点（车票节点在ticket_head链表中）
 */
void free_query_results(QueryResult *head) {
    QueryResult *p = head;
    while (p != NULL) {
        QueryResult *temp = p;
        p = p->next;
        free(temp);
    }
}

/*
 * 函数名: free_tickets
 * 功能: 释放整个车票链表内存（系统退出时调用）
 * 说明: 遍历链表并释放所有车次节点
 */
void free_tickets(void) {
    TicketNode *p = ticket_head;
    while (p != NULL) {
        TicketNode *temp = p;
        p = p->next;
        free(temp);
    }
    ticket_head = NULL;
}

/*
 * 函数名: query_transfer_tickets
 * 功能: 查询单次换乘方案（核心推荐算法）
 * 特性:
 *   - 遍历所有可能的中转站组合
 *   - 验证换乘时间限制（60-240分钟）
 *   - 计算总时长、总价格、可用票数
 *   - 处理跨天情况（第二程在次日）
 * 参数: from - 出发站
 *       to - 到达站
 *       ticket_count - 需要的票数
 *       seat_class - 席别
 * 返回值: 换乘方案链表头指针（无结果返回NULL）
 * 算法流程:
 *   1. 外层循环：遍历所有车次作为第一程（O(n)）
 *   2. 第二层循环：遍历第一程的所有后续站点作为中转站（O(m)）
 *   3. 第三层循环：遍历所有车次作为第二程（O(n)）
 *   4. 验证第二程是否包含中转站和目的站（O(m)）
 *   5. 检查两程余票、换乘等待时间
 *   6. 符合条件的方案加入结果链表
 * 时间复杂度: O(n²×m²)，n为车次数，m为平均站点数
 * 优化策略:
 *   - 提前剪枝：第一程余票不足时跳过该中转站
 *   - 时间窗口：换乘时间超出范围直接跳过
 *   - 去重：同一趟车不能作为两程
 */
TransferResult* query_transfer_tickets(const char *from, const char *to,
                                       int ticket_count, int seat_class) {
    TransferResult *result_head = NULL;
    TransferResult *result_tail = NULL;
    TicketNode *train1, *train2;  /* 第一程和第二程车次指针 */
    int j, k;

    /* ========== 第1层循环：遍历所有车次作为第一程 ========== */
    for (train1 = ticket_head; train1 != NULL; train1 = train1->next) {
        int from1_idx = find_best_station_index(train1, from);

        if (from1_idx == -1) continue;  /* 第一程不包含出发站，跳过 */

        /* ========== 第2层循环：遍历第一程的所有后续站点作为可能的中转站 ========== */
        for (j = from1_idx + 1; j < train1->station_count; j++) {
            char *transfer_station = train1->stations[j].station_name;

            /* ========== 检查第一程到中转站是否有足够余票 ========== */
            int min_tickets1 = 10000;
            for (k = from1_idx; k < j; k++) {
                int current = 0;
                switch (seat_class) {
                    case SEAT_CLASS_BUSINESS:
                        current = train1->stations[k].remaining_business_class;
                        break;
                    case SEAT_CLASS_FIRST:
                        current = train1->stations[k].remaining_first_class;
                        break;
                    case SEAT_CLASS_SECOND:
                        current = train1->stations[k].remaining_second_class;
                        break;
                }
                if (current < min_tickets1) min_tickets1 = current;
            }

            if (min_tickets1 < ticket_count) continue;  /* 第一程余票不足，跳过 */

            /* ========== 第3层循环：遍历所有车次作为第二程 ========== */
            for (train2 = ticket_head; train2 != NULL; train2 = train2->next) {
                /* 去重：不能同一趟车 */
                if (strcmp(train1->train_id, train2->train_id) == 0) continue;

                int transfer_idx2 = find_best_station_index(train2, transfer_station);
                if (transfer_idx2 < 0) {
                    continue;
                }

                int to2_idx = find_best_station_index_in_range(train2, to, transfer_idx2 + 1, train2->station_count);
                if (to2_idx < 0) {
                    continue;
                }

                /* ========== 检查第二程是否有足够余票 ========== */
                int min_tickets2 = 10000;
                for (k = transfer_idx2; k < to2_idx; k++) {
                    int current = 0;
                    switch (seat_class) {
                        case SEAT_CLASS_BUSINESS:
                            current = train2->stations[k].remaining_business_class;
                            break;
                        case SEAT_CLASS_FIRST:
                            current = train2->stations[k].remaining_first_class;
                            break;
                        case SEAT_CLASS_SECOND:
                            current = train2->stations[k].remaining_second_class;
                            break;
                    }
                    if (current < min_tickets2) min_tickets2 = current;
                }

                if (min_tickets2 < ticket_count) continue;  /* 第二程余票不足，跳过 */

                /* ========== 计算换乘等待时间 ========== */
                /* departure_time表示该站的计划时刻 */
                int h1, m1, h2, m2;
                sscanf(train1->stations[j].departure_time, "%d:%d", &h1, &m1);
                sscanf(train2->stations[transfer_idx2].departure_time, "%d:%d", &h2, &m2);
                int time1_minutes = h1 * 60 + m1;  /* 第一程到达中转站的时刻 */
                int time2_minutes = h2 * 60 + m2;  /* 第二程从中转站发车的时刻 */

                /* 处理跨天情况（假设第二程在第二天） */
                if (time2_minutes < time1_minutes) {
                    time2_minutes += 24 * 60;  /* 加一天的分钟数 */
                }

                int wait_time = time2_minutes - time1_minutes;

                /* ========== 验证换乘时间限制 ========== */
                /* 换乘时间必须在60分钟到240分钟之间（1-4小时） */
                if (wait_time < 60 || wait_time > 240) {
                    continue;
                }

                /* ========== 计算票价和总时长 ========== */
                float price1 = calculate_ticket_price(train1, from1_idx, j, seat_class);
                float price2 = calculate_ticket_price(train2, transfer_idx2, to2_idx, seat_class);

                int duration1 = train1->stations[j].duration_from_start -
                               train1->stations[from1_idx].duration_from_start;
                int duration2 = train2->stations[to2_idx].duration_from_start -
                               train2->stations[transfer_idx2].duration_from_start;
                int total_dur = duration1 + wait_time + duration2;

                /* ========== 创建换乘方案节点 ========== */
                TransferResult *transfer = (TransferResult*)malloc(sizeof(TransferResult));
                if (transfer == NULL) {
                    printf("错误: 内存分配失败!\n");
                    free_transfer_results(result_head);
                    return NULL;
                }

                /* 填充第一程信息 */
                transfer->first_train = train1;
                transfer->first_from_index = from1_idx;
                transfer->first_to_index = j;
                transfer->first_price = price1;

                /* 填充第二程信息 */
                transfer->second_train = train2;
                transfer->second_from_index = transfer_idx2;
                transfer->second_to_index = to2_idx;
                transfer->second_price = price2;

                /* 填充汇总信息 */
                transfer->transfer_wait_time = wait_time;
                transfer->total_duration = total_dur;
                transfer->total_price = price1 + price2;
                transfer->seat_class = seat_class;
                transfer->available_tickets = (min_tickets1 < min_tickets2) ? min_tickets1 : min_tickets2;
                transfer->next = NULL;

                /* ========== 添加到结果链表（尾插法） ========== */
                if (result_head == NULL) {
                    result_head = transfer;
                    result_tail = transfer;
                } else {
                    result_tail->next = transfer;
                    result_tail = transfer;
                }
            }
        }
    }

    return result_head;
}

/*
 * 函数名: print_transfer_results
 * 功能: 打印换乘方案列表（最多显示5个）
 * 参数: results - 换乘方案链表头指针
 * 显示内容: 每个方案包含第一程、换乘信息、第二程、总计信息
 */
void print_transfer_results(TransferResult *results) {
    if (results == NULL) {
        printf("\n未找到合适的换乘方案!\n");
        return;
    }

    printf("\n换乘方案（最多显示5个）:\n");
    print_separator();

    TransferResult *p = results;
    int count = 0;

    while (p != NULL && count < 5) {
        count++;
        printf("\n【方案 %d】\n", count);

        /* 第一程信息 */
        printf("第一程: %s  %s -> %s\n",
               p->first_train->train_id,
               p->first_train->stations[p->first_from_index].station_name,
               p->first_train->stations[p->first_to_index].station_name);
        printf("  发车: %s  到达: %s  时长: %d分钟  票价: ¥%.1f\n",
               p->first_train->stations[p->first_from_index].departure_time,
               p->first_train->stations[p->first_to_index].departure_time,
               p->first_train->stations[p->first_to_index].duration_from_start -
               p->first_train->stations[p->first_from_index].duration_from_start,
               p->first_price);

        /* 换乘信息 */
        printf("换乘站: %s  等待时间: %d分钟 (%d小时%d分钟)\n",
               p->first_train->stations[p->first_to_index].station_name,
               p->transfer_wait_time,
               p->transfer_wait_time / 60,
               p->transfer_wait_time % 60);

        /* 第二程信息 */
        printf("第二程: %s  %s -> %s\n",
               p->second_train->train_id,
               p->second_train->stations[p->second_from_index].station_name,
               p->second_train->stations[p->second_to_index].station_name);
        printf("  发车: %s  到达: %s  时长: %d分钟  票价: ¥%.1f\n",
               p->second_train->stations[p->second_from_index].departure_time,
               p->second_train->stations[p->second_to_index].departure_time,
               p->second_train->stations[p->second_to_index].duration_from_start -
               p->second_train->stations[p->second_from_index].duration_from_start,
               p->second_price);

        /* 总计信息 */
        print_separator();
        printf("总时长: %d分钟 (%d小时%d分钟)  总票价: ¥%.1f  席别: %s  余票: %d\n",
               p->total_duration,
               p->total_duration / 60,
               p->total_duration % 60,
               p->total_price,
               get_seat_class_name(p->seat_class),
               p->available_tickets);
        print_separator();

        p = p->next;
    }

    if (p != NULL) {
        printf("\n（还有更多方案，已省略...）\n");
    }
}

/*
 * 函数名: free_transfer_results
 * 功能: 释放换乘方案链表内存
 * 参数: head - 换乘方案链表头指针
 * 说明: 仅释放方案节点，不释放车次节点（车次节点在ticket_head中）
 */
void free_transfer_results(TransferResult *head) {
    TransferResult *p = head;
    while (p != NULL) {
        TransferResult *temp = p;
        p = p->next;
        free(temp);
    }
}

/*
 * 函数名: sort_transfer_by_duration
 * 功能: 按总时长对换乘方案进行升序排序
 * 算法: 冒泡排序（链表版本）
 * 参数: head - 换乘方案链表头指针的地址
 * 时间复杂度: O(n²)
 * 说明: 通过交换节点内所有字段实现排序
 */
void sort_transfer_by_duration(TransferResult **head) {
    if (*head == NULL || (*head)->next == NULL) {
        return;
    }

    int swapped;
    TransferResult *p, *q = NULL;

    do {
        swapped = 0;
        p = *head;

        while (p->next != q) {
            if (p->total_duration > p->next->total_duration) {
                /* 交换所有字段 */
                TicketNode *temp_t1 = p->first_train;
                TicketNode *temp_t2 = p->second_train;
                int temp_fi1 = p->first_from_index;
                int temp_ti1 = p->first_to_index;
                int temp_fi2 = p->second_from_index;
                int temp_ti2 = p->second_to_index;
                float temp_p1 = p->first_price;
                float temp_p2 = p->second_price;
                int temp_wait = p->transfer_wait_time;
                int temp_dur = p->total_duration;
                float temp_price = p->total_price;
                int temp_class = p->seat_class;
                int temp_avail = p->available_tickets;

                p->first_train = p->next->first_train;
                p->second_train = p->next->second_train;
                p->first_from_index = p->next->first_from_index;
                p->first_to_index = p->next->first_to_index;
                p->second_from_index = p->next->second_from_index;
                p->second_to_index = p->next->second_to_index;
                p->first_price = p->next->first_price;
                p->second_price = p->next->second_price;
                p->transfer_wait_time = p->next->transfer_wait_time;
                p->total_duration = p->next->total_duration;
                p->total_price = p->next->total_price;
                p->seat_class = p->next->seat_class;
                p->available_tickets = p->next->available_tickets;

                p->next->first_train = temp_t1;
                p->next->second_train = temp_t2;
                p->next->first_from_index = temp_fi1;
                p->next->first_to_index = temp_ti1;
                p->next->second_from_index = temp_fi2;
                p->next->second_to_index = temp_ti2;
                p->next->first_price = temp_p1;
                p->next->second_price = temp_p2;
                p->next->transfer_wait_time = temp_wait;
                p->next->total_duration = temp_dur;
                p->next->total_price = temp_price;
                p->next->seat_class = temp_class;
                p->next->available_tickets = temp_avail;

                swapped = 1;
            }
            p = p->next;
        }
        q = p;
    } while (swapped);
}

/*
 * 函数名: sort_transfer_by_price
 * 功能: 按总价格对换乘方案进行升序排序
 * 算法: 冒泡排序（链表版本）
 * 参数: head - 换乘方案链表头指针的地址
 * 时间复杂度: O(n²)
 * 说明: 通过交换节点内所有字段实现排序
 */
void sort_transfer_by_price(TransferResult **head) {
    if (*head == NULL || (*head)->next == NULL) {
        return;
    }

    int swapped;
    TransferResult *p, *q = NULL;

    do {
        swapped = 0;
        p = *head;

        while (p->next != q) {
            if (p->total_price > p->next->total_price) {
                /* 交换所有字段 */
                TicketNode *temp_t1 = p->first_train;
                TicketNode *temp_t2 = p->second_train;
                int temp_fi1 = p->first_from_index;
                int temp_ti1 = p->first_to_index;
                int temp_fi2 = p->second_from_index;
                int temp_ti2 = p->second_to_index;
                float temp_p1 = p->first_price;
                float temp_p2 = p->second_price;
                int temp_wait = p->transfer_wait_time;
                int temp_dur = p->total_duration;
                float temp_price = p->total_price;
                int temp_class = p->seat_class;
                int temp_avail = p->available_tickets;

                p->first_train = p->next->first_train;
                p->second_train = p->next->second_train;
                p->first_from_index = p->next->first_from_index;
                p->first_to_index = p->next->first_to_index;
                p->second_from_index = p->next->second_from_index;
                p->second_to_index = p->next->second_to_index;
                p->first_price = p->next->first_price;
                p->second_price = p->next->second_price;
                p->transfer_wait_time = p->next->transfer_wait_time;
                p->total_duration = p->next->total_duration;
                p->total_price = p->next->total_price;
                p->seat_class = p->next->seat_class;
                p->available_tickets = p->next->available_tickets;

                p->next->first_train = temp_t1;
                p->next->second_train = temp_t2;
                p->next->first_from_index = temp_fi1;
                p->next->first_to_index = temp_ti1;
                p->next->second_from_index = temp_fi2;
                p->next->second_to_index = temp_ti2;
                p->next->first_price = temp_p1;
                p->next->second_price = temp_p2;
                p->next->transfer_wait_time = temp_wait;
                p->next->total_duration = temp_dur;
                p->next->total_price = temp_price;
                p->next->seat_class = temp_class;
                p->next->available_tickets = temp_avail;

                swapped = 1;
            }
            p = p->next;
        }
        q = p;
    } while (swapped);
}
