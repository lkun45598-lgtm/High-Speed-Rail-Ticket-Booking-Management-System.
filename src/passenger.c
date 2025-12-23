/*
 * ==============================================================================
 * 高铁订票管理系统 - 乘车人管理模块
 *
 * 功能: 乘车人信息管理、身份证验证、订单乘车人关联
 * 数据结构: 单链表（PassengerNode链表、OrderPassenger链表）
 * 核心功能:
 *   - 身份证验证：符合GB 11643-1999国标（长度、格式、日期、校验码）
 *   - 乘车人管理：添加、删除、查询用户的乘车人
 *   - 订单关联：每个订单关联多个乘车人及座位号
 *   - 用户系统：简化的用户注册/登录（基于手机号）
 * ==============================================================================
 */

#include "train_booking.h"
#include <ctype.h>

/* ==================== 全局变量 ==================== */
UserNode *user_head = NULL;                 /* 用户链表头指针 */
PassengerNode *passenger_head = NULL;       /* 乘车人链表头指针 */
char current_user_phone[MAX_PHONE_LEN] = "";/* 当前登录用户手机号 */

static void safe_copy(char *dst, size_t dst_size, const char *src) {
    if (dst == NULL || dst_size == 0) return;
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    snprintf(dst, dst_size, "%s", src);
}

/*
 * 函数名: validate_id_card
 * 功能: 验证18位身份证号码（严格遵循GB 11643-1999国家标准）
 * 参数: id_card - 身份证号字符串
 * 返回值: 1-有效, 0-无效
 * 验证规则:
 *   1. 长度必须为18位
 *   2. 前17位必须为数字
 *   3. 第18位为校验码（0-9或X）
 *   4. 出生日期必须有效（年份1900-2099，月份1-12，日期符合月份）
 *   5. 校验码必须符合加权求和模11算法
 * 算法:
 *   - 前17位分别乘以对应权重：7,9,10,5,8,4,2,1,6,3,7,9,10,5,8,4,2
 *   - 求和后模11，根据余数对应校验码：1,0,X,9,8,7,6,5,4,3,2
 */
int validate_id_card(const char *id_card) {
    int i, len;
    int weight[] = {7, 9, 10, 5, 8, 4, 2, 1, 6, 3, 7, 9, 10, 5, 8, 4, 2};  /* 加权因子 */
    char check_code[] = {'1', '0', 'X', '9', '8', '7', '6', '5', '4', '3', '2'};  /* 校验码表 */

    /* ========== 第1步：基本格式检查 ========== */
    if (id_card == NULL) {
        return 0;
    }

    len = strlen(id_card);
    if (len != 18) {
        return 0;  /* 长度不是18位 */
    }

    /* ========== 第2步：检查前17位是否为数字 ========== */
    for (i = 0; i < 17; i++) {
        if (!isdigit(id_card[i])) {
            return 0;
        }
    }

    /* ========== 第3步：检查最后一位校验码格式 ========== */
    if (!isdigit(id_card[17]) && id_card[17] != 'X' && id_card[17] != 'x') {
        return 0;
    }

    /* ========== 第4步：验证出生日期 ========== */
    /* 提取年月日 */
    int year = (id_card[6] - '0') * 1000 + (id_card[7] - '0') * 100 +
               (id_card[8] - '0') * 10 + (id_card[9] - '0');
    int month = (id_card[10] - '0') * 10 + (id_card[11] - '0');
    int day = (id_card[12] - '0') * 10 + (id_card[13] - '0');

    /* 检查年份范围 (1900-2099) */
    if (year < 1900 || year > 2099) {
        return 0;
    }

    /* 检查月份范围 */
    if (month < 1 || month > 12) {
        return 0;
    }

    /* 检查日期范围（考虑闰年） */
    int days_in_month[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    /* 闰年2月有29天 */
    if ((year % 4 == 0 && year % 100 != 0) || (year % 400 == 0)) {
        days_in_month[2] = 29;
    }

    if (day < 1 || day > days_in_month[month]) {
        return 0;
    }

    /* ========== 第5步：计算并验证校验码 ========== */
    int sum = 0;
    for (i = 0; i < 17; i++) {
        sum += (id_card[i] - '0') * weight[i];
    }

    int check_index = sum % 11;  /* 求模得到校验码索引 */
    char expected_check = check_code[check_index];  /* 期望的校验码 */
    char actual_check = (id_card[17] == 'x') ? 'X' : id_card[17];  /* 实际校验码（统一大写） */

    if (actual_check != expected_check) {
        return 0;  /* 校验码不匹配 */
    }

    return 1;  /* 验证通过 */
}

/*
 * 函数名: user_register
 * 功能: 用户注册
 * 参数: username - 用户名
 *       password - 密码
 *       phone - 手机号
 * 返回值: 0-成功, -1-失败
 */
int user_register(const char *username, const char *password, const char *phone) {
    if (username == NULL || password == NULL || phone == NULL) {
        printf("错误: 参数无效!\n");
        return -1;
    }

    if (!validate_phone(phone)) {
        printf("错误: 手机号格式无效!\n");
        return -1;
    }

    /* 检查手机号是否已注册 */
    if (find_user_by_phone(phone) != NULL) {
        printf("错误: 该手机号已注册!\n");
        return -1;
    }

    /* 创建用户节点 */
    UserNode *node = (UserNode*)malloc(sizeof(UserNode));
    if (node == NULL) {
        printf("错误: 内存分配失败!\n");
        return -1;
    }

    safe_copy(node->username, sizeof(node->username), username);
    safe_copy(node->phone, sizeof(node->phone), phone);
    node->password_salt[0] = '\0';
    node->password_hash[0] = '\0';

    if (set_user_password(node, password) != 0) {
        free(node);
        return -1;
    }
    node->next = NULL;

    /* 插入链表尾部 */
    if (user_head == NULL) {
        user_head = node;
    } else {
        UserNode *p = user_head;
        while (p->next != NULL) {
            p = p->next;
        }
        p->next = node;
    }

    return 0;
}

/*
 * 函数名: user_login
 * 功能: 用户登录
 * 参数: phone - 手机号
 *       password - 密码
 * 返回值: 0-成功, -1-失败
 */
int user_login(const char *phone, const char *password) {
    if (phone == NULL || password == NULL) {
        printf("错误: 参数无效!\n");
        return -1;
    }
    if (!validate_phone(phone)) {
        printf("错误: 手机号格式无效!\n");
        return -1;
    }

    UserNode *user = find_user_by_phone(phone);

    if (user == NULL) {
        printf("错误: 用户不存在!\n");
        return -1;
    }

    if (!verify_user_password(user, password)) {
        printf("错误: 密码错误!\n");
        return -1;
    }

    /* 设置当前登录用户 */
    safe_copy(current_user_phone, sizeof(current_user_phone), phone);

    return 0;
}

/*
 * 函数名: user_logout
 * 功能: 用户登出
 */
void user_logout(void) {
    current_user_phone[0] = '\0';
}

/*
 * 函数名: is_logged_in
 * 功能: 检查是否已登录
 * 返回值: 1-已登录, 0-未登录
 */
int is_logged_in(void) {
    return (current_user_phone[0] != '\0');
}

/*
 * 函数名: find_user_by_phone
 * 功能: 根据手机号查找用户
 * 参数: phone - 手机号
 * 返回值: 找到返回用户节点，否则返回NULL
 */
UserNode* find_user_by_phone(const char *phone) {
    UserNode *p = user_head;

    while (p != NULL) {
        if (strcmp(p->phone, phone) == 0) {
            return p;
        }
        p = p->next;
    }

    return NULL;
}

/*
 * 函数名: add_passenger
 * 功能: 添加乘车人
 * 参数: name - 姓名
 *       id_card - 身份证号
 *       phone - 手机号
 * 返回值: 0-成功, -1-失败
 */
int add_passenger(const char *name, const char *id_card, const char *phone) {
    /* 检查是否已登录 */
    if (!is_logged_in()) {
        printf("错误: 请先登录!\n");
        return -1;
    }

    /* 验证身份证号 */
    if (!validate_id_card(id_card)) {
        printf("错误: 身份证号格式无效!\n");
        return -1;
    }

    /* 检查身份证号是否已存在 */
    if (find_passenger_by_id(id_card) != NULL) {
        printf("错误: 该身份证号已添加!\n");
        return -1;
    }

    /* 创建乘车人节点 */
    PassengerNode *node = (PassengerNode*)malloc(sizeof(PassengerNode));
    if (node == NULL) {
        printf("错误: 内存分配失败!\n");
        return -1;
    }

    safe_copy(node->name, sizeof(node->name), name);
    safe_copy(node->id_card, sizeof(node->id_card), id_card);
    safe_copy(node->phone, sizeof(node->phone), phone);
    safe_copy(node->user_phone, sizeof(node->user_phone), current_user_phone);
    node->next = NULL;

    /* 插入链表尾部 */
    if (passenger_head == NULL) {
        passenger_head = node;
    } else {
        PassengerNode *p = passenger_head;
        while (p->next != NULL) {
            p = p->next;
        }
        p->next = node;
    }

    return 0;
}

/*
 * 函数名: delete_passenger
 * 功能: 删除乘车人
 * 参数: id_card - 身份证号
 * 返回值: 0-成功, -1-失败
 */
int delete_passenger(const char *id_card) {
    PassengerNode *p = passenger_head;
    PassengerNode *prev = NULL;

    while (p != NULL) {
        /* 只能删除当前用户的乘车人 */
        if (strcmp(p->id_card, id_card) == 0 &&
            strcmp(p->user_phone, current_user_phone) == 0) {

            if (prev == NULL) {
                passenger_head = p->next;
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
 * 函数名: get_user_passengers
 * 功能: 获取当前用户的乘车人列表
 * 参数: user_phone - 用户手机号
 * 返回值: 乘车人链表头指针
 */
PassengerNode* get_user_passengers(const char *user_phone) {
    PassengerNode *result_head = NULL;
    PassengerNode *result_tail = NULL;
    PassengerNode *p = passenger_head;

    while (p != NULL) {
        if (strcmp(p->user_phone, user_phone) == 0) {
            /* 复制节点 */
            PassengerNode *node = (PassengerNode*)malloc(sizeof(PassengerNode));
            if (node != NULL) {
                memcpy(node, p, sizeof(PassengerNode));
                node->next = NULL;

                if (result_head == NULL) {
                    result_head = node;
                    result_tail = node;
                } else {
                    result_tail->next = node;
                    result_tail = node;
                }
            }
        }
        p = p->next;
    }

    return result_head;
}

/*
 * 函数名: print_passengers
 * 功能: 打印乘车人列表
 * 参数: head - 乘车人链表头指针
 */
void print_passengers(PassengerNode *head) {
    if (head == NULL) {
        printf("\n当前没有乘车人信息!\n");
        return;
    }

    printf("\n乘车人列表:\n");
    printf("%-20s %-20s %-15s\n", "姓名", "身份证号", "手机号");
    print_separator();

    PassengerNode *p = head;
    while (p != NULL) {
        printf("%-20s %-20s %-15s\n", p->name, p->id_card, p->phone);
        p = p->next;
    }
}

/*
 * 函数名: find_passenger_by_id
 * 功能: 根据身份证号查找乘车人
 * 参数: id_card - 身份证号
 * 返回值: 找到返回乘车人节点，否则返回NULL
 */
PassengerNode* find_passenger_by_id(const char *id_card) {
    PassengerNode *p = passenger_head;

    while (p != NULL) {
        if (strcmp(p->id_card, id_card) == 0) {
            return p;
        }
        p = p->next;
    }

    return NULL;
}

/*
 * 函数名: add_passenger_to_order
 * 功能: 为订单添加乘车人
 * 参数: order - 订单节点
 *       name - 乘车人姓名
 *       id_card - 身份证号
 *       seat - 座位号
 * 返回值: 0-成功, -1-失败
 */
int add_passenger_to_order(OrderNode *order, const char *name, const char *id_card, const char *seat) {
    if (order == NULL) {
        return -1;
    }

    /* 创建订单乘车人节点 */
    OrderPassengerNode *node = (OrderPassengerNode*)malloc(sizeof(OrderPassengerNode));
    if (node == NULL) {
        printf("错误: 内存分配失败!\n");
        return -1;
    }

    strcpy(node->passenger_name, name);
    strcpy(node->id_card, id_card);
    strcpy(node->seat_number, seat);
    node->next = NULL;

    /* 插入到订单的乘车人列表 */
    if (order->passengers == NULL) {
        order->passengers = node;
    } else {
        OrderPassengerNode *p = order->passengers;
        while (p->next != NULL) {
            p = p->next;
        }
        p->next = node;
    }

    return 0;
}

/*
 * 函数名: free_order_passengers
 * 功能: 释放订单乘车人列表
 * 参数: head - 乘车人链表头指针
 */
void free_order_passengers(OrderPassengerNode *head) {
    OrderPassengerNode *p = head;

    while (p != NULL) {
        OrderPassengerNode *temp = p;
        p = p->next;
        free(temp);
    }
}

/*
 * 函数名: print_order_passengers
 * 功能: 打印订单乘车人信息
 * 参数: head - 乘车人链表头指针
 */
void print_order_passengers(OrderPassengerNode *head) {
    if (head == NULL) {
        printf("  (无乘车人信息)\n");
        return;
    }

    printf("  乘车人信息:\n");
    printf("  %-20s %-20s %-10s\n", "姓名", "身份证号", "座位号");
    printf("  ");
    print_separator();

    OrderPassengerNode *p = head;
    while (p != NULL) {
        printf("  %-20s %-20s %-10s\n", p->passenger_name, p->id_card, p->seat_number);
        p = p->next;
    }
}

/*
 * 函数名: free_users
 * 功能: 释放用户链表
 */
void free_users(void) {
    UserNode *p = user_head;

    while (p != NULL) {
        UserNode *temp = p;
        p = p->next;
        free(temp);
    }

    user_head = NULL;
}

/*
 * 函数名: free_passengers
 * 功能: 释放乘车人链表
 */
void free_passengers(void) {
    PassengerNode *p = passenger_head;

    while (p != NULL) {
        PassengerNode *temp = p;
        p = p->next;
        free(temp);
    }

    passenger_head = NULL;
}
