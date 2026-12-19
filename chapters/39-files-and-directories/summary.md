# OSTEP 第 39 章：Files and Directories（文件与目录）

[教材原文](https://pages.cs.wisc.edu/~remzi/OSTEP/file-intro.pdf) · [上一章 RAID](../38-raid/summary.md) · [下载交互实验后用浏览器打开](simulator.html) · [WSL 验证脚本](fd_demo.py)

这一章正式进入 File System（文件系统） 的核心内容。

前面学习的 I/O Devices、Hard Disk 和 RAID，主要讨论如何在硬件层面存储数据。这一章则讨论操作系统如何将底层存储设备抽象成用户可以直接操作的文件和目录。

对于 COMS 4118，这一章非常重要，尤其是文件描述符、inode、文件偏移量、硬链接以及相关的 Linux System Calls。这些知识也是理解 EZFS 文件系统作业的基础。

## 39.1 Files and Directories

### 1. File（文件）

从操作系统的角度看，普通文件可以理解为一个连续的字节数组（Linear Array of Bytes）。

例如没有换行符的 `hello` 占 5 个字节，字节偏移依次为 0 到 4。

操作系统通常不关心普通文件里面存储的是 C 代码、图片还是音乐。

文件具有两种标识：

| 标识 | 含义 |
| --- | --- |
| Filename | 用户可读的名称 |
| Inode number | 文件系统内部的编号 |

### 2. Directory（目录）

目录本质上是一种特殊的文件，负责维护文件名称与 inode 编号之间的映射关系。

可以在 Ubuntu 中执行：

```bash
ls -li
```

第一列是 inode 号，在同一文件系统内标识文件对象。不同目录项可以指向同一个 inode。

## 39.2–39.3 Creating Files（创建文件）

`open()` 可以打开或创建文件。以下片段假设操作成功。`O_TRUNC` 会清空已有普通文件，请在空的练习目录中操作。

```c
#include <fcntl.h>
#include <unistd.h>

int main() {
    int fd = open("test.txt",
                  O_CREAT | O_WRONLY | O_TRUNC,
                  0644);

    close(fd);
    return 0;
}
```

### open() 的参数

| 参数 | 含义 |
| --- | --- |
| O_CREAT | 文件不存在则创建 |
| O_WRONLY | 只写 |
| O_RDONLY | 只读 |
| O_RDWR | 可读可写 |
| O_TRUNC | 清空已有文件内容（以可写方式打开时） |
| O_APPEND | 每次写入都追加到文件末尾 |
| 0644 | 创建文件时指定权限，实际权限受 umask 影响 |

### File Descriptor（文件描述符）

open() 返回的 fd 是一个整数，用于索引当前进程的文件描述符表。

一般情况下，进程已经拥有三个文件描述符：

| fd | 名称 | 用途 |
| --- | --- | --- |
| 0 | stdin | 标准输入 |
| 1 | stdout | 标准输出 |
| 2 | stderr | 标准错误 |
| 3 | 新打开的文件 | 访问文件 |

若 0、1、2 都已占用，且 3 空闲，下一个成功的 `open()` 就返回 3。实际规则是选择当前进程最小的可用非负描述符。新文件权限还受 `umask` 影响。

## 39.4 Reading and Writing Files（读写文件）

三个最基本的 system calls：

```c
ssize_t read(int fd, void *buf, size_t count);

ssize_t write(int fd, const void *buf, size_t count);

int close(int fd);
```

例如：

```c
#include <fcntl.h>
#include <unistd.h>

int main() {
    int fd = open("test.txt",
                  O_CREAT | O_WRONLY | O_TRUNC,
                  0644);

    if (fd == -1)
        return 1;

    write(fd, "hello\n", 6);

    close(fd);
    return 0;
}
```

这里写入 5 个字母和换行符，共 6 字节。实际程序还应检查返回值，处理错误与短写。

![写入与页缓存回写](images/write.svg)

注意：普通的 write() 成功返回，并不意味着数据已经持久化到硬盘。

### 使用 strace 观察 System Calls

在 WSL Ubuntu 中执行：

```bash
echo hello > test.txt

strace -e trace=openat,read,write,close cat test.txt
```

你会看到类似：

```text
openat(..., "test.txt", O_RDONLY) = 3
read(3, "hello\n", 4096) = 6
write(1, "hello\n", 6) = 6
read(3, "", 4096) = 0
close(3) = 0
```

read() 返回值：

- 正数：实际读取的字节数量。
- 0：到达文件末尾（EOF），这里假设请求读取的数量大于零。
- -1：发生错误。

## 39.5 lseek()（文件偏移量）

操作系统会记录下一次读写应该从文件的哪个位置开始。

这个位置称为 File Offset。

```c
off_t lseek(int fd, off_t offset, int whence);
```

| whence | 含义 |
| --- | --- |
| SEEK_SET | 从文件开头计算 |
| SEEK_CUR | 从当前 offset 计算 |
| SEEK_END | 从文件末尾计算 |

### File Offset 交互实验

假设文件内容为 ABCDEFGHIJ，每次读取两个字节。

[文件偏移实验](simulator.html#offset)。连续读两次得到 `AB`、`CD`。执行 `lseek(fd, 5, SEEK_SET)` 后，下次读取 `FG`。读到文件末尾后再请求两个字节，返回 0。

注意：lseek() 并不等于硬盘的 Disk Seek。

它只是修改内核中记录的文件偏移量，不会直接移动磁头。

## 39.6 Shared File Table Entries：fork() 和 dup()

这是本章最重要的知识点之一。

```text
进程的 fd 表项 → 打开文件描述（Linux struct file，保存 offset）→ inode
目录项中的文件名 → inode 号 → 同一个 inode
```

同一个文件被独立 open() 两次，可以拥有两个不同的 offset，但指向同一个 inode。

| 数据结构 | 存储内容 |
| --- | --- |
| File Descriptor Table | fd 到打开文件对象的引用 |
| Open File Table | offset、访问模式、引用计数等 |
| Inode | 文件大小、权限、数据块映射等元数据 |

### 情况一：open() 两次

```c
int fd1 = open("test.txt", O_RDONLY);
int fd2 = open("test.txt", O_RDONLY);
```

两个 offset 相互独立。

### 情况二：fork()

```c
int fd = open("test.txt", O_RDONLY);

fork();
```

父子进程拥有各自的 File Descriptor Table，但对应的 fd 指向同一个打开文件对象。

![父子进程共享打开文件描述](images/fork.svg)

因此子进程修改 offset，父进程也能观察到变化。

这和之前学习的 COW 不一样。COW 涉及进程的虚拟内存，而这里共享的是内核中的打开文件对象。

### 情况三：dup()

```c
int fd1 = open("test.txt", O_RDONLY);
int fd2 = dup(fd1);
```

两个 fd 指向同一个打开文件对象，因此也共享 offset。

| 操作 | 是否共享 offset |
| --- | --- |
| 独立调用两次 open() | 否 |
| fork() 继承的 fd | 是 |
| dup() | 是 |
| dup2() | 是 |
| 同一进程内的 pthread | 是（使用同一个 fd 时） |

### WSL 实测：谁改变了我的 offset？

在 Linux 或 WSL 中执行 `python3 fd_demo.py`。[脚本](fd_demo.py) 在临时目录中创建内容为 `ABCDEFGHIJ` 的文件，使用 Python 的 `os` 接口直接操作描述符。

```text
open, open, dup: b'AB' b'AB' b'CD'
after child: 6
links: 0 read: b'GH'
```

两次独立打开都从 0 开始。`dup(a)` 接着 a 的位置读出 `CD`。`fork()` 后子进程通过继承的 a 读出 `EF`。父进程等它退出后看到偏移已到 6，删除文件名后仍能读取 `GH`。

## 39.7 fsync()（持久化）

```c
write(fd, buffer, size);

fsync(fd);

close(fd);
```

普通文件写入通常先进入 Page Cache。

如果此时突然断电，尚未持久化的数据可能丢失。

fsync() 用于请求将文件修改及必要的元数据同步到持久化存储，并等待完成。

| 函数 | 作用 |
| --- | --- |
| write() | 写入数据 |
| fflush() | 刷新 C 标准库的用户空间缓冲区 |
| fsync() | 同步文件数据及元数据到持久化存储 |
| close() | 释放文件描述符 |

`close()` 不能替代 `fsync()`。若还要确保新建或重命名的目录项在崩溃后可恢复，Linux 上通常还需要同步相关父目录。

## 39.8–39.13 文件与目录的其他操作

| System Call / API | Shell Command | 功能 |
| --- | --- | --- |
| rename() | mv | 重命名 |
| stat() | stat | 获取文件元数据 |
| unlink() | rm | 删除文件名链接 |
| mkdir() | mkdir | 创建目录 |
| opendir() | — | 打开目录流 |
| readdir() | ls 使用的相关接口 | 读取目录项 |
| rmdir() | rmdir | 删除空目录 |

其中 opendir() 和 readdir() 是库函数接口，而不是直接的 Linux system calls。

### stat()

```bash
stat test.txt
```

可以观察到：

```text
Size: 6
Inode: 123456
Links: 1
Access: ...
Modify: ...
Change: ...
```

Inode 保存文件的元数据，但通常不保存文件名称。文件名称保存在目录项中。

## 39.14–39.15 Hard Link 和 Symbolic Link

### Hard Link（硬链接）

```bash
echo hello > a.txt
ln a.txt b.txt

ls -li
```

![硬链接指向同一 inode](images/hard.svg)

两个文件名称指向同一个 inode，并没有复制文件数据。

执行：

```bash
rm a.txt
cat b.txt
```

仍然会输出：

```text
hello
```

因为 unlink() 删除的是目录项，并减少 inode 的 link count。

### Symbolic Link（软链接）

```bash
# 独立示例，在另一个空目录中执行
echo hello > a.txt
ln -s a.txt b.txt
readlink b.txt
```

![符号链接保存目标路径](images/soft.svg)

软链接拥有自己的 inode，保存的是目标路径。

| 特性 | Hard Link | Symbolic Link |
| --- | --- | --- |
| inode | 相同 | 不同 |
| 是否复制原文件数据 | 否 | 否 |
| 删除原文件名后 | 仍然有效 | 可能失效 |
| 跨文件系统 | 不可以 | 可以 |
| 链接目录 | 通常不允许 | 可以 |

### 一个重要的考试问题

如果一个进程已经打开文件，另一个进程执行 rm 删除了该文件，原来的进程还能继续读取吗？

可以。`unlink()` 删除目录项，已经打开的 fd 仍通过打开文件描述引用 inode。若符号链接保存的目标路径已不存在，沿该路径再次打开会失败。

### 文件删除机制模拟

[删除模拟](simulator.html#links)。先移除两个硬链接，观察剩余打开引用；再关闭最后一个 fd。重置后交换操作次序，比较回收时机。

只有当硬链接数量归零，并且没有剩余的打开引用等占用时，文件系统才可以回收文件。

## 39.16 Permission Bits（文件权限）

```bash
ls -l
```

例如：

```text
-rwxr-xr-- 1 user group 1024 test
```

`-` 表示普通文件。三组权限依次为所有者 `rwx`、所属组 `r-x`、其他用户 `r--`，合起来是 `754`。目录的 `x` 表示搜索或穿越权限，`r` 允许列出目录项名称。

r = 4　w = 2　x = 1

### chmod 权限计算器

[权限计算器](simulator.html#mode)。分别勾选三类用户的读、写、执行位，观察八进制结果。例如 `chmod 754 test`。

## 39.17 Mounting a File System（挂载文件系统）

Linux 可以将不同的文件系统挂载到同一个目录树中。

这就是为什么你在 WSL 中可以通过：

```bash
cd /mnt/c
```

访问 Windows 的 C 盘。

同样，你在 HW6 中使用的 mount、losetup、/dev/loop2，也是在操作文件系统与存储设备之间的关系。

```bash
sudo mount -t ezfs /dev/loop2 /mnt/ezfs
```

以上是一个示意命令，前提是 EZFS 模块已经加载、设备已经格式化且挂载目录存在。

## 对于 COMS 4118，需要掌握到什么程度？

以下为复习建议，实际考试范围以课程安排为准。

| 知识点 | 重要程度 |
| --- | --- |
| File Descriptor Table | ★★★★★ |
| Open File Table | ★★★★★ |
| Inode | ★★★★★ |
| fork() 与文件共享 | ★★★★★ |
| Hard Link / Soft Link | ★★★★★ |
| unlink() 删除机制 | ★★★★★ |
| read / write / open / close | ★★★★★ |
| lseek() | ★★★★☆ |
| fsync() | ★★★★☆ |
| Mounting | ★★★★☆ |
| File Permissions | ★★★☆☆ |
| strace | ★★☆☆☆ |

**自测**　同一 inode 是否意味着共享 offset？看两个 fd 是否指向同一个打开文件描述。独立 `open()` 可以共享 inode，同时各自维护位置。

这一章不需要你立即掌握如何从零实现一个文件系统。它主要介绍文件系统对用户空间提供的接口及其语义。

下一章 File System Implementation 才会真正进入 inode table、data bitmap、inode bitmap、data blocks 等底层实现，也是理解 EZFS 的关键章节。
