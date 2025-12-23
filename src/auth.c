/*
 * ==============================================================================
 * 高铁订票管理系统 - 账号/认证模块（工程化改进）
 *
 * 目标:
 *   - 不再明文存储密码
 *   - 采用“随机盐 + SHA-256”保存口令摘要
 *
 * 说明:
 *   - 该实现用于课程设计的工程质量提升，不等同于生产级密码存储（建议使用 bcrypt/argon2）。
 * ==============================================================================
 */

#include "train_booking.h"

#include <stdint.h>
#include <stdio.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

static void bytes_to_hex(const unsigned char *in, size_t in_len, char *out, size_t out_size) {
    static const char hex[] = "0123456789abcdef";
    if (out == NULL || out_size == 0) return;
    if (out_size < in_len * 2 + 1) {
        out[0] = '\0';
        return;
    }
    for (size_t i = 0; i < in_len; i++) {
        out[i * 2] = hex[(in[i] >> 4) & 0xF];
        out[i * 2 + 1] = hex[in[i] & 0xF];
    }
    out[in_len * 2] = '\0';
}

static int hex_to_bytes(const char *hex_in, unsigned char *out, size_t out_len) {
    if (hex_in == NULL || out == NULL) return -1;
    size_t n = strlen(hex_in);
    if (n != out_len * 2) return -1;

    for (size_t i = 0; i < out_len; i++) {
        char c1 = hex_in[i * 2];
        char c2 = hex_in[i * 2 + 1];
        int v1, v2;

        if (c1 >= '0' && c1 <= '9') v1 = c1 - '0';
        else if (c1 >= 'a' && c1 <= 'f') v1 = 10 + (c1 - 'a');
        else if (c1 >= 'A' && c1 <= 'F') v1 = 10 + (c1 - 'A');
        else return -1;

        if (c2 >= '0' && c2 <= '9') v2 = c2 - '0';
        else if (c2 >= 'a' && c2 <= 'f') v2 = 10 + (c2 - 'a');
        else if (c2 >= 'A' && c2 <= 'F') v2 = 10 + (c2 - 'A');
        else return -1;

        out[i] = (unsigned char)((v1 << 4) | v2);
    }
    return 0;
}

/* ==================== SHA-256（最小实现） ==================== */

typedef struct {
    uint32_t state[8];
    uint64_t bitlen;
    unsigned char data[64];
    size_t datalen;
} Sha256Ctx;

static uint32_t rotr32(uint32_t x, uint32_t n) { return (x >> n) | (x << (32 - n)); }
static uint32_t ch(uint32_t x, uint32_t y, uint32_t z) { return (x & y) ^ (~x & z); }
static uint32_t maj(uint32_t x, uint32_t y, uint32_t z) { return (x & y) ^ (x & z) ^ (y & z); }
static uint32_t e0(uint32_t x) { return rotr32(x, 2) ^ rotr32(x, 13) ^ rotr32(x, 22); }
static uint32_t e1(uint32_t x) { return rotr32(x, 6) ^ rotr32(x, 11) ^ rotr32(x, 25); }
static uint32_t s0(uint32_t x) { return rotr32(x, 7) ^ rotr32(x, 18) ^ (x >> 3); }
static uint32_t s1(uint32_t x) { return rotr32(x, 17) ^ rotr32(x, 19) ^ (x >> 10); }

static const uint32_t k256[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

static void sha256_transform(Sha256Ctx *ctx, const unsigned char data[64]) {
    uint32_t m[64];
    for (int i = 0; i < 16; i++) {
        m[i] = ((uint32_t)data[i * 4] << 24) |
               ((uint32_t)data[i * 4 + 1] << 16) |
               ((uint32_t)data[i * 4 + 2] << 8) |
               ((uint32_t)data[i * 4 + 3]);
    }
    for (int i = 16; i < 64; i++) {
        m[i] = s1(m[i - 2]) + m[i - 7] + s0(m[i - 15]) + m[i - 16];
    }

    uint32_t a = ctx->state[0];
    uint32_t b = ctx->state[1];
    uint32_t c = ctx->state[2];
    uint32_t d = ctx->state[3];
    uint32_t e = ctx->state[4];
    uint32_t f = ctx->state[5];
    uint32_t g = ctx->state[6];
    uint32_t h = ctx->state[7];

    for (int i = 0; i < 64; i++) {
        uint32_t t1 = h + e1(e) + ch(e, f, g) + k256[i] + m[i];
        uint32_t t2 = e0(a) + maj(a, b, c);
        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }

    ctx->state[0] += a;
    ctx->state[1] += b;
    ctx->state[2] += c;
    ctx->state[3] += d;
    ctx->state[4] += e;
    ctx->state[5] += f;
    ctx->state[6] += g;
    ctx->state[7] += h;
}

static void sha256_init(Sha256Ctx *ctx) {
    ctx->datalen = 0;
    ctx->bitlen = 0;
    ctx->state[0] = 0x6a09e667u;
    ctx->state[1] = 0xbb67ae85u;
    ctx->state[2] = 0x3c6ef372u;
    ctx->state[3] = 0xa54ff53au;
    ctx->state[4] = 0x510e527fu;
    ctx->state[5] = 0x9b05688cu;
    ctx->state[6] = 0x1f83d9abu;
    ctx->state[7] = 0x5be0cd19u;
}

static void sha256_update(Sha256Ctx *ctx, const unsigned char *data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        ctx->data[ctx->datalen++] = data[i];
        if (ctx->datalen == 64) {
            sha256_transform(ctx, ctx->data);
            ctx->bitlen += 512;
            ctx->datalen = 0;
        }
    }
}

static void sha256_final(Sha256Ctx *ctx, unsigned char hash[32]) {
    size_t i = ctx->datalen;

    /* Pad */
    if (ctx->datalen < 56) {
        ctx->data[i++] = 0x80;
        while (i < 56) ctx->data[i++] = 0x00;
    } else {
        ctx->data[i++] = 0x80;
        while (i < 64) ctx->data[i++] = 0x00;
        sha256_transform(ctx, ctx->data);
        memset(ctx->data, 0, 56);
    }

    ctx->bitlen += (uint64_t)ctx->datalen * 8;
    ctx->data[63] = (unsigned char)(ctx->bitlen);
    ctx->data[62] = (unsigned char)(ctx->bitlen >> 8);
    ctx->data[61] = (unsigned char)(ctx->bitlen >> 16);
    ctx->data[60] = (unsigned char)(ctx->bitlen >> 24);
    ctx->data[59] = (unsigned char)(ctx->bitlen >> 32);
    ctx->data[58] = (unsigned char)(ctx->bitlen >> 40);
    ctx->data[57] = (unsigned char)(ctx->bitlen >> 48);
    ctx->data[56] = (unsigned char)(ctx->bitlen >> 56);
    sha256_transform(ctx, ctx->data);

    for (i = 0; i < 4; i++) {
        hash[i]      = (unsigned char)((ctx->state[0] >> (24 - i * 8)) & 0xFF);
        hash[i + 4]  = (unsigned char)((ctx->state[1] >> (24 - i * 8)) & 0xFF);
        hash[i + 8]  = (unsigned char)((ctx->state[2] >> (24 - i * 8)) & 0xFF);
        hash[i + 12] = (unsigned char)((ctx->state[3] >> (24 - i * 8)) & 0xFF);
        hash[i + 16] = (unsigned char)((ctx->state[4] >> (24 - i * 8)) & 0xFF);
        hash[i + 20] = (unsigned char)((ctx->state[5] >> (24 - i * 8)) & 0xFF);
        hash[i + 24] = (unsigned char)((ctx->state[6] >> (24 - i * 8)) & 0xFF);
        hash[i + 28] = (unsigned char)((ctx->state[7] >> (24 - i * 8)) & 0xFF);
    }
}

static int secure_random_bytes(unsigned char *out, size_t out_len) {
    if (out == NULL || out_len == 0) return -1;

#ifdef _WIN32
    /*
     * 使用 bcrypt.dll 的 BCryptGenRandom (系统推荐 RNG)
     * 为了保持 GCC/CL 都无需额外链接参数，这里采用动态加载。
     */
    typedef long NTSTATUS;
    typedef NTSTATUS (WINAPI *BCryptGenRandomFn)(void *hAlgorithm, unsigned char *pbBuffer, unsigned long cbBuffer, unsigned long dwFlags);
    const unsigned long bcrypt_flags = 0x00000002UL; /* BCRYPT_USE_SYSTEM_PREFERRED_RNG */

    static int init_done = 0;
    static HMODULE bcrypt_module = NULL;
    static BCryptGenRandomFn bcrypt_gen_random = NULL;

    if (!init_done) {
        bcrypt_module = LoadLibraryA("bcrypt.dll");
        if (bcrypt_module != NULL) {
            FARPROC proc = GetProcAddress(bcrypt_module, "BCryptGenRandom");
            if (proc != NULL) {
                memcpy(&bcrypt_gen_random, &proc, sizeof(proc));
            }
        }
        init_done = 1;
    }

    if (bcrypt_gen_random == NULL) {
        return -1;
    }

    if (out_len > 0xFFFFFFFFUL) {
        return -1;
    }

    NTSTATUS status = bcrypt_gen_random(NULL, out, (unsigned long)out_len, bcrypt_flags);
    return (status == 0) ? 0 : -1;
#else
    FILE *fp = fopen("/dev/urandom", "rb");
    if (fp == NULL) {
        return -1;
    }

    size_t n = fread(out, 1, out_len, fp);
    fclose(fp);
    return (n == out_len) ? 0 : -1;
#endif
}

static int generate_salt_hex(char *out_salt_hex, size_t out_size) {
    unsigned char salt[16];

    /* 工程化：优先使用 OS CSPRNG，失败时再兜底到 rand() 以保证功能可用 */
    if (secure_random_bytes(salt, sizeof(salt)) != 0) {
        for (size_t i = 0; i < sizeof(salt); i++) {
            salt[i] = (unsigned char)(rand() & 0xFF);
        }
    }

    bytes_to_hex(salt, sizeof(salt), out_salt_hex, out_size);
    return (out_salt_hex[0] != '\0') ? 0 : -1;
}

static int derive_password_hash_hex(const char *password, const char *salt_hex, char *out_hash_hex, size_t out_size) {
    if (password == NULL || salt_hex == NULL || out_hash_hex == NULL) {
        return -1;
    }

    unsigned char salt_bytes[16];
    if (hex_to_bytes(salt_hex, salt_bytes, sizeof(salt_bytes)) != 0) {
        return -1;
    }

    Sha256Ctx ctx;
    unsigned char digest[32];
    sha256_init(&ctx);
    sha256_update(&ctx, salt_bytes, sizeof(salt_bytes));
    sha256_update(&ctx, (const unsigned char*)password, strlen(password));
    sha256_final(&ctx, digest);

    bytes_to_hex(digest, sizeof(digest), out_hash_hex, out_size);
    return (out_hash_hex[0] != '\0') ? 0 : -1;
}

int set_user_password(UserNode *user, const char *password) {
    if (user == NULL || password == NULL) return -1;
    if (strlen(password) < 4) {
        printf("错误: 密码长度至少4位!\n");
        return -1;
    }

    if (generate_salt_hex(user->password_salt, sizeof(user->password_salt)) != 0) {
        return -1;
    }
    if (derive_password_hash_hex(password, user->password_salt, user->password_hash, sizeof(user->password_hash)) != 0) {
        return -1;
    }
    return 0;
}

int verify_user_password(const UserNode *user, const char *password) {
    if (user == NULL || password == NULL) return 0;
    if (user->password_salt[0] == '\0' || user->password_hash[0] == '\0') return 0;

    char calc_hash[MAX_PASSWORD_HASH_LEN];
    if (derive_password_hash_hex(password, user->password_salt, calc_hash, sizeof(calc_hash)) != 0) {
        return 0;
    }
    return (strcmp(calc_hash, user->password_hash) == 0);
}
