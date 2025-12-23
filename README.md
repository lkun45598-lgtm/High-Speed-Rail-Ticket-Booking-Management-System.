# 高铁订票管理系统（C / 单链表）

基于 C 语言实现的高铁订票管理系统（课程设计/数据结构练习项目）。核心数据结构全部使用单链表，支持车票查询、订票、退票、改签、候补转正、中转推荐、智能选座等功能。

工程化改进点（相对纯课程版）：
- 引入账号登录态：订票/退票/改签/候补/乘车人管理等操作必须登录。
- 密码不再明文：采用“随机盐 + SHA-256”保存摘要；盐使用 OS 级随机源（Windows: `BCryptGenRandom` 动态加载，非 Windows: `/dev/urandom`）。
- 数据持久化：订单/候补/乘车人/用户可落盘，下次启动自动恢复。

## 目录结构

```
data_structure/
├── src/                      # 源码（.c）
├── include/                  # 头文件（.h）
├── data/                     # 数据文件（trains.txt + 运行时生成的 *.db）
├── docs/                     # 文档（报告/答辩/实验PDF）
├── scripts/                  # Windows 脚本（编译/运行）
├── bin/                      # 编译产物输出目录（train_booking.exe）
├── compile.bat               # 便捷入口（调用 scripts/compile.bat）
├── run.bat                   # 便捷入口（调用 scripts/run.bat）
├── .gitignore
└── README.md
```

## 快速开始（Windows 推荐）

- 编译：双击 `compile.bat`
- 运行：双击 `run.bat`

程序工作目录固定为仓库根目录，因此会按相对路径读取/写入：
- 车次数据：`data/trains.txt`
- 持久化数据：`data/users.db`、`data/passengers.db`、`data/orders.db`、`data/waiting.db`

## 编译（命令行）

### GCC / MinGW

```bash
gcc -Iinclude -o bin/train_booking.exe ^
  src/main.c src/ticket.c src/order.c src/waiting.c src/passenger.c src/utils.c src/storage.c src/auth.c ^
  -Wall -Wextra
```

### Visual C++（Developer Command Prompt）

```bat
cl /nologo /I include /Fe:bin\train_booking.exe /Fo:bin\ ^
  src\main.c src\ticket.c src\order.c src\waiting.c src\passenger.c src\utils.c src\storage.c src\auth.c
```

## 运行与数据

### 必需数据

- `data/trains.txt` 必须存在，且建议为 **UTF-8 无 BOM**。
  - 如果文件开头带 BOM，可能导致车次号解析异常（例如车次号第一个字符异常）。

### 持久化数据（自动生成）

- `data/users.db`：账号（用户名/手机号/盐/哈希）
- `data/passengers.db`：乘车人信息
- `data/orders.db`：订单信息 + 订单乘车人列表
- `data/waiting.db`：候补订单

想清空业务数据：删除 `data/*.db` 即可（不会影响源码/车次数据）。

## 使用流程（建议）

1. `0. 用户登录/注册`：先注册并登录
2. `7. 乘车人管理`：添加乘车人（身份证校验）
3. `2. 预订车票`：选择行程、席别、乘车人并下单
4. 后续可通过 `5. 查询订单`、`4. 退票`、`3. 改签订单` 管理订单

### 管理员功能

- 菜单 `9. 查看所有订单(管理员)` 仅对 **用户名为 `admin`** 的账号开放。

## Git 建议

- 已提供 `.gitignore` 忽略 `bin/`、`data/*.db` 等运行产物，避免污染仓库。
- 如果你当前仓库还没有首个提交，可以执行：
  - `git add .`
  - `git commit -m "init: train booking system"`
