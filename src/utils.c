/*
 * ==============================================================================
 * 高铁订票管理系统 - 工具函数模块
 *
 * 功能: 输入验证、界面辅助、座位分配、票价计算
 * 核心功能:
 *   - 输入验证：手机号、票数、安全输入（防缓冲区溢出）
 *   - 界面辅助：清屏、分隔线、暂停、确认对话框
 *   - 站点匹配：智能匹配算法（精确优先+模糊兜底）
 *   - 座位分配：根据席别和偏好自动分配座位号
 *   - 票价计算：基础价+里程价×席别系数
 * ==============================================================================
 */

#include "train_booking.h"

#ifdef _WIN32
#include <windows.h>
#endif

void init_console(void) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
}

/*
 * 函数名: validate_phone
 * 功能: 验证手机号格式（11位数字）
 * 参数: phone - 手机号字符串
 * 返回值: 有效返回1，无效返回0
 */
int validate_phone(const char *phone) {
    int len = strlen(phone);

    /* 检查长度 */
    if (len != 11) {
        return 0;
    }

    /* 检查是否全为数字 */
    int i;
    for (i = 0; i < len; i++) {
        if (phone[i] < '0' || phone[i] > '9') {
            return 0;
        }
    }

    return 1;
}

/*
 * 函数名: clear_input_buffer
 * 功能: 清空输入缓冲区
 */
void clear_input_buffer(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

/*
 * 函数名: safe_input
 * 功能: 安全的字符串输入（防止缓冲区溢出）
 * 参数: buffer - 存储输入的缓冲区
 *       size - 缓冲区大小
 */
void safe_input(char *buffer, int size) {
    if (fgets(buffer, size, stdin) != NULL) {
        /* 移除末尾的换行符 */
        size_t len = strlen(buffer);
        if (len > 0 && buffer[len - 1] == '\n') {
            buffer[len - 1] = '\0';
        }
    }
}

/*
 * 函数名: safe_input_with_exit
 * 功能: 安全的字符串输入，支持输入0退出
 * 参数: buffer - 存储输入的缓冲区
 *       size - 缓冲区大小
 *       exit_hint - 退出提示（如"输入0返回"）
 * 返回值: 1-正常输入，0-用户想退出
 */
int safe_input_with_exit(char *buffer, int size, const char *exit_hint) {
    if (exit_hint != NULL && strlen(exit_hint) > 0) {
        printf(" (%s)", exit_hint);
    }

    if (fgets(buffer, size, stdin) != NULL) {
        /* 移除末尾的换行符 */
        size_t len = strlen(buffer);
        if (len > 0 && buffer[len - 1] == '\n') {
            buffer[len - 1] = '\0';
        }

        /* 检查是否想退出 */
        trim_string(buffer);
        if (strcmp(buffer, "0") == 0 || strcmp(buffer, "q") == 0 || strcmp(buffer, "Q") == 0) {
            return 0; /* 用户想退出 */
        }

        return 1; /* 正常输入 */
    }

    return 1; /* 默认正常 */
}

/*
 * 函数名: pause_screen
 * 功能: 暂停屏幕，等待用户按回车继续
 */
void pause_screen(void) {
    printf("\n按回车键继续...");
    clear_input_buffer();
}

/*
 * 函数名: clear_screen
 * 功能: 清屏
 */
void clear_screen(void) {
#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif
}

/*
 * 函数名: print_separator
 * 功能: 打印分隔线
 */
void print_separator(void) {
    int i;
    for (i = 0; i < 80; i++) {
        printf("-");
    }
    printf("\n");
}

/*
 * 函数名: compare_time
 * 功能: 比较两个时间字符串（格式: HH:MM）
 * 参数: time1, time2 - 时间字符串
 * 返回值: time1 > time2 返回正数，time1 < time2 返回负数，相等返回0
 */
int compare_time(const char *time1, const char *time2) {
    int h1, m1, h2, m2;

    /* 解析时间字符串 */
    if (sscanf(time1, "%d:%d", &h1, &m1) != 2) {
        return 0;
    }
    if (sscanf(time2, "%d:%d", &h2, &m2) != 2) {
        return 0;
    }

    /* 转换为分钟数进行比较 */
    int minutes1 = h1 * 60 + m1;
    int minutes2 = h2 * 60 + m2;

    return minutes1 - minutes2;
}

/*
 * 函数名: print_header
 * 功能: 打印系统标题
 */
void print_header(void) {
    printf("\n");
    print_separator();
    printf("              高铁订票管理系统\n");
    printf("        Data Structure & Algorithm Lab\n");
    print_separator();
}

/*
 * 函数名: validate_ticket_count
 * 功能: 验证票数是否有效
 * 参数: count - 票数
 * 返回值: 有效返回1，无效返回0
 */
int validate_ticket_count(int count) {
    return (count > 0 && count <= 10);
}

/*
 * 函数名: get_int_input
 * 功能: 获取整数输入并验证
 * 参数: prompt - 提示信息
 *       min - 最小值
 *       max - 最大值
 * 返回值: 输入的整数
 */
int get_int_input(const char *prompt, int min, int max) {
    int value;
    char input[100];

    while (1) {
        printf("%s", prompt);
        safe_input(input, sizeof(input));

        if (sscanf(input, "%d", &value) == 1) {
            if (value >= min && value <= max) {
                return value;
            } else {
                printf("输入超出范围! 请输入 %d 到 %d 之间的数字。\n", min, max);
            }
        } else {
            printf("输入无效! 请输入一个数字。\n");
        }
    }
}

/*
 * 函数名: confirm_action
 * 功能: 确认操作
 * 参数: prompt - 提示信息
 * 返回值: 确认返回1，取消返回0
 */
int confirm_action(const char *prompt) {
    char input[10];

    printf("%s (Y/N): ", prompt);
    safe_input(input, sizeof(input));

    return (input[0] == 'Y' || input[0] == 'y');
}

/*
 * 函数名: trim_string
 * 功能: 去除字符串首尾空白字符
 * 参数: str - 要处理的字符串
 */
void trim_string(char *str) {
    int len = strlen(str);
    int start = 0, end = len - 1;

    /* 去除开头空白 */
    while (start < len && (str[start] == ' ' || str[start] == '\t')) {
        start++;
    }

    /* 去除结尾空白 */
    while (end >= start && (str[end] == ' ' || str[end] == '\t' ||
                           str[end] == '\n' || str[end] == '\r')) {
        end--;
    }

    /* 移动字符串 */
    if (start > 0) {
        int i;
        for (i = 0; i <= end - start; i++) {
            str[i] = str[start + i];
        }
        str[end - start + 1] = '\0';
    } else {
        str[end + 1] = '\0';
    }
}

/*
 * 函数名: match_station
 * 功能: 智能匹配站点名称（精确优先 + 模糊兜底）
 * 参数: station_name - 实际站点名称
 *       input - 用户输入的站点名称
 * 返回值: 2-精确匹配，1-模糊匹配，0-不匹配
 */
int match_station(const char *station_name, const char *input) {
    /* 输入为空，不匹配 */
    if (input == NULL || strlen(input) == 0) {
        return 0;
    }

    /* 1. 精确匹配（优先级最高） */
    if (strcmp(station_name, input) == 0) {
        return 2;
    }

    /* 2. 模糊匹配（子串匹配） */
    /* 要求输入至少2个字符，防止过度匹配 */
    if (strlen(input) >= 2 && strstr(station_name, input) != NULL) {
        return 1;
    }

    /* 3. 不匹配 */
    return 0;
}

/*
 * 函数名: get_seat_class_name
 * 功能: 获取席别名称
 * 参数: seat_class - 席别代码 (1=商务座, 2=一等座, 3=二等座)
 * 返回值: 席别名称字符串
 */
const char* get_seat_class_name(int seat_class) {
    switch (seat_class) {
        case SEAT_CLASS_BUSINESS:
            return "商务座";
        case SEAT_CLASS_FIRST:
            return "一等座";
        case SEAT_CLASS_SECOND:
            return "二等座";
        default:
            return "未知席别";
    }
}

/*
 * 函数名: get_seat_class_ratio
 * 功能: 获取席别价格系数
 * 参数: seat_class - 席别代码
 * 返回值: 价格系数
 */
float get_seat_class_ratio(int seat_class) {
    switch (seat_class) {
        case SEAT_CLASS_BUSINESS:
            return PRICE_RATIO_BUSINESS;  /* 3.2 */
        case SEAT_CLASS_FIRST:
            return PRICE_RATIO_FIRST;     /* 1.6 */
        case SEAT_CLASS_SECOND:
            return PRICE_RATIO_SECOND;    /* 1.0 */
        default:
            return 1.0;
    }
}

/*
 * 函数名: calculate_ticket_price
 * 功能: 计算车票价格
 * 算法: 票价 = (基础价 × 区间比例 + 里程 × 每公里单价) × 席别系数
 * 参数: ticket - 车票信息指针
 *       from_index - 出发站索引
 *       to_index - 到达站索引
 *       seat_class - 席别代码
 * 返回值: 车票价格
 */
float calculate_ticket_price(TicketNode *ticket, int from_index, int to_index, int seat_class) {
    if (ticket == NULL || from_index < 0 || to_index <= from_index) {
        return 0.0;
    }

    /* 计算区间运行时长（分钟） */
    int duration = ticket->stations[to_index].duration_from_start -
                  ticket->stations[from_index].duration_from_start;

    /* 估算里程（假设时速200km/h） */
    float distance_km = (duration / 60.0) * 200.0;

    /* 计算区间比例（相对于全程） */
    int total_duration = ticket->stations[ticket->station_count - 1].duration_from_start;
    float section_ratio = (float)duration / total_duration;

    /* 计算基础价格 */
    float base_section_price = ticket->base_price * section_ratio;

    /* 计算里程价格 */
    float distance_price = distance_km * ticket->price_per_km;

    /* 二等座价格 */
    float second_class_price = base_section_price + distance_price;

    /* 根据席别系数计算最终价格 */
    float final_price = second_class_price * get_seat_class_ratio(seat_class);

    return final_price;
}

/*
 * 函数名: get_seat_preference_name
 * 功能: 获取座位偏好名称
 * 参数: preference - 座位偏好代码
 * 返回值: 偏好名称字符串
 */
const char* get_seat_preference_name(int preference) {
    switch (preference) {
        case SEAT_PREF_WINDOW:
            return "靠窗";
        case SEAT_PREF_AISLE:
            return "过道";
        case SEAT_PREF_ANY:
            return "任意";
        default:
            return "未知";
    }
}

/*
 * 函数名: is_window_seat
 * 功能: 判断座位是否靠窗
 * 参数: column - 列字母 (A/B/C/D/F)
 *       seat_class - 席别
 * 返回值: 1-靠窗, 0-不靠窗
 */
int is_window_seat(char column, int seat_class) {
    switch (seat_class) {
        case SEAT_CLASS_BUSINESS:
            /* 商务座: AC都靠窗 */
            return (column == 'A' || column == 'C');
        case SEAT_CLASS_FIRST:
            /* 一等座: AC|DF, A和F靠窗 */
            return (column == 'A' || column == 'F');
        case SEAT_CLASS_SECOND:
            /* 二等座: ABC|DF, A和F靠窗 */
            return (column == 'A' || column == 'F');
        default:
            return 0;
    }
}

/*
 * 函数名: is_aisle_seat
 * 功能: 判断座位是否过道
 * 参数: column - 列字母
 *       seat_class - 席别
 * 返回值: 1-过道, 0-不是过道
 */
int is_aisle_seat(char column, int seat_class) {
    switch (seat_class) {
        case SEAT_CLASS_BUSINESS:
            /* 商务座没有过道座位，都是靠窗 */
            return 0;
        case SEAT_CLASS_FIRST:
            /* 一等座: AC|DF, C和D是过道 */
            return (column == 'C' || column == 'D');
        case SEAT_CLASS_SECOND:
            /* 二等座: ABC|DF, C和D是过道 */
            return (column == 'C' || column == 'D');
        default:
            return 0;
    }
}

/*
 * 函数名: allocate_seat
 * 功能: 根据席别和偏好分配座位号
 * 算法: 优先分配符合偏好的座位，如果偏好为任意则顺序分配
 * 参数: seat_buffer - 存储座位号的缓冲区
 *       seat_class - 席别 (1=商务座, 2=一等座, 3=二等座)
 *       row - 排号 (从1开始)
 *       preference - 座位偏好 (1=靠窗, 2=过道, 3=任意)
 */
void allocate_seat(char *seat_buffer, int seat_class, int row, int preference) {
    char column;

    switch (seat_class) {
        case SEAT_CLASS_BUSINESS:
            /* 商务座: AC (都靠窗) */
            if (row % 2 == 1) {
                column = 'A';
            } else {
                column = 'C';
            }
            break;

        case SEAT_CLASS_FIRST:
            /* 一等座: AC|DF */
            if (preference == SEAT_PREF_WINDOW) {
                /* 靠窗优先: A, F */
                column = (row % 2 == 1) ? 'A' : 'F';
            } else if (preference == SEAT_PREF_AISLE) {
                /* 过道优先: C, D */
                column = (row % 2 == 1) ? 'C' : 'D';
            } else {
                /* 任意: 顺序分配 A, C, D, F */
                char columns[] = {'A', 'C', 'D', 'F'};
                column = columns[(row - 1) % 4];
            }
            break;

        case SEAT_CLASS_SECOND:
        default:
            /* 二等座: ABC|DF */
            if (preference == SEAT_PREF_WINDOW) {
                /* 靠窗优先: A, F */
                column = (row % 2 == 1) ? 'A' : 'F';
            } else if (preference == SEAT_PREF_AISLE) {
                /* 过道优先: C, D */
                column = (row % 2 == 1) ? 'C' : 'D';
            } else {
                /* 任意: 顺序分配 A, B, C, D, F */
                char columns[] = {'A', 'B', 'C', 'D', 'F'};
                column = columns[(row - 1) % 5];
            }
            break;
    }

    /* 格式化座位号: 01A, 02C等 */
    sprintf(seat_buffer, "%02d%c", row, column);
}
