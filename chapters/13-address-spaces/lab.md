# memory-user.c 实验讲义

[返回第 13 章](summary.md) · [完整源码](memory-user.c)

**为什么申请了内存，还要反复写入？** `malloc` 给程序一段可以使用的虚拟地址范围。首次写入尚未落实的匿名页时，Linux 通常会通过缺页处理建立可写的物理页映射。循环便于在另一个终端观察驻留内存。

## 1. 从命令行到字节数

运行 `./memory-user 100` 时，`argc == 2`，`argv[0]` 是程序名，`argv[1]` 是字符串 `"100"`，`argv[2]` 是空指针。参数个数错误时，`fprintf(stderr, "Usage: %s <MiB>\n", argv[0])` 显示实际调用名，随后返回非零状态。

原示例的 `atoi` 会把 `100abc` 当成 100。源码改用 `strtoul(argv[1], &end, 10)` 按十进制转换。首字符必须是数字，`*end` 必须为零，结果限于 1–1024 MiB。100 MiB 等于 100 × 1024 × 1024 = 104,857,600 字节。

## 2. stderr、stdout 和 fflush

| C 标准流（FILE *） | POSIX 文件描述符 | 用途 |
| --- | --- | --- |
| stdin | 0 · STDIN_FILENO | 输入 |
| stdout | 1 · STDOUT_FILENO | 正常结果 |
| stderr | 2 · STDERR_FILENO | 用法提示和诊断 |

`fprintf` 接收流指针，`write` 接收整数描述符。分开输出可以让正常结果进入管道，错误提示仍留在终端。`perror("malloc")` 会把前缀和当前 errno 的说明写到标准错误流。

~~~bash
gcc -Wall -Wextra -O2 memory-user.c -o memory-user
./memory-user 2bad >out.log 2>err.log
cat err.log
timeout 3s ./memory-user 1 >out.log 2>err.log
cat out.log
~~~

连接终端时，stdout 通常行缓冲，换行会触发刷新。重定向到普通文件时通常全缓冲。stderr 默认不会全缓冲。两个 printf 共用 stdout，第二次打印后调用一次 `fflush(stdout)` 就能把两行一起交给底层文件描述符。若放在无限循环之后就执行不到。信号终止也不保证刷新。刷新不保证文件已写到磁盘。

## 3. size_t 和 %zu

`size_t` 是 `sizeof` 结果的无符号整数类型，常用于 malloc、strlen、memcpy。常见 64 位 Linux 上占 8 字节，具体看 `sizeof(size_t)`。**%zu 是 printf 格式，size_t 是类型**。z 指定长度修饰，u 表示无符号十进制。

| 类型 | 用途 | 打印示例 |
| --- | --- | --- |
| size_t | 大小或索引 | `%zu` |
| ssize_t | POSIX read 返回的字节数，可为 −1 | Linux 上 `%zd` |
| ptrdiff_t | 同一数组内的指针差 | `%td` |
| int、unsigned int | 普通整数 | `%d`、`%u` |
| long、unsigned long | 长整数 | `%ld`、`%lu` |
| uint32_t | 精确 32 位无符号数 | 使用 inttypes.h 的 PRIu32 |
| void * | 对象指针 | `%p` |

先用 ssize_t 接收 read 的结果并检查是否为负。把 −1 直接转成 size_t 会得到 SIZE_MAX。倒序循环可写成 `for (size_t i = size; i > 0; --i)`，访问 `p[i-1]`。无符号数的 `i >= 0` 永远成立。

## 4. volatile unsigned char *p

- char、signed char、unsigned char 是不同类型。普通 char 是否有符号由实现决定。WSL 的一个字节是 8 位，unsigned char 的范围是 0–255。
- 同一个字节 65 按十进制打印是 65，按 ASCII 字符解释是 A。`p[i] = 1` 写入数值 1，字符 `'1'` 的 ASCII 值是 49。
- `p + 1` 前进一个字节。若换成 int 指针，步长变成 sizeof(int)，仍循环 size 次就会越界。
- volatile 修饰所指的字节，让编译器保留这些写入。它不提供线程同步，也不保证物理页永远驻留。

## 5. 把虚拟空间和驻留内存分开观察

在实验副本中，在 fflush 后、while 前加 `sleep(15);` 并重新编译。运行 `./memory-user 100`，在另一个终端把下面的 1234 换成打印的 PID。

~~~bash
watch -n 1 'grep -E "VmSize|VmRSS" /proc/1234/status'
~~~

| 阶段 | 预期现象 |
| --- | --- |
| malloc 后的 15 秒 | VmSize 已增长，VmRSS 可能只增长少量 |
| 第一轮写入 | 每一页都被触及，VmRSS 通常明显上升 |
| 后续循环 | 反复覆盖同一块内存，不会每轮再申请 100 MiB |

每轮末尾的 sleep(1) 降低 CPU 占用。若只验证首次触页，每页写一个字节即可。用 Ctrl+C 停止程序，内核会回收进程映射。正常有退出路径的程序应释放分配的内存。
