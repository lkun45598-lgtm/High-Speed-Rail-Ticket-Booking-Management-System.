/*
 * ==============================================================================
 * 高铁订票管理系统 - 数据持久化模块
 *
 * 目标:
 *   - 将用户/乘车人/订单/候补订单保存到本地文件
 *   - 程序重启后可恢复上一次运行的业务数据
 *
 * 文件格式（UTF-8 文本，Tab 分隔）:
 *   users.db:
 *     USER <username> <phone> <password_salt_hex> <password_hash_hex>
 *
 *     兼容旧格式:
 *       USER <username> <password_plaintext> <phone>
 *     读取时会自动迁移为盐+哈希（下一次保存即落盘为新格式）。
 *
 *   passengers.db:
 *     PASSENGER <name> <id_card> <phone> <user_phone>
 *
 *   waiting.db:
 *     WAITING <phone> <train_id> <from> <to> <ticket_count> <seat_class> <order_time>
 *
 *   orders.db:
 *     ORDER <order_id> <phone> <train_id> <from> <to> <ticket_count> <seat_class> <total_price> <order_time> <reschedule_count>
 *     OPASSENGER <name> <id_card> <seat_number>
 *     ...
 *     ENDORDER
 *
 * 说明:
 *   - 这是课程设计系统的“轻量级存储”，不追求强一致的事务日志。
 *   - 保存采用“写临时文件 -> 覆盖替换”的方式，尽量避免半写入文件。
 * ==============================================================================
 */

#include "train_booking.h"

#include <errno.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#endif

#define USERS_DB_FILENAME "data/users.db"
#define PASSENGERS_DB_FILENAME "data/passengers.db"
#define WAITING_DB_FILENAME "data/waiting.db"
#define ORDERS_DB_FILENAME "data/orders.db"

static void ensure_data_dir_exists(void) {
#ifdef _WIN32
    _mkdir("data");
#else
    mkdir("data", 0755);
#endif
}

static void strip_newline(char *s) {
    if (s == NULL) return;
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r')) {
        s[len - 1] = '\0';
        len--;
    }
}

static void sanitize_copy(const char *src, char *dst, size_t dst_size) {
    if (dst == NULL || dst_size == 0) return;
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }

    size_t j = 0;
    for (size_t i = 0; src[i] != '\0' && j + 1 < dst_size; i++) {
        char c = src[i];
        if (c == '\t' || c == '\n' || c == '\r') {
            c = ' ';
        }
        dst[j++] = c;
    }
    dst[j] = '\0';
}

static int split_tabs(char *line, char **fields, int max_fields) {
    int count = 0;
    char *p = line;
    while (p != NULL && *p != '\0' && count < max_fields) {
        fields[count++] = p;
        char *tab = strchr(p, '\t');
        if (tab == NULL) break;
        *tab = '\0';
        p = tab + 1;
    }
    return count;
}

static int replace_file(const char *tmp_path, const char *dst_path) {
    if (tmp_path == NULL || dst_path == NULL) {
        return -1;
    }

    /* Windows 上 rename() 目标存在时通常会失败，先删再换。 */
    remove(dst_path);
    if (rename(tmp_path, dst_path) != 0) {
        return -1;
    }
    return 0;
}

static int open_read_if_exists(const char *filename, FILE **out) {
    *out = fopen(filename, "rb");
    if (*out != NULL) {
        return 0;
    }

    if (errno == ENOENT) {
        return 1; /* 不存在：视为“空数据” */
    }

    return -1;
}

static int save_users_to_file(const char *filename) {
    char tmp_name[64];
    snprintf(tmp_name, sizeof(tmp_name), "%s.tmp", filename);

    FILE *fp = fopen(tmp_name, "wb");
    if (fp == NULL) {
        return -1;
    }

    for (UserNode *p = user_head; p != NULL; p = p->next) {
        if (!validate_phone(p->phone)) {
            continue;
        }
        if (p->password_salt[0] == '\0' || p->password_hash[0] == '\0') {
            continue;
        }
        char username[MAX_NAME_LEN];
        char phone[MAX_PHONE_LEN];
        char salt[MAX_PASSWORD_SALT_LEN];
        char hash[MAX_PASSWORD_HASH_LEN];
        sanitize_copy(p->username, username, sizeof(username));
        sanitize_copy(p->phone, phone, sizeof(phone));
        sanitize_copy(p->password_salt, salt, sizeof(salt));
        sanitize_copy(p->password_hash, hash, sizeof(hash));
        fprintf(fp, "USER\t%s\t%s\t%s\t%s\n", username, phone, salt, hash);
    }

    fclose(fp);
    return replace_file(tmp_name, filename);
}

static int save_passengers_to_file(const char *filename) {
    char tmp_name[64];
    snprintf(tmp_name, sizeof(tmp_name), "%s.tmp", filename);

    FILE *fp = fopen(tmp_name, "wb");
    if (fp == NULL) {
        return -1;
    }

    for (PassengerNode *p = passenger_head; p != NULL; p = p->next) {
        char name[MAX_NAME_LEN];
        char id_card[MAX_ID_CARD_LEN];
        char phone[MAX_PHONE_LEN];
        char user_phone[MAX_PHONE_LEN];
        sanitize_copy(p->name, name, sizeof(name));
        sanitize_copy(p->id_card, id_card, sizeof(id_card));
        sanitize_copy(p->phone, phone, sizeof(phone));
        sanitize_copy(p->user_phone, user_phone, sizeof(user_phone));
        fprintf(fp, "PASSENGER\t%s\t%s\t%s\t%s\n", name, id_card, phone, user_phone);
    }

    fclose(fp);
    return replace_file(tmp_name, filename);
}

static int save_waiting_to_file(const char *filename) {
    char tmp_name[64];
    snprintf(tmp_name, sizeof(tmp_name), "%s.tmp", filename);

    FILE *fp = fopen(tmp_name, "wb");
    if (fp == NULL) {
        return -1;
    }

    for (WaitingNode *p = waiting_head; p != NULL; p = p->next) {
        char phone[MAX_PHONE_LEN];
        char train_id[MAX_TRAIN_ID];
        char from[MAX_NAME_LEN];
        char to[MAX_NAME_LEN];
        sanitize_copy(p->phone, phone, sizeof(phone));
        sanitize_copy(p->train_id, train_id, sizeof(train_id));
        sanitize_copy(p->from_station, from, sizeof(from));
        sanitize_copy(p->to_station, to, sizeof(to));
        fprintf(fp, "WAITING\t%s\t%s\t%s\t%s\t%d\t%d\t%lld\n",
                phone, train_id, from, to, p->ticket_count, p->seat_class, (long long)p->order_time);
    }

    fclose(fp);
    return replace_file(tmp_name, filename);
}

static int save_orders_to_file(const char *filename) {
    char tmp_name[64];
    snprintf(tmp_name, sizeof(tmp_name), "%s.tmp", filename);

    FILE *fp = fopen(tmp_name, "wb");
    if (fp == NULL) {
        return -1;
    }

    for (OrderNode *p = order_head; p != NULL; p = p->next) {
        char order_id[MAX_ORDER_ID];
        char phone[MAX_PHONE_LEN];
        char train_id[MAX_TRAIN_ID];
        char from[MAX_NAME_LEN];
        char to[MAX_NAME_LEN];
        sanitize_copy(p->order_id, order_id, sizeof(order_id));
        sanitize_copy(p->phone, phone, sizeof(phone));
        sanitize_copy(p->train_id, train_id, sizeof(train_id));
        sanitize_copy(p->from_station, from, sizeof(from));
        sanitize_copy(p->to_station, to, sizeof(to));
        fprintf(fp, "ORDER\t%s\t%s\t%s\t%s\t%s\t%d\t%d\t%.2f\t%lld\t%d\n",
                order_id, phone, train_id, from, to, p->ticket_count, p->seat_class,
                p->total_price, (long long)p->order_time, p->reschedule_count);

        for (OrderPassengerNode *op = p->passengers; op != NULL; op = op->next) {
            char pname[MAX_NAME_LEN];
            char pid[MAX_ID_CARD_LEN];
            char seat[10];
            sanitize_copy(op->passenger_name, pname, sizeof(pname));
            sanitize_copy(op->id_card, pid, sizeof(pid));
            sanitize_copy(op->seat_number, seat, sizeof(seat));
            fprintf(fp, "OPASSENGER\t%s\t%s\t%s\n", pname, pid, seat);
        }

        fprintf(fp, "ENDORDER\n");
    }

    fclose(fp);
    return replace_file(tmp_name, filename);
}

static void safe_copy(char *dst, size_t dst_size, const char *src) {
    if (dst == NULL || dst_size == 0) return;
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    snprintf(dst, dst_size, "%s", src);
}

static int load_users_from_file(const char *filename) {
    FILE *fp = NULL;
    int open_status = open_read_if_exists(filename, &fp);
    if (open_status == 1) return 0;
    if (open_status != 0) return -1;

    char line[512];
    while (fgets(line, sizeof(line), fp) != NULL) {
        strip_newline(line);
        if (line[0] == '\0') continue;

        char *fields[8];
        int n = split_tabs(line, fields, 8);
        if (n < 4) continue;
        if (strcmp(fields[0], "USER") != 0) continue;

        UserNode *node = (UserNode*)malloc(sizeof(UserNode));
        if (node == NULL) {
            fclose(fp);
            return -1;
        }

        node->password_salt[0] = '\0';
        node->password_hash[0] = '\0';

        /* 新格式: USER username phone salt hash */
        if (n >= 5) {
            safe_copy(node->username, sizeof(node->username), fields[1]);
            safe_copy(node->phone, sizeof(node->phone), fields[2]);
            safe_copy(node->password_salt, sizeof(node->password_salt), fields[3]);
            safe_copy(node->password_hash, sizeof(node->password_hash), fields[4]);
        } else {
            /* 旧格式兼容: USER username password phone（读取后立即迁移为 hash+salt） */
            safe_copy(node->username, sizeof(node->username), fields[1]);
            safe_copy(node->phone, sizeof(node->phone), fields[3]);
            if (set_user_password(node, fields[2]) != 0) {
                free(node);
                continue;
            }
        }

        if (!validate_phone(node->phone)) {
            free(node);
            continue;
        }
        if (node->password_salt[0] == '\0' || node->password_hash[0] == '\0') {
            free(node);
            continue;
        }
        node->next = NULL;

        if (user_head == NULL) {
            user_head = node;
        } else {
            UserNode *p = user_head;
            while (p->next != NULL) p = p->next;
            p->next = node;
        }
    }

    fclose(fp);
    return 0;
}

static int load_passengers_from_file(const char *filename) {
    FILE *fp = NULL;
    int open_status = open_read_if_exists(filename, &fp);
    if (open_status == 1) return 0;
    if (open_status != 0) return -1;

    char line[512];
    while (fgets(line, sizeof(line), fp) != NULL) {
        strip_newline(line);
        if (line[0] == '\0') continue;

        char *fields[10];
        int n = split_tabs(line, fields, 10);
        if (n < 5) continue;
        if (strcmp(fields[0], "PASSENGER") != 0) continue;

        PassengerNode *node = (PassengerNode*)malloc(sizeof(PassengerNode));
        if (node == NULL) {
            fclose(fp);
            return -1;
        }

        safe_copy(node->name, sizeof(node->name), fields[1]);
        safe_copy(node->id_card, sizeof(node->id_card), fields[2]);
        safe_copy(node->phone, sizeof(node->phone), fields[3]);
        safe_copy(node->user_phone, sizeof(node->user_phone), fields[4]);
        node->next = NULL;

        if (!validate_phone(node->phone) || !validate_phone(node->user_phone)) {
            free(node);
            continue;
        }

        if (passenger_head == NULL) {
            passenger_head = node;
        } else {
            PassengerNode *p = passenger_head;
            while (p->next != NULL) p = p->next;
            p->next = node;
        }
    }

    fclose(fp);
    return 0;
}

static int load_waiting_from_file(const char *filename) {
    FILE *fp = NULL;
    int open_status = open_read_if_exists(filename, &fp);
    if (open_status == 1) return 0;
    if (open_status != 0) return -1;

    char line[512];
    while (fgets(line, sizeof(line), fp) != NULL) {
        strip_newline(line);
        if (line[0] == '\0') continue;

        char *fields[12];
        int n = split_tabs(line, fields, 12);
        if (n < 8) continue;
        if (strcmp(fields[0], "WAITING") != 0) continue;

        WaitingNode *node = (WaitingNode*)malloc(sizeof(WaitingNode));
        if (node == NULL) {
            fclose(fp);
            return -1;
        }

        safe_copy(node->phone, sizeof(node->phone), fields[1]);
        safe_copy(node->train_id, sizeof(node->train_id), fields[2]);
        safe_copy(node->from_station, sizeof(node->from_station), fields[3]);
        safe_copy(node->to_station, sizeof(node->to_station), fields[4]);
        node->ticket_count = atoi(fields[5]);
        node->seat_class = atoi(fields[6]);
        node->order_time = (time_t)strtoll(fields[7], NULL, 10);
        node->next = NULL;

        if (!validate_phone(node->phone) ||
            node->ticket_count <= 0 || node->ticket_count > 10 ||
            (node->seat_class != SEAT_CLASS_BUSINESS &&
             node->seat_class != SEAT_CLASS_FIRST &&
             node->seat_class != SEAT_CLASS_SECOND)) {
            free(node);
            continue;
        }

        insert_waiting_order(node);
    }

    fclose(fp);
    return 0;
}

static int load_orders_from_file(const char *filename) {
    FILE *fp = NULL;
    int open_status = open_read_if_exists(filename, &fp);
    if (open_status == 1) return 0;
    if (open_status != 0) return -1;

    char line[512];
    OrderNode *current = NULL;

    while (fgets(line, sizeof(line), fp) != NULL) {
        strip_newline(line);
        if (line[0] == '\0') continue;

        char *fields[16];
        int n = split_tabs(line, fields, 16);
        if (n < 1) continue;

        if (strcmp(fields[0], "ORDER") == 0) {
            if (n < 11) {
                current = NULL;
                continue;
            }

            OrderNode *node = (OrderNode*)malloc(sizeof(OrderNode));
            if (node == NULL) {
                fclose(fp);
                return -1;
            }

            safe_copy(node->order_id, sizeof(node->order_id), fields[1]);
            safe_copy(node->phone, sizeof(node->phone), fields[2]);
            safe_copy(node->train_id, sizeof(node->train_id), fields[3]);
            safe_copy(node->from_station, sizeof(node->from_station), fields[4]);
            safe_copy(node->to_station, sizeof(node->to_station), fields[5]);
            node->ticket_count = atoi(fields[6]);
            node->seat_class = atoi(fields[7]);
            node->total_price = (float)strtod(fields[8], NULL);
            node->order_time = (time_t)strtoll(fields[9], NULL, 10);
            node->reschedule_count = atoi(fields[10]);
            node->passengers = NULL;
            node->next = NULL;

            if (!validate_phone(node->phone) ||
                node->ticket_count <= 0 || node->ticket_count > 10 ||
                (node->seat_class != SEAT_CLASS_BUSINESS &&
                 node->seat_class != SEAT_CLASS_FIRST &&
                 node->seat_class != SEAT_CLASS_SECOND)) {
                free(node);
                current = NULL;
                continue;
            }

            insert_order(node);
            current = node;
            continue;
        }

        if (strcmp(fields[0], "OPASSENGER") == 0) {
            if (current == NULL) continue;
            if (n < 4) continue;

            OrderPassengerNode *op = (OrderPassengerNode*)malloc(sizeof(OrderPassengerNode));
            if (op == NULL) {
                fclose(fp);
                return -1;
            }

            safe_copy(op->passenger_name, sizeof(op->passenger_name), fields[1]);
            safe_copy(op->id_card, sizeof(op->id_card), fields[2]);
            safe_copy(op->seat_number, sizeof(op->seat_number), fields[3]);
            op->next = NULL;

            if (current->passengers == NULL) {
                current->passengers = op;
            } else {
                OrderPassengerNode *tail = current->passengers;
                while (tail->next != NULL) tail = tail->next;
                tail->next = op;
            }
            continue;
        }

        if (strcmp(fields[0], "ENDORDER") == 0) {
            current = NULL;
            continue;
        }
    }

    fclose(fp);
    return 0;
}

int load_all_data(void) {
    int ok = 0;
    ensure_data_dir_exists();
    if (load_users_from_file(USERS_DB_FILENAME) != 0) ok = -1;
    if (load_passengers_from_file(PASSENGERS_DB_FILENAME) != 0) ok = -1;
    if (load_orders_from_file(ORDERS_DB_FILENAME) != 0) ok = -1;
    if (load_waiting_from_file(WAITING_DB_FILENAME) != 0) ok = -1;
    return ok;
}

int save_all_data(void) {
    int ok = 0;
    ensure_data_dir_exists();
    if (save_users_to_file(USERS_DB_FILENAME) != 0) ok = -1;
    if (save_passengers_to_file(PASSENGERS_DB_FILENAME) != 0) ok = -1;
    if (save_orders_to_file(ORDERS_DB_FILENAME) != 0) ok = -1;
    if (save_waiting_to_file(WAITING_DB_FILENAME) != 0) ok = -1;
    return ok;
}
