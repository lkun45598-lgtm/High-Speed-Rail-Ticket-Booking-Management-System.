/*
 * ==============================================================================
 * 高铁订票管理系统 - 头文件
 *
 * 项目：数据结构与算法课程设计
 * 开发环境：GCC 13.2.0 / Visual C++
 * 数据结构：单链表（所有模块均采用单链表实现）
 * 代码规模：3394行
 *
 * 模块划分：
 *   - ticket.c    : 车票信息管理（查询、排序、中转推荐）
 *   - order.c     : 订单管理（创建、查询、删除、改签）
 *   - waiting.c   : 候补订单管理（有序队列、自动转正）
 *   - passenger.c : 乘车人管理（身份证验证、乘车人关联）
 *   - utils.c     : 工具函数（输入验证、界面辅助、座位分配）
 *   - main.c      : 主程序（用户交互、菜单调度）
 *
 * 本头文件包含：
 *   - 常量定义（席别、价格系数、座位偏好）
 *   - 数据结构定义（9个结构体）
 *   - 全局变量声明
 *   - 函数声明（按模块分类）
 * ==============================================================================
 */

#ifndef TRAIN_BOOKING_H
#define TRAIN_BOOKING_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ==================== 常量定义 ==================== */

/* 字符串长度限制 */
#define MAX_STATIONS 15         /* 每趟车最大站点数 */
#define MAX_NAME_LEN 50         /* 站点/姓名最大长度 */
#define MAX_TRAIN_ID 20         /* 车次号最大长度 */
#define MAX_PHONE_LEN 15        /* 手机号最大长度 */
#define MAX_ORDER_ID 30         /* 订单号最大长度 */
#define MAX_TIME_LEN 20         /* 时间字符串最大长度 */
#define MAX_ID_CARD_LEN 20      /* 身份证号最大长度（18位+结束符） */
#define MAX_PASSWORD_SALT_LEN 33 /* 16字节盐的16进制(32)+\0 */
#define MAX_PASSWORD_HASH_LEN 65 /* SHA-256 16进制(64)+\0 */

/* 席别类型定义（用于seat_class字段） */
#define SEAT_CLASS_BUSINESS 1   /* 商务座（最高级） */
#define SEAT_CLASS_FIRST 2      /* 一等座（中级） */
#define SEAT_CLASS_SECOND 3     /* 二等座（标准） */

/* 席别价格系数（基于二等座价格） */
#define PRICE_RATIO_BUSINESS 3.2  /* 商务座 = 二等座价格 × 3.2 */
#define PRICE_RATIO_FIRST 1.6     /* 一等座 = 二等座价格 × 1.6 */
#define PRICE_RATIO_SECOND 1.0    /* 二等座（基准） */

/* 座位偏好类型（用于智能选座） */
#define SEAT_PREF_WINDOW 1        /* 靠窗座位 */
#define SEAT_PREF_AISLE 2         /* 过道座位 */
#define SEAT_PREF_ANY 3           /* 任意座位 */

/* ==================== 数据结构定义 ==================== */

/*
 * 站点信息结构
 * 用途：存储每个车次的每个站点信息
 * 特点：每个站点维护三个席别的独立余票数
 */
typedef struct {
    char station_name[MAX_NAME_LEN];    /* 站点名称（如"北京西"） */
    char departure_time[MAX_TIME_LEN];  /* 发车时间（格式："HH:MM"） */
    int duration_from_start;            /* 从始发站累计运行时长（分钟） */

    /* 多席别余票管理（区间扣减策略） */
    int remaining_second_class;         /* 二等座剩余票数 */
    int remaining_first_class;          /* 一等座剩余票数 */
    int remaining_business_class;       /* 商务座剩余票数 */
} StationInfo;

/*
 * 车票信息节点（单链表）
 * 用途：存储车次基本信息和所有站点信息
 * 链表：ticket_head -> G1001 -> G1002 -> ... -> NULL
 */
typedef struct TicketNode {
    char train_id[MAX_TRAIN_ID];        /* 车次号（如"G1001"） */
    int capacity_second;                /* 二等座定额 */
    int capacity_first;                 /* 一等座定额 */
    int capacity_business;              /* 商务座定额 */
    int station_count;                  /* 站点总数 */

    /* 价格信息（用于动态计算票价） */
    float base_price;                   /* 基础价格（二等座全程） */
    float price_per_km;                 /* 每公里单价 */

    StationInfo stations[MAX_STATIONS]; /* 站点信息数组 */
    struct TicketNode *next;            /* 指向下一个车次 */
} TicketNode;

/*
 * 订单信息节点（单链表）
 * 用途：存储用户订单信息
 * 关联：每个订单关联多个乘车人（passengers链表）
 * 链表：order_head -> 订单1 -> 订单2 -> ... -> NULL
 */
typedef struct OrderNode {
    char order_id[MAX_ORDER_ID];        /* 订单号（格式：ORD+时间戳+随机数） */
    char phone[MAX_PHONE_LEN];          /* 手机号（11位） */
    char train_id[MAX_TRAIN_ID];        /* 车次号 */
    char from_station[MAX_NAME_LEN];    /* 出发站 */
    char to_station[MAX_NAME_LEN];      /* 到达站 */
    int ticket_count;                   /* 订购票数（1-10张） */
    int seat_class;                     /* 席别 (1=商务座, 2=一等座, 3=二等座) */
    float total_price;                  /* 订单总价（元） */
    time_t order_time;                  /* 下单时间戳 */
    int reschedule_count;               /* 改签次数（最多1次） */
    struct OrderPassengerNode *passengers; /* 乘车人列表头指针 */
    struct OrderNode *next;             /* 指向下一个订单 */
} OrderNode;

/*
 * 候补订单信息节点（有序单链表）
 * 用途：存储候补订单，按下单时间升序排列
 * 特点：退票后自动按时间顺序处理候补
 * 链表：waiting_head -> 早期订单 -> ... -> 晚期订单 -> NULL
 */
typedef struct WaitingNode {
    char phone[MAX_PHONE_LEN];          /* 手机号 */
    char train_id[MAX_TRAIN_ID];        /* 候补车次号 */
    char from_station[MAX_NAME_LEN];    /* 出发站 */
    char to_station[MAX_NAME_LEN];      /* 到达站 */
    int ticket_count;                   /* 候补票数 */
    int seat_class;                     /* 席别 */
    time_t order_time;                  /* 下单时间戳（用于排序） */
    struct WaitingNode *next;           /* 指向下一个候补订单 */
} WaitingNode;

/*
 * 查询结果节点（临时链表）
 * 用途：存储车票查询的结果
 * 生命周期：查询完成后释放
 * 链表：results -> 车次1 -> 车次2 -> ... -> NULL
 */
typedef struct QueryResult {
    TicketNode *ticket;                 /* 指向车票节点（不拥有） */
    int from_index;                     /* 出发站在stations数组中的索引 */
    int to_index;                       /* 到达站在stations数组中的索引 */
    int duration;                       /* 区间运行时长（分钟） */
    int seat_class;                     /* 查询的席别 */
    int available_tickets;              /* 区间可用票数（最小值） */
    float price;                        /* 单张票价格 */
    struct QueryResult *next;           /* 指向下一个查询结果 */
} QueryResult;

/*
 * 中转换乘方案节点（临时链表）
 * 用途：存储换乘方案，包含两程车次信息
 * 特点：计算总时长、总价格、等待时间
 * 链表：transfer_results -> 方案1 -> 方案2 -> ... -> NULL
 */
typedef struct TransferResult {
    /* 第一程信息 */
    TicketNode *first_train;            /* 第一程车票（不拥有） */
    int first_from_index;               /* 第一程出发站索引 */
    int first_to_index;                 /* 第一程到达站索引（=中转站） */
    float first_price;                  /* 第一程票价 */

    /* 第二程信息 */
    TicketNode *second_train;           /* 第二程车票（不拥有） */
    int second_from_index;              /* 第二程出发站索引（=中转站） */
    int second_to_index;                /* 第二程到达站索引 */
    float second_price;                 /* 第二程票价 */

    /* 汇总信息 */
    int transfer_wait_time;             /* 换乘等待时间（分钟，限制60-240分钟） */
    int total_duration;                 /* 总运行时长（含等待时间） */
    float total_price;                  /* 总票价（两程之和） */
    int seat_class;                     /* 席别 */
    int available_tickets;              /* 可售票数（两程最小值） */

    struct TransferResult *next;        /* 指向下一个换乘方案 */
} TransferResult;

/*
 * 用户账号信息节点（单链表）
 * 用途：存储用户账号信息（简化版，未使用完整登录系统）
 * 链表：user_head -> 用户1 -> 用户2 -> ... -> NULL
 */
typedef struct UserNode {
    char username[MAX_NAME_LEN];        /* 用户名 */
    char password_salt[MAX_PASSWORD_SALT_LEN]; /* 密码盐（hex） */
    char password_hash[MAX_PASSWORD_HASH_LEN]; /* 密码哈希（SHA-256 hex） */
    char phone[MAX_PHONE_LEN];          /* 手机号（作为唯一标识） */
    struct UserNode *next;              /* 指向下一个用户 */
} UserNode;

/*
 * 乘车人信息节点（单链表）
 * 用途：存储乘车人信息（全局乘车人池）
 * 关联：通过phone字段关联到用户
 * 链表：passenger_head -> 乘车人1 -> 乘车人2 -> ... -> NULL
 */
typedef struct PassengerNode {
    char name[MAX_NAME_LEN];            /* 姓名 */
    char id_card[MAX_ID_CARD_LEN];      /* 身份证号（18位，需验证） */
    char phone[MAX_PHONE_LEN];          /* 关联用户手机号 */
    char user_phone[MAX_PHONE_LEN];     /* 所属用户手机号（冗余字段） */
    struct PassengerNode *next;         /* 指向下一个乘车人 */
} PassengerNode;

/*
 * 订单乘车人关联节点（单链表）
 * 用途：关联订单与乘车人，每个订单包含多个乘车人
 * 特点：包含座位号信息（订票后分配）
 * 链表：order->passengers -> 乘车人1 -> 乘车人2 -> ... -> NULL
 */
typedef struct OrderPassengerNode {
    char passenger_name[MAX_NAME_LEN];  /* 乘车人姓名 */
    char id_card[MAX_ID_CARD_LEN];      /* 身份证号 */
    char seat_number[10];               /* 座位号（格式："01A", "05F"） */
    struct OrderPassengerNode *next;    /* 下一个乘车人 */
} OrderPassengerNode;

/* ==================== 全局变量声明 ==================== */
extern TicketNode *ticket_head;         /* 车票信息链表头指针 */
extern OrderNode *order_head;           /* 订单链表头指针 */
extern WaitingNode *waiting_head;       /* 候补订单链表头指针 */
extern UserNode *user_head;             /* 用户账号链表头指针 */
extern PassengerNode *passenger_head;   /* 乘车人信息链表头指针 */
extern char current_user_phone[MAX_PHONE_LEN];  /* 当前登录用户手机号 */

/* ==================== 车票信息系统函数 ==================== */

/* 从文件加载车票信息 */
int load_tickets_from_file(const char *filename);

/* 创建新的车票节点 */
TicketNode* create_ticket_node(const char *train_id, int cap_second, int cap_first,
                                int cap_business, float base_price, float price_per_km, int station_count);

/* 在车票链表尾部插入节点 */
void insert_ticket(TicketNode *node);

/* 打印所有车票信息 */
void print_all_tickets(void);

/* 查询车次（支持中途站+多席别） */
QueryResult* query_tickets(const char *from, const char *to, int ticket_count, int seat_class);

/* 释放查询结果链表 */
void free_query_results(QueryResult *head);

/* 按运行时长排序查询结果 */
void sort_by_duration(QueryResult **head);

/* 按发车时间排序查询结果 */
void sort_by_time(QueryResult **head);

/* 按价格排序查询结果 */
void sort_by_price(QueryResult **head);

/* 打印查询结果 */
void print_query_results(QueryResult *results);

/* 更新车票剩余数量（支持多席别） */
int update_ticket_count(const char *train_id, const char *from, const char *to, int count, int seat_class);

/* 释放车票链表 */
void free_tickets(void);

/* ==================== 中转换乘推荐函数 ==================== */

/* 查询单次换乘方案 */
TransferResult* query_transfer_tickets(const char *from, const char *to,
                                       int ticket_count, int seat_class);

/* 打印换乘方案 */
void print_transfer_results(TransferResult *results);

/* 释放换乘方案链表 */
void free_transfer_results(TransferResult *head);

/* 按总时长排序换乘方案 */
void sort_transfer_by_duration(TransferResult **head);

/* 按总价格排序换乘方案 */
void sort_transfer_by_price(TransferResult **head);

/* ==================== 订单管理系统函数 ==================== */

/* 生成订单号 */
void generate_order_id(char *order_id);

/* 创建订单 */
OrderNode* create_order(const char *phone, const char *train_id,
                       const char *from, const char *to, int count, int seat_class, float price);

/* 插入订单到链表 */
void insert_order(OrderNode *order);

/* 根据订单号查找订单 */
OrderNode* find_order_by_id(const char *order_id);

/* 根据手机号查找订单 */
OrderNode* find_orders_by_phone(const char *phone);

/* 删除订单 */
int delete_order(const char *order_id);

/* 改签订单 */
int reschedule_order(const char *order_id, const char *new_train_id,
                     const char *new_from, const char *new_to);

/* 打印所有订单 */
void print_all_orders(void);

/* 打印单个订单详细信息 */
void print_order(OrderNode *order);

/* 打印订单列表（用于查询结果） */
void print_orders_list(OrderNode *head);

/* 释放订单链表 */
void free_orders(void);

/* ==================== 候补订单系统函数 ==================== */

/* 创建候补订单 */
WaitingNode* create_waiting_order(const char *phone, const char *train_id,
                                  const char *from, const char *to, int count, int seat_class);

/* 按时间顺序插入候补订单 */
void insert_waiting_order(WaitingNode *node);

/* 处理候补订单（退票后调用） */
void process_waiting_orders(const char *train_id, const char *from, const char *to, int seat_class);

/* 打印候补订单 */
void print_waiting_orders(void);

/* 根据手机号查找候补订单 */
int find_waiting_by_phone(const char *phone);

/* 根据手机号和车次删除候补订单 */
int delete_waiting_by_phone_and_train(const char *phone, const char *train_id);

/* 释放候补订单链表 */
void free_waiting_orders(void);

/* ==================== 用户管理系统函数 ==================== */

/* 用户注册 */
int user_register(const char *username, const char *password, const char *phone);

/* 用户登录 */
int user_login(const char *phone, const char *password);

/* 用户登出 */
void user_logout(void);

/* 检查是否已登录 */
int is_logged_in(void);

/* 根据手机号查找用户 */
UserNode* find_user_by_phone(const char *phone);

/* 释放用户链表 */
void free_users(void);

/* ==================== 乘车人管理系统函数 ==================== */

/* 添加乘车人 */
int add_passenger(const char *name, const char *id_card, const char *phone);

/* 删除乘车人 */
int delete_passenger(const char *id_card);

/* 查询当前用户的乘车人列表 */
PassengerNode* get_user_passengers(const char *user_phone);

/* 打印乘车人列表 */
void print_passengers(PassengerNode *head);

/* 根据身份证号查找乘车人 */
PassengerNode* find_passenger_by_id(const char *id_card);

/* 释放乘车人链表 */
void free_passengers(void);

/* 验证身份证号（GB 11643-1999） */
int validate_id_card(const char *id_card);

/* ==================== 订单乘车人关联函数 ==================== */

/* 为订单添加乘车人 */
int add_passenger_to_order(OrderNode *order, const char *name, const char *id_card, const char *seat);

/* 释放订单乘车人列表 */
void free_order_passengers(OrderPassengerNode *head);

/* 打印订单乘车人信息 */
void print_order_passengers(OrderPassengerNode *head);

/* ==================== 工具函数 ==================== */

/* 初始化控制台（Windows 下设置 UTF-8 编码等） */
void init_console(void);

/* ==================== 账号/认证（工程化改进） ==================== */

/* 为用户设置密码（内部生成盐并计算哈希） */
int set_user_password(UserNode *user, const char *password);

/* 校验密码是否正确 */
int verify_user_password(const UserNode *user, const char *password);

/* ==================== 数据持久化（轻量级本地存储） ==================== */

/* 加载用户/乘车人/订单/候补数据（文件不存在视为无数据） */
int load_all_data(void);

/* 保存用户/乘车人/订单/候补数据 */
int save_all_data(void);

/* 验证手机号格式 */
int validate_phone(const char *phone);

/* 清空输入缓冲区 */
void clear_input_buffer(void);

/* 安全的字符串输入 */
void safe_input(char *buffer, int size);

/* 安全的字符串输入（支持输入0退出）返回1表示正常输入，返回0表示用户想退出 */
int safe_input_with_exit(char *buffer, int size, const char *exit_hint);

/* 暂停等待用户输入 */
void pause_screen(void);

/* 清屏 */
void clear_screen(void);

/* 打印分隔线 */
void print_separator(void);

/* 时间字符串比较（HH:MM格式） */
int compare_time(const char *time1, const char *time2);

/* 打印系统标题 */
void print_header(void);

/* 验证票数是否有效 */
int validate_ticket_count(int count);

/* 获取整数输入并验证 */
int get_int_input(const char *prompt, int min, int max);

/* 确认操作 */
int confirm_action(const char *prompt);

/* 去除字符串首尾空白字符 */
void trim_string(char *str);

/* 智能匹配站点名称（精确优先 + 模糊兜底） */
int match_station(const char *station_name, const char *input);

/* ==================== 价格计算函数 ==================== */

/* 计算票价 */
float calculate_ticket_price(TicketNode *ticket, int from_index, int to_index, int seat_class);

/* 获取席别名称 */
const char* get_seat_class_name(int seat_class);

/* 获取席别价格系数 */
float get_seat_class_ratio(int seat_class);

/* ==================== 座位分配函数 ==================== */

/* 根据座位偏好分配座位号 */
void allocate_seat(char *seat_buffer, int seat_class, int row, int preference);

/* 判断座位是否靠窗 */
int is_window_seat(char column, int seat_class);

/* 判断座位是否过道 */
int is_aisle_seat(char column, int seat_class);

/* 获取座位偏好名称 */
const char* get_seat_preference_name(int preference);

#endif /* TRAIN_BOOKING_H */
