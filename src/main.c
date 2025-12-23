/*
 * ==============================================================================
 * 高铁订票管理系统 - 主程序模块
 *
 * 功能: 系统主入口，负责用户交互和功能调度
 * 包含: 主菜单显示、用户输入处理、功能模块调用
 * ==============================================================================
 */

#include "train_booking.h"

/* ==================== 函数声明 ==================== */
void show_main_menu(void);              /* 显示主菜单 */
void handle_query_tickets(void);        /* 处理查询车票 */
void handle_book_tickets(void);         /* 处理预订车票 */
void handle_reschedule_tickets(void);   /* 处理改签订单 */
void handle_refund_tickets(void);       /* 处理退票 */
void handle_view_orders(void);          /* 处理查询订单 */
void handle_waiting_list(void);         /* 处理候补订单管理 */
void handle_passenger_management(void); /* 处理乘车人管理 */
void handle_view_all_tickets(void);     /* 处理查看所有车次 */
void handle_account_management(void);   /* 处理账号登录/注册 */
void print_orders_list(OrderNode *head);/* 打印订单列表 */

/*
 * 函数名: main
 * 功能: 系统主函数，程序入口
 * 流程:
 *   1. 初始化随机数种子（用于生成订单号）
 *   2. 从文件加载车次数据
 *   3. 进入主循环，显示菜单并处理用户选择
 *   4. 退出时释放所有动态分配的内存
 * 返回值: 0-正常退出
 */
int main(void) {
    int choice;  /* 用户选择的菜单项编号 */

    /* ========== 系统初始化 ========== */
    /* 初始化随机数种子，用于生成唯一订单号 */
    srand((unsigned int)time(NULL));
    init_console();

    /* 从trains.txt文件加载车次数据到链表 */
    printf("正在加载车票信息...\n");
    if (load_tickets_from_file("data/trains.txt") <= 0) {
        /* 加载失败时给出警告，但允许系统继续运行 */
        printf("警告: 未能加载车票信息，系统将以空数据启动。\n");
        pause_screen();
    }

    /* 加载本地持久化数据（订单/候补/乘车人/用户） */
    printf("正在加载本地业务数据...\n");
    if (load_all_data() != 0) {
        printf("警告: 业务数据加载失败（可能文件损坏），系统将继续运行。\n");
        pause_screen();
    }

    /* ========== 主事件循环 ========== */
    while (1) {
        /* 清屏并显示系统标题和主菜单 */
        clear_screen();
        print_header();
        show_main_menu();

        /* 获取用户输入（限制范围1-10，自动验证） */
        choice = get_int_input("请选择功能 (0-10): ", 0, 10);

        /* 根据用户选择调用相应功能模块 */
        switch (choice) {
            case 0:  /* 账号：登录/注册/登出 */
                handle_account_management();
                break;
            case 1:  /* 查询车票：支持多席别、中途站、模糊匹配 */
                handle_query_tickets();
                break;
            case 2:  /* 预订车票：乘车人选择、座位分配、订单创建 */
                handle_book_tickets();
                break;
            case 3:  /* 改签订单：原子性操作、多退少补 */
                handle_reschedule_tickets();
                break;
            case 4:  /* 退票：支持订单号或手机号双方式 */
                handle_refund_tickets();
                break;
            case 5:  /* 查询订单：根据手机号查询所有订单 */
                handle_view_orders();
                break;
            case 6:  /* 候补订单管理：查看、添加、取消 */
                handle_waiting_list();
                break;
            case 7:  /* 乘车人管理：添加、删除、查看 */
                handle_passenger_management();
                break;
            case 8:  /* 查看所有车次：显示完整车次信息 */
                handle_view_all_tickets();
                break;
            case 9:  /* 查看所有订单：系统管理员功能 */
                if (!is_logged_in()) {
                    printf("错误: 请先登录。\n");
                    pause_screen();
                    break;
                }
                {
                    UserNode *u = find_user_by_phone(current_user_phone);
                    if (u == NULL || strcmp(u->username, "admin") != 0) {
                        printf("错误: 该功能仅管理员可用（用户名需为 admin）。\n");
                        pause_screen();
                        break;
                    }
                }
                clear_screen();
                print_all_orders();
                pause_screen();
                break;
            case 10:  /* 退出系统：释放所有内存并安全退出 */
                if (confirm_action("确认退出系统?")) {
                    printf("\n正在退出系统...\n");
                    save_all_data();
                    /* 释放所有动态分配的内存，防止内存泄漏 */
                    free_tickets();        /* 释放车票链表 */
                    free_orders();         /* 释放订单链表 */
                    free_waiting_orders(); /* 释放候补订单链表 */
                    free_users();          /* 释放用户链表 */
                    free_passengers();     /* 释放乘车人链表 */
                    printf("感谢使用！再见！\n");
                    return 0;
                }
                break;
        }
    }

    return 0;  /* 正常退出（实际上不会执行到这里） */
}

/*
 * 函数名: show_main_menu
 * 功能: 显示主菜单
 */
void show_main_menu(void) {
    printf("\n          【主菜单】\n");
    print_separator();
    printf("  0. 用户登录/注册\n");
    printf("  1. 查询车票\n");
    printf("  2. 预订车票\n");
    printf("  3. 改签订单\n");
    printf("  4. 退票\n");
    printf("  5. 查询订单\n");
    printf("  6. 候补订单管理\n");
    printf("  7. 乘车人管理\n");
    printf("  8. 查看所有车次信息\n");
    printf("  9. 查看所有订单(管理员)\n");
    printf("  10. 退出系统\n");
    print_separator();
}

/*
 * 函数名: handle_account_management
 * 功能: 账号管理（注册/登录/登出）
 * 说明: 为工程质量引入真正的“登录态”，用于约束订票/订单/候补/乘车人等操作。
 */
void handle_account_management(void) {
    int choice;
    char phone[MAX_PHONE_LEN];
    char username[MAX_NAME_LEN];
    char password1[MAX_NAME_LEN];
    char password2[MAX_NAME_LEN];

    clear_screen();
    printf("\n========== 账号管理 ==========\n");

    if (is_logged_in()) {
        UserNode *u = find_user_by_phone(current_user_phone);
        printf("当前登录: %s", current_user_phone);
        if (u != NULL && u->username[0] != '\0') {
            printf(" (%s)\n", u->username);
        } else {
            printf("\n");
        }
    } else {
        printf("当前未登录\n");
    }

    print_separator();
    printf("1. 注册\n");
    printf("2. 登录\n");
    printf("3. 登出\n");
    printf("4. 返回主菜单\n");
    print_separator();

    choice = get_int_input("请选择 (1-4, 输入0返回): ", 0, 4);
    if (choice == 0 || choice == 4) {
        return;
    }

    switch (choice) {
        case 1: { /* 注册 */
            printf("\n请输入手机号 (11位数字)");
            if (!safe_input_with_exit(phone, sizeof(phone), "输入0返回")) {
                printf("已取消操作。\n");
                pause_screen();
                return;
            }
            trim_string(phone);
            if (!validate_phone(phone)) {
                printf("错误: 手机号格式无效!\n");
                pause_screen();
                return;
            }

            printf("请输入用户名");
            if (!safe_input_with_exit(username, sizeof(username), "输入0返回")) {
                printf("已取消操作。\n");
                pause_screen();
                return;
            }
            trim_string(username);

            printf("请输入密码(至少4位)");
            if (!safe_input_with_exit(password1, sizeof(password1), "输入0返回")) {
                printf("已取消操作。\n");
                pause_screen();
                return;
            }
            trim_string(password1);

            printf("请再次输入密码");
            if (!safe_input_with_exit(password2, sizeof(password2), "输入0返回")) {
                printf("已取消操作。\n");
                pause_screen();
                return;
            }
            trim_string(password2);

            if (strcmp(password1, password2) != 0) {
                printf("错误: 两次输入的密码不一致!\n");
                pause_screen();
                return;
            }

            if (user_register(username, password1, phone) == 0) {
                printf("\n注册成功!\n");
                save_all_data();
                /* 注册后默认自动登录 */
                if (user_login(phone, password1) == 0) {
                    printf("已自动登录: %s\n", phone);
                }
                save_all_data();
            }

            pause_screen();
            return;
        }

        case 2: { /* 登录 */
            printf("\n请输入手机号 (11位数字)");
            if (!safe_input_with_exit(phone, sizeof(phone), "输入0返回")) {
                printf("已取消操作。\n");
                pause_screen();
                return;
            }
            trim_string(phone);

            printf("请输入密码");
            if (!safe_input_with_exit(password1, sizeof(password1), "输入0返回")) {
                printf("已取消操作。\n");
                pause_screen();
                return;
            }
            trim_string(password1);

            if (user_login(phone, password1) == 0) {
                printf("\n登录成功!\n");
                save_all_data();
            }

            pause_screen();
            return;
        }

        case 3: { /* 登出 */
            if (!is_logged_in()) {
                printf("\n当前未登录。\n");
            } else {
                user_logout();
                printf("\n已登出。\n");
            }
            pause_screen();
            return;
        }
    }
}

/*
 * 函数名: handle_query_tickets
 * 功能: 处理查询车票功能
 * 流程:
 *   1. 输入出发站、到达站、席别、票数
 *   2. 调用query_tickets()查询车票
 *   3. 无直达时询问是否查询换乘方案
 *   4. 有结果时提供多维度排序选项
 * 特性: 支持模糊匹配、中途站查询、随时退出
 */
void handle_query_tickets(void) {
    char from[MAX_NAME_LEN], to[MAX_NAME_LEN];  /* 出发站和到达站 */
    int ticket_count, sort_choice, seat_class;  /* 票数、排序方式、席别 */

    clear_screen();
    printf("\n========== 查询车票 ==========\n");

    /* ========== 第1步：输入查询条件 ========== */
    /* 输入出发站（支持模糊匹配，如"上海"匹配"上海虹桥"） */
    printf("请输入出发站");
    if (!safe_input_with_exit(from, sizeof(from), "输入0返回")) {
        printf("已取消操作。\n");
        pause_screen();
        return;
    }
    trim_string(from);  /* 去除首尾空格 */

    /* 输入到达站 */
    printf("请输入到达站");
    if (!safe_input_with_exit(to, sizeof(to), "输入0返回")) {
        printf("已取消操作。\n");
        pause_screen();
        return;
    }
    trim_string(to);

    /* 选择席别（1-商务座 2-一等座 3-二等座） */
    printf("\n选择席别:\n");
    printf("1. 商务座\n");
    printf("2. 一等座\n");
    printf("3. 二等座\n");
    seat_class = get_int_input("请选择 (1-3, 输入0返回): ", 0, 3);
    if (seat_class == 0) {
        printf("已取消操作。\n");
        pause_screen();
        return;
    }

    /* 输入需要的票数（1-10张） */
    ticket_count = get_int_input("请输入需要的票数 (1-10, 输入0返回): ", 0, 10);
    if (ticket_count == 0) {
        printf("已取消操作。\n");
        pause_screen();
        return;
    }

    /* ========== 第2步：查询直达车次 ========== */
    /* 调用query_tickets()遍历车票链表，查找满足条件的车次 */
    QueryResult *results = query_tickets(from, to, ticket_count, seat_class);

    /* ========== 第3步：无直达时查询换乘方案 ========== */
    if (results == NULL) {
        printf("\n未找到符合条件的直达车次!\n");

        /* 询问用户是否查询换乘方案 */
        printf("是否查询换乘方案? (Y/N): ");
        char choice[10];
        safe_input(choice, sizeof(choice));

        if (choice[0] == 'Y' || choice[0] == 'y') {
            printf("\n正在搜索换乘方案，请稍候...\n");
            /* 调用换乘查询算法（O(n²×m)复杂度） */
            TransferResult *transfer_results = query_transfer_tickets(from, to, ticket_count, seat_class);

            if (transfer_results != NULL) {
                /* 换乘方案排序选项 */
                printf("\n排序方式:\n");
                printf("1. 按总时长排序\n");
                printf("2. 按总价格排序\n");
                printf("3. 不排序\n");

                int transfer_sort = get_int_input("请选择 (1-3, 输入0跳过): ", 0, 3);

                /* 根据用户选择排序 */
                if (transfer_sort == 1) {
                    sort_transfer_by_duration(&transfer_results);
                } else if (transfer_sort == 2) {
                    sort_transfer_by_price(&transfer_results);
                }

                /* 显示换乘方案列表 */
                print_transfer_results(transfer_results);

                /* 释放换乘结果链表内存 */
                free_transfer_results(transfer_results);
            } else {
                printf("\n抱歉，也未找到合适的换乘方案!\n");
            }
        }

        pause_screen();
        return;
    }

    /* ========== 第4步：直达车次排序 ========== */
    /* 提供三种排序方式供用户选择 */
    printf("\n排序方式:\n");
    printf("1. 按运行时长排序\n");
    printf("2. 按发车时间排序\n");
    printf("3. 按价格排序\n");
    printf("4. 不排序\n");

    sort_choice = get_int_input("请选择 (1-4, 输入0返回): ", 0, 4);

    /* 执行排序（冒泡排序算法） */
    if (sort_choice == 0) {
        printf("已取消排序。\n");
    } else if (sort_choice == 1) {
        sort_by_duration(&results);      /* 按时长升序 */
    } else if (sort_choice == 2) {
        sort_by_time(&results);          /* 按发车时间升序 */
    } else if (sort_choice == 3) {
        sort_by_price(&results);         /* 按价格升序 */
    }

    /* ========== 第5步：显示结果并清理 ========== */
    print_query_results(results);        /* 显示查询结果表格 */

    free_query_results(results);         /* 释放查询结果链表 */

    pause_screen();
}

/*
 * 函数名: handle_book_tickets
 * 功能: 处理预订车票功能
 * 流程:
 *   1. 输入手机号（验证格式）
 *   2. 查询车票，无票时可加入候补
 *   3. 选择车次和乘车人
 *   4. 选择座位偏好
 *   5. 确认订单并扣票
 *   6. 为每位乘客分配座位号
 * 特性: 强制选择乘车人、智能选座、订单确认机制
 */
void handle_book_tickets(void) {
    char from[MAX_NAME_LEN], to[MAX_NAME_LEN];    /* 出发站、到达站 */
    char train_id[MAX_TRAIN_ID];  /* 车次号 */
    int ticket_count, seat_class;   /* 票数、席别 */
    float ticket_price = 0.0;       /* 单张票价 */

    clear_screen();
    printf("\n========== 预订车票 ==========\n");

    /* 工程化：订票必须处于登录态，手机号来自当前用户 */
    if (!is_logged_in()) {
        printf("错误: 请先在【0. 用户登录/注册】中登录，再进行订票。\n");
        pause_screen();
        return;
    }
    const char *phone = current_user_phone;

    /* ========== 第2步：输入行程信息 ========== */
    printf("请输入出发站");
    if (!safe_input_with_exit(from, sizeof(from), "输入0返回")) {
        printf("已取消操作。\n");
        pause_screen();
        return;
    }
    trim_string(from);

    printf("请输入到达站");
    if (!safe_input_with_exit(to, sizeof(to), "输入0返回")) {
        printf("已取消操作。\n");
        pause_screen();
        return;
    }
    trim_string(to);

    /* 选择席别 */
    printf("\n选择席别:\n");
    printf("1. 商务座\n");
    printf("2. 一等座\n");
    printf("3. 二等座\n");
    seat_class = get_int_input("请选择 (1-3, 输入0返回): ", 0, 3);
    if (seat_class == 0) {
        printf("已取消操作。\n");
        pause_screen();
        return;
    }

    ticket_count = get_int_input("请输入需要的票数 (1-10, 输入0返回): ", 0, 10);
    if (ticket_count == 0) {
        printf("已取消操作。\n");
        pause_screen();
        return;
    }

    /* ========== 第3步：查询车票 ========== */
    QueryResult *results = query_tickets(from, to, ticket_count, seat_class);

    /* ========== 第4步：无票时提供候补选项 ========== */
    if (results == NULL) {
        printf("\n未找到符合条件的车次!\n");
        printf("是否加入候补订单? (Y/N): ");

        char choice[10];
        safe_input(choice, sizeof(choice));

        if (choice[0] == 'Y' || choice[0] == 'y') {
            /* 手动输入想要候补的车次号 */
            printf("请输入想要候补的车次号");
            if (!safe_input_with_exit(train_id, sizeof(train_id), "输入0取消")) {
                printf("已取消候补。\n");
                pause_screen();
                return;
            }
            trim_string(train_id);

            /* ========== 候补一致性：把模糊站名解析为该车次的完整站名 ========== */
            TicketNode *train = ticket_head;
            while (train != NULL && strcmp(train->train_id, train_id) != 0) {
                train = train->next;
            }

            if (train == NULL) {
                printf("\n错误: 未找到车次号 %s，请先确认车次是否存在。\n", train_id);
                pause_screen();
                return;
            }

            int from_idx = -1, to_idx = -1;
            int best_from_score = 0, best_to_score = 0;

            for (int si = 0; si < train->station_count; si++) {
                int score = match_station(train->stations[si].station_name, from);
                if (score > best_from_score) {
                    best_from_score = score;
                    from_idx = si;
                }
            }

            if (from_idx >= 0) {
                for (int si = from_idx + 1; si < train->station_count; si++) {
                    int score = match_station(train->stations[si].station_name, to);
                    if (score > best_to_score) {
                        best_to_score = score;
                        to_idx = si;
                    }
                }
            }

            if (from_idx < 0 || to_idx < 0) {
                printf("\n错误: 该车次不包含指定区间（或站名过于模糊）。\n");
                printf("提示: 请尽量输入更完整的站名（例如“上海虹桥”而不是“上海”）。\n");
                pause_screen();
                return;
            }

            const char *actual_from = train->stations[from_idx].station_name;
            const char *actual_to = train->stations[to_idx].station_name;

            /* 创建候补订单并插入有序链表（使用完整站名，方便退票后自动转正匹配） */
            WaitingNode *waiting = create_waiting_order(phone, train_id, actual_from, actual_to, ticket_count, seat_class);
            if (waiting != NULL) {
                insert_waiting_order(waiting);  /* 按时间有序插入 */
                printf("\n候补订单已创建!\n");
                printf("手机号: %s\n", phone);
                printf("车次: %s\n", train_id);
                printf("席别: %s\n", get_seat_class_name(seat_class));
                printf("区间: %s -> %s\n", actual_from, actual_to);
                printf("票数: %d\n", ticket_count);
                save_all_data();
            }
        }

        pause_screen();
        return;
    }

    /* ========== 第5步：显示结果并选择车次 ========== */
    print_query_results(results);

    printf("\n请输入要预订的车次号");
    if (!safe_input_with_exit(train_id, sizeof(train_id), "输入0返回")) {
        printf("已取消操作。\n");
        free_query_results(results);
        pause_screen();
        return;
    }
    trim_string(train_id);

    /* ========== 第6步：验证车次并获取价格 ========== */
    /* 遍历查询结果，验证用户输入的车次号是否在结果中 */
    QueryResult *p = results;
    int found = 0;
    char actual_from[MAX_NAME_LEN], actual_to[MAX_NAME_LEN];

    while (p != NULL) {
        if (strcmp(p->ticket->train_id, train_id) == 0) {
            found = 1;
            ticket_price = p->price;  /* 获取该席别的票价 */
            /* 保存完整的站名（防止模糊匹配导致的站名不一致） */
            strcpy(actual_from, p->ticket->stations[p->from_index].station_name);
            strcpy(actual_to, p->ticket->stations[p->to_index].station_name);
            break;
        }
        p = p->next;
    }

    if (!found) {
        printf("错误: 车次号不在查询结果中!\n");
        free_query_results(results);
        pause_screen();
        return;
    }

    /* ========== 第7步：选择乘车人（订票前必须） ========== */
    printf("\n========== 选择乘车人 ==========\n");
    printf("请先选择 %d 位乘车人\n", ticket_count);

    /* 获取该用户的乘车人列表 */
    PassengerNode *passengers = get_user_passengers(phone);

    /* 检查用户是否已添加乘车人 */
    if (passengers == NULL) {
        printf("\n您还没有添加乘车人！\n");
        printf("请先去【主菜单 -> 7. 乘车人管理】添加乘车人后再订票。\n");
        free_query_results(results);
        pause_screen();
        return;
    }

    /* 显示用户的乘车人列表 */
    printf("\n您的乘车人列表:\n");
    print_passengers(passengers);

    /* ========== 第8步：选择座位偏好 ========== */
    printf("\n请选择座位偏好:\n");
    printf("1. 靠窗\n");
    printf("2. 过道\n");
    printf("3. 任意\n");
    int seat_preference = get_int_input("请选择 (1-3, 输入0取消): ", 0, 3);

    if (seat_preference == 0) {
        printf("已取消订票。\n");
        /* 释放临时乘车人列表内存 */
        while (passengers != NULL) {
            PassengerNode *temp = passengers;
            passengers = passengers->next;
            free(temp);
        }
        free_query_results(results);
        pause_screen();
        return;
    }

    /* ========== 第9步：为每张票选择乘车人 ========== */
    char selected_passengers[10][MAX_ID_CARD_LEN];  /* 保存选中的乘车人身份证号 */
    char selected_names[10][MAX_NAME_LEN];          /* 保存选中的乘车人姓名 */
    int i;

    printf("\n开始选择乘车人（需选择 %d 位）:\n", ticket_count);
    for (i = 0; i < ticket_count; i++) {
        char passenger_id[MAX_ID_CARD_LEN];

        while (1) {
            printf("\n第 %d 张票 - 请输入乘车人身份证号 (输入0取消订票): ", i + 1);
            if (!safe_input_with_exit(passenger_id, sizeof(passenger_id), "")) {
                printf("已取消订票。\n");
                /* 释放临时乘车人列表 */
                while (passengers != NULL) {
                    PassengerNode *temp = passengers;
                    passengers = passengers->next;
                    free(temp);
                }
                free_query_results(results);
                pause_screen();
                return;
            }
            trim_string(passenger_id);

            /* 在乘车人列表中查找该身份证号 */
            PassengerNode *p_temp = passengers;
            PassengerNode *selected = NULL;
            while (p_temp != NULL) {
                if (strcmp(p_temp->id_card, passenger_id) == 0) {
                    selected = p_temp;
                    break;
                }
                p_temp = p_temp->next;
            }

            /* 验证是否找到该乘车人 */
            if (selected == NULL) {
                printf("错误: 未找到该身份证号的乘车人，请重新输入!\n");
                continue;
            }

            /* 保存选中的乘车人信息 */
            strcpy(selected_passengers[i], selected->id_card);
            strcpy(selected_names[i], selected->name);
            printf("已选择: %s (%s)\n", selected->name, selected->id_card);
            break;
        }
    }

    /* 释放临时乘车人列表 */
    while (passengers != NULL) {
        PassengerNode *temp = passengers;
        passengers = passengers->next;
        free(temp);
    }

    /* ========== 第10步：显示订单摘要，让用户确认 ========== */
    printf("\n========== 订单确认 ==========\n");
    printf("车次: %s\n", train_id);
    printf("席别: %s\n", get_seat_class_name(seat_class));
    printf("区间: %s -> %s\n", actual_from, actual_to);
    printf("座位偏好: %s\n", get_seat_preference_name(seat_preference));
    printf("票数: %d 张\n", ticket_count);
    printf("单价: ¥%.1f\n", ticket_price);
    printf("总价: ¥%.1f\n", ticket_price * ticket_count);
    printf("\n乘车人:\n");
    for (i = 0; i < ticket_count; i++) {
        printf("  %d. %s (%s)\n", i + 1, selected_names[i], selected_passengers[i]);
    }
    print_separator();

    /* 用户最终确认 */
    if (!confirm_action("确认提交订单?")) {
        printf("已取消订票。\n");
        free_query_results(results);
        pause_screen();
        return;
    }

    /* ========== 第11步：创建订单并扣票（原子性操作） ========== */
    /* 创建订单节点（使用完整站名） */
    OrderNode *order = create_order(phone, train_id, actual_from, actual_to, ticket_count, seat_class, ticket_price);

    if (order == NULL) {
        printf("错误: 订单创建失败!\n");
        free_query_results(results);
        pause_screen();
        return;
    }

    /* 更新车票余票数量（使用完整站名，扣减区间内所有站点的余票） */
    if (update_ticket_count(train_id, actual_from, actual_to, ticket_count, seat_class) != 0) {
        printf("错误: 车票更新失败!\n");
        free(order);  /* 回滚：释放已创建的订单 */
        free_query_results(results);
        pause_screen();
        return;
    }

    /* 插入订单到订单链表 */
    insert_order(order);

    /* ========== 第12步：为每位乘客分配座位号并关联到订单 ========== */
    for (i = 0; i < ticket_count; i++) {
        char seat_num[10];
        /* 根据席别和用户偏好自动分配座位号 */
        allocate_seat(seat_num, seat_class, i + 1, seat_preference);

        /* 将乘车人信息和座位号添加到订单 */
        add_passenger_to_order(order, selected_names[i], selected_passengers[i], seat_num);
    }

    /* ========== 第13步：显示订单详情并提示保存 ========== */
    printf("\n========== 订票成功! ==========\n");
    print_separator();
    print_order(order);         /* 显示完整订单信息（包含乘车人和座位号） */
    print_separator();
    printf("\n请保存订单号以便查询和退票。\n");

    free_query_results(results);  /* 释放查询结果链表 */
    save_all_data();
    pause_screen();
}

/*
 * 函数名: process_refund
 * 功能: 执行退票的核心逻辑（辅助函数）
 * 参数: order_id - 订单号
 * 返回: 0-成功, -1-失败
 * 流程:
 *   1. 查找订单并显示
 *   2. 用户确认退票
 *   3. 恢复车票余票数量
 *   4. 删除订单
 *   5. 自动处理候补订单（触发候补转正）
 */
int process_refund(const char *order_id) {
    if (!is_logged_in()) {
        printf("错误: 请先登录!\n");
        return -1;
    }

    /* ========== 第1步：查找订单 ========== */
    OrderNode *order = find_order_by_id(order_id);

    if (order == NULL) {
        printf("错误: 未找到该订单!\n");
        return -1;
    }

    if (strcmp(order->phone, current_user_phone) != 0) {
        printf("错误: 无权限退票该订单!\n");
        return -1;
    }

    /* 显示订单详细信息供用户确认 */
    print_order(order);

    /* ========== 第2步：用户确认退票 ========== */
    if (!confirm_action("\n确认退票?")) {
        printf("已取消退票操作。\n");
        return -1;
    }

    /* ========== 第3步：恢复车票余票数量 ========== */
    /* 退票是扣减负数票数，相当于增加余票 */
    if (update_ticket_count(order->train_id, order->from_station,
                           order->to_station, -order->ticket_count, order->seat_class) != 0) {
        printf("错误: 车票更新失败!\n");
        return -1;
    }

    /* ========== 第4步：保存订单信息用于候补处理 ========== */
    /* 必须在删除订单前保存，因为删除后order指针失效 */
    char train_id[MAX_TRAIN_ID], from[MAX_NAME_LEN], to[MAX_NAME_LEN];
    int seat_class;
    strcpy(train_id, order->train_id);
    strcpy(from, order->from_station);
    strcpy(to, order->to_station);
    seat_class = order->seat_class;

    /* 从订单链表中删除订单节点 */
    if (delete_order(order_id) != 0) {
        printf("错误: 订单删除失败!\n");
        return -1;
    }

    printf("\n退票成功!\n");

    /* ========== 第5步：自动处理候补订单 ========== */
    /* 遍历候补链表，按时间顺序将符合条件的候补订单转为正式订单 */
    printf("正在检查候补订单...\n");
    process_waiting_orders(train_id, from, to, seat_class);
    save_all_data();

    return 0;
}

/*
 * 函数名: handle_refund_tickets
 * 功能: 处理退票功能（支持订单号或手机号两种方式）
 * 流程:
 *   1. 选择退票方式（订单号/手机号）
 *   2. 方式1：直接输入订单号退票
 *   3. 方式2：输入手机号，从订单列表中选择
 * 特性: 双方式退票、列表选择、候补自动转正
 */
void handle_refund_tickets(void) {
    int choice;  /* 退票方式选择 */
    char input[MAX_PHONE_LEN];  /* 用户输入（订单号或手机号） */

    clear_screen();
    printf("\n========== 退票 ==========\n");

    if (!is_logged_in()) {
        printf("错误: 请先在【0. 用户登录/注册】中登录。\n");
        pause_screen();
        return;
    }

    printf("请选择退票方式:\n");
    printf("  1. 按订单号退票（仅本人）\n");
    printf("  2. 从我的订单列表选择\n");
    print_separator();

    choice = get_int_input("请选择 (1-2, 输入0返回): ", 0, 2);

    if (choice == 0) {
        printf("已取消操作。\n");
        pause_screen();
        return;
    }

    if (choice == 1) {
        /* ========== 方式1：按订单号退票 ========== */
        printf("\n请输入订单号");
        if (!safe_input_with_exit(input, sizeof(input), "输入0返回")) {
            printf("已取消操作。\n");
            pause_screen();
            return;
        }
        trim_string(input);

        /* 直接调用退票核心逻辑 */
        process_refund(input);
        pause_screen();
    } else {
        /* ========== 方式2：从我的订单列表选择 ========== */
        OrderNode *orders = find_orders_by_phone(current_user_phone);

        if (orders == NULL) {
            printf("错误: 当前账号没有订单记录!\n");
            pause_screen();
            return;
        }

        /* ========== 显示订单列表供用户选择 ========== */
        printf("\n我的订单列表:\n");
        printf("序号  订单号                车次号      出发站          到达站          票数\n");
        print_separator();

        /* 遍历并显示所有订单，同时统计数量 */
        int count = 0;
        OrderNode *p = orders;
        while (p != NULL) {
            count++;
            printf("%-4d  %-20s  %-10s  %-14s  %-14s  %-4d\n",
                   count,
                   p->order_id,
                   p->train_id,
                   p->from_station,
                   p->to_station,
                   p->ticket_count);
            p = p->next;
        }
        print_separator();

        /* 让用户选择要退票的订单序号 */
        int selected = get_int_input("\n请输入要退票的订单序号 (0-取消): ", 0, count);

        if (selected == 0) {
            printf("已取消退票操作。\n");
            print_orders_list(orders);  /* 释放订单列表内存 */
            pause_screen();
            return;
        }

        /* ========== 找到选中的订单 ========== */
        p = orders;
        for (int i = 1; i < selected; i++) {
            p = p->next;
        }

        /* 保存订单号（必须在释放列表前保存） */
        char order_id[MAX_ORDER_ID];
        strcpy(order_id, p->order_id);

        /* 释放订单列表内存 */
        print_orders_list(orders);

        /* ========== 执行退票操作 ========== */
        printf("\n");
        process_refund(order_id);
        pause_screen();
    }
}

/*
 * 函数名: handle_view_orders
 * 功能: 处理查询订单功能（支持订单号或手机号两种查询方式）
 * 流程:
 *   1. 选择查询方式（订单号/手机号）
 *   2. 方式1：输入订单号，查找并显示单个订单
 *   3. 方式2：输入手机号，查找并显示该用户的所有订单
 * 特性: 双方式查询、灵活方便
 */
void handle_view_orders(void) {
    int choice;  /* 查询方式选择 */
    char input[MAX_ORDER_ID];  /* 用户输入（订单号或手机号，使用较大的缓冲区） */

    clear_screen();
    printf("\n========== 查询订单 ==========\n");

    if (!is_logged_in()) {
        printf("错误: 请先在【0. 用户登录/注册】中登录。\n");
        pause_screen();
        return;
    }

    printf("请选择查询方式:\n");
    printf("  1. 按订单号查询（仅本人）\n");
    printf("  2. 查看我的所有订单\n");
    print_separator();

    choice = get_int_input("请选择 (1-2, 输入0返回): ", 0, 2);

    if (choice == 0) {
        printf("已取消操作。\n");
        pause_screen();
        return;
    }

    if (choice == 1) {
        /* ========== 方式1：按订单号查询 ========== */
        printf("\n请输入订单号");
        if (!safe_input_with_exit(input, sizeof(input), "输入0返回")) {
            printf("已取消操作。\n");
            pause_screen();
            return;
        }
        trim_string(input);

        /* 查找订单 */
        OrderNode *order = find_order_by_id(input);

        if (order == NULL) {
            printf("\n错误: 未找到该订单!\n");
        } else {
            if (strcmp(order->phone, current_user_phone) != 0) {
                printf("\n错误: 无权限查看该订单!\n");
            } else {
                /* 显示订单详细信息 */
                print_order(order);
            }
        }

        pause_screen();
    } else {
        /* ========== 方式2：查看我的所有订单 ========== */
        OrderNode *orders = find_orders_by_phone(current_user_phone);

        /* 调用打印函数显示订单列表（无订单时显示提示） */
        print_orders_list(orders);

        pause_screen();
    }
}

/*
 * 函数名: handle_waiting_list
 * 功能: 处理候补订单管理
 * 流程:
 *   1. 显示候补管理子菜单
 *   2. 选项1：查看所有候补订单
 *   3. 选项2：查看我的候补订单（按手机号）
 *   4. 选项3：取消候补订单
 */
void handle_waiting_list(void) {
    int choice;  /* 子菜单选择 */

    clear_screen();
    printf("\n========== 候补订单管理 ==========\n");

    if (!is_logged_in()) {
        printf("错误: 请先在【0. 用户登录/注册】中登录。\n");
        pause_screen();
        return;
    }

    printf("1. 查看我的候补订单\n");
    printf("2. 取消候补订单\n");
    printf("3. 返回主菜单\n");
    print_separator();

    choice = get_int_input("请选择 (1-3, 输入0返回): ", 0, 3);

    if (choice == 0 || choice == 3) {
        return;  /* 返回主菜单 */
    }

    switch (choice) {
        case 1: {  /* ========== 查看我的候补订单 ========== */
            clear_screen();
            find_waiting_by_phone(current_user_phone);
            pause_screen();
            break;
        }

        case 2: {  /* ========== 取消候补订单 ========== */
            char train_id[MAX_TRAIN_ID];
            clear_screen();
            /* 先显示当前用户的候补订单列表 */
            find_waiting_by_phone(current_user_phone);

            /* 输入要取消的车次号 */
            printf("\n请输入要取消的车次号");
            if (!safe_input_with_exit(train_id, sizeof(train_id), "输入0返回")) {
                printf("已取消操作。\n");
                pause_screen();
                break;
            }
            trim_string(train_id);

            /* 从候补链表中删除该订单 */
            if (delete_waiting_by_phone_and_train(current_user_phone, train_id) == 0) {
                printf("\n候补订单已取消!\n");
                save_all_data();
            } else {
                printf("\n未找到该候补订单!\n");
            }
            pause_screen();
            break;
        }
    }
}

/*
 * 函数名: handle_view_all_tickets
 * 功能: 查看所有车次信息
 * 说明: 显示车票链表中所有车次的完整信息
 */
void handle_view_all_tickets(void) {
    clear_screen();
    printf("\n========== 所有车次信息 ==========\n");
    print_all_tickets();  /* 遍历车票链表并显示 */
    pause_screen();
}

/*
 * 函数名: handle_passenger_management
 * 功能: 处理乘车人管理
 * 流程:
 *   1. 显示乘车人管理子菜单
 *   2. 输入手机号作为用户标识
 *   3. 选项1：添加乘车人（含身份证验证）
 *   4. 选项2：删除乘车人
 *   5. 选项3：查看乘车人列表
 */
void handle_passenger_management(void) {
    int choice;  /* 子菜单选择 */
    char name[MAX_NAME_LEN], id_card[MAX_ID_CARD_LEN];

    clear_screen();
    printf("\n========== 乘车人管理 ==========\n");
    printf("1. 添加乘车人\n");
    printf("2. 删除乘车人\n");
    printf("3. 查看我的乘车人\n");
    printf("4. 返回主菜单\n");
    print_separator();

    choice = get_int_input("请选择 (1-4, 输入0返回): ", 0, 4);

    if (choice == 0 || choice == 4) {
        return;  /* 返回主菜单 */
    }

    if (!is_logged_in()) {
        printf("\n错误: 请先在【0. 用户登录/注册】中登录。\n");
        pause_screen();
        return;
    }
    const char *phone = current_user_phone;

    switch (choice) {
        case 1: {  /* ========== 添加乘车人 ========== */
            printf("\n请输入乘车人姓名");
            if (!safe_input_with_exit(name, sizeof(name), "输入0返回")) {
                printf("已取消操作。\n");
                pause_screen();
                break;
            }
            trim_string(name);

            /* 输入身份证号（必须符合GB 11643-1999标准） */
            printf("请输入身份证号 (18位)");
            if (!safe_input_with_exit(id_card, sizeof(id_card), "输入0返回")) {
                printf("已取消操作。\n");
                pause_screen();
                break;
            }
            trim_string(id_card);

            /* 添加乘车人到链表（函数内部会验证身份证号） */
            if (add_passenger(name, id_card, phone) == 0) {
                printf("\n乘车人添加成功!\n");
                printf("姓名: %s\n", name);
                printf("身份证号: %s\n", id_card);
                save_all_data();
            }
            pause_screen();
            break;
        }

        case 2: {  /* ========== 删除乘车人 ========== */
            /* 获取该用户的乘车人列表 */
            PassengerNode *passengers = get_user_passengers(phone);
            if (passengers == NULL) {
                printf("\n当前没有乘车人!\n");
                pause_screen();
                break;
            }

            /* 显示乘车人列表供用户选择 */
            print_passengers(passengers);

            printf("\n请输入要删除的身份证号");
            if (!safe_input_with_exit(id_card, sizeof(id_card), "输入0返回")) {
                printf("已取消操作。\n");
                /* 释放临时乘车人列表内存 */
                while (passengers != NULL) {
                    PassengerNode *temp = passengers;
                    passengers = passengers->next;
                    free(temp);
                }
                pause_screen();
                break;
            }
            trim_string(id_card);

            /* 释放临时列表内存 */
            while (passengers != NULL) {
                PassengerNode *temp = passengers;
                passengers = passengers->next;
                free(temp);
            }

            /* 从乘车人链表中删除 */
            if (delete_passenger(id_card) == 0) {
                printf("\n乘车人删除成功!\n");
                save_all_data();
            } else {
                printf("\n未找到该乘车人!\n");
            }
            pause_screen();
            break;
        }

        case 3: {  /* ========== 查看乘车人列表 ========== */
            PassengerNode *passengers = get_user_passengers(phone);
            print_passengers(passengers);  /* 显示或提示无乘车人 */

            /* 释放临时列表内存 */
            while (passengers != NULL) {
                PassengerNode *temp = passengers;
                passengers = passengers->next;
                free(temp);
            }

            pause_screen();
            break;
        }
    }
}

/*
 * 函数名: handle_reschedule_tickets
 * 功能: 处理改签订单
 * 流程:
 *   1. 输入订单号并查找订单
 *   2. 显示原订单信息
 *   3. 检查改签次数限制（最多1次）
 *   4. 输入新的出发站和到达站
 *   5. 查询符合条件的车次
 *   6. 选择新车次并执行改签
 * 特性: 原子性操作、多退少补、限制改签次数
 */
void handle_reschedule_tickets(void) {
    char order_id[MAX_ORDER_ID];                      /* 订单号 */
    char new_from[MAX_NAME_LEN], new_to[MAX_NAME_LEN]; /* 新的出发站、到达站 */
    char new_train_id[MAX_TRAIN_ID];                  /* 新的车次号 */
    int seat_class;                                    /* 席别（保持不变） */

    clear_screen();
    printf("\n========== 改签订单 ==========\n");

    if (!is_logged_in()) {
        printf("错误: 请先在【0. 用户登录/注册】中登录。\n");
        pause_screen();
        return;
    }

    /* ========== 第1步：输入订单号 ========== */
    printf("请输入订单号");
    if (!safe_input_with_exit(order_id, sizeof(order_id), "输入0返回")) {
        printf("已取消操作。\n");
        pause_screen();
        return;
    }
    trim_string(order_id);

    /* ========== 第2步：查找并显示订单 ========== */
    OrderNode *order = find_order_by_id(order_id);
    if (order == NULL) {
        printf("错误: 未找到该订单!\n");
        pause_screen();
        return;
    }

    if (strcmp(order->phone, current_user_phone) != 0) {
        printf("错误: 无权限改签该订单!\n");
        pause_screen();
        return;
    }

    /* 显示原订单信息供用户确认 */
    printf("\n原订单信息:\n");
    print_order(order);

    /* ========== 第3步：检查改签次数限制 ========== */
    if (order->reschedule_count >= 1) {
        printf("\n该订单已改签过，不能再次改签!\n");
        pause_screen();
        return;
    }

    /* 用户确认是否继续改签 */
    if (!confirm_action("\n确认改签?")) {
        printf("已取消改签。\n");
        pause_screen();
        return;
    }

    /* ========== 第4步：输入新的行程信息 ========== */
    printf("\n请输入新的出发站");
    if (!safe_input_with_exit(new_from, sizeof(new_from), "输入0返回")) {
        printf("已取消操作。\n");
        pause_screen();
        return;
    }
    trim_string(new_from);

    printf("请输入新的到达站");
    if (!safe_input_with_exit(new_to, sizeof(new_to), "输入0返回")) {
        printf("已取消操作。\n");
        pause_screen();
        return;
    }
    trim_string(new_to);

    /* 保留原订单的席别（改签不允许改变席别） */
    seat_class = order->seat_class;

    /* ========== 第5步：查询符合条件的车次 ========== */
    printf("\n正在查询符合条件的车次...\n");
    QueryResult *results = query_tickets(new_from, new_to, order->ticket_count, seat_class);

    if (results == NULL) {
        printf("\n未找到符合条件的车次!\n");
        pause_screen();
        return;
    }

    /* 显示查询结果供用户选择 */
    print_query_results(results);

    /* ========== 第6步：选择新车次并执行改签 ========== */
    printf("\n请输入要改签到的车次号");
    if (!safe_input_with_exit(new_train_id, sizeof(new_train_id), "输入0返回")) {
        printf("已取消操作。\n");
        free_query_results(results);
        pause_screen();
        return;
    }
    trim_string(new_train_id);

    /* 调用改签核心函数（原子性操作：先锁定新票再释放旧票） */
    if (reschedule_order(order_id, new_train_id, new_from, new_to) == 0) {
        printf("\n改签操作完成!\n");
        save_all_data();
    } else {
        printf("\n改签失败，请稍后重试。\n");
    }

    free_query_results(results);  /* 释放查询结果链表 */
    pause_screen();
}
